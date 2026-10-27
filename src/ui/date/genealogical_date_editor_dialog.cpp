/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "genealogical_date_editor_dialog.h"

#include "dates/date_formatter.h"
#include "ui_genealogical_date_editor_dialog.h"

#include <KLocalizedString>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QStandardItemModel>
#include <utility>

using namespace Qt::Literals::StringLiterals;

namespace {

GenealogicalCalendar::System selectedCalendar(const DatePointWidgets& widgets) {
    return widgets.calendar->currentData().value<GenealogicalCalendar::System>();
}

// The largest day of a month for the start of the year, which is the same in every year (29 February can be chosen).
int newYearMaximumDay(const int month) {
    return QDate(2000, month, 1).daysInMonth();
}

// Shows a start of the year; nothing is the usual first day of the calendar's year.
void showNewYear(const DatePointWidgets& widgets, const std::optional<GenealogicalCalendar::NewYear>& newYear) {
    const auto month = newYear ? newYear->month : 1;
    widgets.newYearMonth->setCurrentIndex(std::max(0, widgets.newYearMonth->findData(month)));
    widgets.newYearDay->setMaximum(newYearMaximumDay(month));
    widgets.newYearDay->setValue(newYear ? newYear->day : 1);
}

std::optional<GenealogicalCalendar::NewYear> readNewYear(const DatePointWidgets& widgets) {
    if (GenealogicalCalendar::get(selectedCalendar(widgets)).hasFixedNewYear()) {
        return std::nullopt;
    }
    const GenealogicalCalendar::NewYear newYear {
        .month = widgets.newYearMonth->currentData().toInt(),
        .day = widgets.newYearDay->value()
    };
    // 1 January is the usual start, so it is not stored.
    if (newYear == GenealogicalCalendar::NewYear {.month = 1, .day = 1}) {
        return std::nullopt;
    }
    return newYear;
}

// The months a year can start in. A calendar with a fixed start of the year only shows its first month.
void fillNewYearMonths(const DatePointWidgets& widgets) {
    const auto selected = widgets.newYearMonth->currentData().toInt();
    const auto& calendar = GenealogicalCalendar::get(selectedCalendar(widgets));

    widgets.newYearMonth->clear();
    const int months = calendar.hasFixedNewYear() ? 1 : 12;
    for (int month = 1; month <= months; ++month) {
        const QLocale locale;
        widgets.newYearMonth->addItem(calendar.monthName(locale, month, 1, QLocale::LongFormat), month);
    }
    widgets.newYearMonth->setCurrentIndex(std::max(0, widgets.newYearMonth->findData(selected)));
}

// The months of the selected calendar, keeping the selected month when it still exists.
void fillMonths(const DatePointWidgets& widgets) {
    const auto selected = widgets.month->currentData().toInt();
    const auto calendar = selectedCalendar(widgets);
    const DateFields::Point point {.calendar = calendar};

    widgets.month->clear();
    widgets.month->addItem(u"—"_s, 0);
    for (int month = 1; month <= point.monthsInYear(); ++month) {
        const QLocale locale;
        widgets.month->addItem(
            GenealogicalCalendar::get(calendar).monthName(locale, month, 1, QLocale::LongFormat),
            month
        );
    }
    widgets.month->setCurrentIndex(std::max(0, widgets.month->findData(selected)));
}

void calendarChanged(const DatePointWidgets& widgets) {
    fillMonths(widgets);
    fillNewYearMonths(widgets);
    widgets.year->setRoman(selectedCalendar(widgets) == GenealogicalCalendar::System::FRENCH_REPUBLICAN);
}

DateFields::Point readPoint(const DatePointWidgets& widgets) {
    const int day = widgets.day->value();
    return {
        .day = day,
        .month = widgets.month->currentData().toInt(),
        .year = widgets.year->value(),
        .calendar = selectedCalendar(widgets),
        .quality = widgets.quality->currentData().value<DatePoint::Quality>(),
        .newYear = readNewYear(widgets),
        // A time needs a day.
        .time = day > 0 && widgets.timeCheck->isChecked() ? std::optional(widgets.time->time()) : std::nullopt,
    };
}

void showPoint(const DatePointWidgets& widgets, const DateFields::Point& point) {
    widgets.calendar->setCurrentIndex(widgets.calendar->findData(QVariant::fromValue(point.calendar)));
    calendarChanged(widgets);
    showNewYear(widgets, point.newYear);
    widgets.quality->setCurrentIndex(widgets.quality->findData(QVariant::fromValue(point.quality)));
    widgets.year->setValue(point.year);
    widgets.month->setCurrentIndex(std::max(0, widgets.month->findData(point.month)));
    widgets.day->setMaximum(point.maximumDay());
    widgets.day->setValue(point.day);
    widgets.timeCheck->setChecked(point.time.has_value());
    if (point.time) {
        widgets.time->setTime(*point.time);
    }
}

bool hasPoints(const GenealogicalDate& date) {
    return date.start() || date.end();
}

// A day in the Gregorian calendar, written as Opa writes dates.
QString gregorianText(const QDate& date) {
    const auto point = DatePoint::fromParts(
        DatePoint::EXACT,
        GenealogicalCalendar::System::GREGORIAN,
        date.year(),
        date.month(),
        date.day(),
        {},
        {}
    );
    return point ? formatDatePoint(*point) : QLocale().toString(date, QLocale::ShortFormat);
}

// The first and last day the date can mean, in the Gregorian calendar.
QString coversText(const GenealogicalDate& date) {
    const auto earliest = date.earliest();
    const auto latest = date.latest();
    if (earliest && latest) {
        if (*earliest == *latest) {
            return i18nc(
                "@info one day of a date, in the Gregorian calendar",
                "%1 (Gregorian)",
                gregorianText(*earliest)
            );
        }
        return i18nc(
            "@info first and last day of a date, in the Gregorian calendar",
            "%1 – %2 (Gregorian)",
            gregorianText(*earliest),
            gregorianText(*latest)
        );
    }
    if (latest) {
        return i18nc("@info last day of a date with an open start", "until %1 (Gregorian)", gregorianText(*latest));
    }
    if (earliest) {
        return i18nc("@info first day of a date with an open end", "from %1 (Gregorian)", gregorianText(*earliest));
    }
    return u"—"_s;
}

QString pointLabel(const DateFields::Kind kind) {
    switch (kind) {
        case DateFields::Kind::Single:
            return i18nc("@label the date of a single date", "&On:");
        case DateFields::Kind::Before:
            return i18nc("@label the date of 'before …'", "&Before:");
        case DateFields::Kind::After:
            return i18nc("@label the date of 'after …'", "&After:");
        case DateFields::Kind::From:
            return i18nc("@label the date of 'from …'", "&From:");
        case DateFields::Kind::To:
            return i18nc("@label the date of 'to …'", "&To:");
        case DateFields::Kind::Between:
        case DateFields::Kind::FromTo:
            return i18nc("@label first date of 'between … and …' or 'from … to …'", "&Start:");
    }
    Q_UNREACHABLE();
}
}

GenealogicalDateEditorDialog::GenealogicalDateEditorDialog(
    const GenealogicalDate& date,
    const QString& context,
    QWidget* parent
) :
    QDialog(parent),
    ui(std::make_unique<Ui::GenealogicalDateEditorDialog>()),
    current(date) {
    ui->setupUi(this);
    points_ = {
        DatePointWidgets {
            .label = ui->startLabel,
            .quality = ui->startQualityComboBox,
            .day = ui->startDaySpinBox,
            .month = ui->startMonthComboBox,
            .year = ui->startYearSpinBox,
            .details = ui->startDetailsWidget,
            .calendar = ui->startCalendarComboBox,
            .newYearLabel = ui->startNewYearLabel,
            .newYearDay = ui->startNewYearDaySpinBox,
            .newYearMonth = ui->startNewYearMonthComboBox,
            .timeCheck = ui->startTimeCheckBox,
            .time = ui->startTimeEdit
        },
        DatePointWidgets {
            .label = ui->endLabel,
            .quality = ui->endQualityComboBox,
            .day = ui->endDaySpinBox,
            .month = ui->endMonthComboBox,
            .year = ui->endYearSpinBox,
            .details = ui->endDetailsWidget,
            .calendar = ui->endCalendarComboBox,
            .newYearLabel = ui->endNewYearLabel,
            .newYearDay = ui->endNewYearDaySpinBox,
            .newYearMonth = ui->endNewYearMonthComboBox,
            .timeCheck = ui->endTimeCheckBox,
            .time = ui->endTimeEdit
        },
    };

    if (context.isEmpty()) {
        setWindowTitle(i18nc("@title:window", "Edit Date"));
    } else {
        setWindowTitle(i18nc("@title:window, %1 says which date, such as 'Date of Birth [E0042]'", "Edit %1", context));
    }

    // The modifiers of a single date.
    const QList<std::pair<DateFields::Kind, QString>> modifiers = {
        {DateFields::Kind::Single, i18nc("date modifier", "None")},
        {DateFields::Kind::Before, i18nc("date modifier", "Before")},
        {DateFields::Kind::After, i18nc("date modifier", "After")},
    };
    for (const auto& [value, label]: modifiers) {
        ui->modifierComboBox->addItem(label, static_cast<int>(value));
    }

    const QList<std::pair<DatePoint::Quality, QString>> qualities = {
        {DatePoint::EXACT, i18nc("date quality", "Exact")},
        {DatePoint::ABOUT, i18nc("date quality", "About")},
        {DatePoint::ESTIMATED, i18nc("date quality", "Estimated")},
        {DatePoint::CALCULATED, i18nc("date quality", "Calculated")},
    };
    const QList<std::pair<GenealogicalCalendar::System, QString>> calendars = {
        {GenealogicalCalendar::System::GREGORIAN, i18nc("calendar", "Gregorian")},
        {GenealogicalCalendar::System::JULIAN, i18nc("calendar", "Julian")},
        {GenealogicalCalendar::System::FRENCH_REPUBLICAN, i18nc("calendar", "French Republican")},
    };

    for (const auto& widgets: points_) {
        for (const auto& [value, label]: qualities) {
            widgets.quality->addItem(label, QVariant::fromValue(value));
        }
        for (const auto& [value, label]: calendars) {
            widgets.calendar->addItem(label, QVariant::fromValue(value));
        }
        calendarChanged(widgets);

        connect(widgets.quality, &QComboBox::currentIndexChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
        connect(widgets.day, &QSpinBox::valueChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
        connect(widgets.month, &QComboBox::currentIndexChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
        connect(widgets.year, &QSpinBox::valueChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
        connect(widgets.calendar, &QComboBox::currentIndexChanged, this, [this, widgets] {
            {
                const QScopedValueRollback guard(updating_, true);
                calendarChanged(widgets);
            }
            fieldsChanged();
        });
        connect(widgets.newYearDay, &QSpinBox::valueChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
        connect(
            widgets.newYearMonth,
            &QComboBox::currentIndexChanged,
            this,
            &GenealogicalDateEditorDialog::fieldsChanged
        );
        connect(widgets.timeCheck, &QCheckBox::toggled, this, &GenealogicalDateEditorDialog::fieldsChanged);
        connect(widgets.time, &QTimeEdit::timeChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
    }

    // The dialog keeps its size and its buttons stay put when the second point is hidden.
    const auto& end = points_[1];
    for (auto* widget:
         std::initializer_list<QWidget*> {end.label, end.quality, end.day, end.month, end.year, end.details}) {
        auto policy = widget->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        widget->setSizePolicy(policy);
    }
    end.label->setText(i18nc("@label second date of 'between … and …' or 'from … to …'", "&End:"));

    for (auto* radio: {ui->singleRadioButton, ui->rangeRadioButton, ui->spanRadioButton}) {
        connect(radio, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                fieldsChanged();
            }
        });
    }
    connect(ui->modifierComboBox, &QComboBox::currentIndexChanged, this, &GenealogicalDateEditorDialog::fieldsChanged);
    connect(ui->textLineEdit, &QLineEdit::textEdited, this, &GenealogicalDateEditorDialog::textEdited);
    connect(ui->asWrittenLineEdit, &QLineEdit::textEdited, this, &GenealogicalDateEditorDialog::fieldsChanged);

    // The grid gives a wrapped label a different height for each text, which moves the fields while typing.
    // The hints here fit on one line.
    ui->textHintLabel->setWordWrap(false);

    if (!hasPoints(date) && !date.isNull()) {
        // A text-only date stays text until the text is edited, even when it would now be read as a date.
        ui->textLineEdit->setText(date.text());
        showFields({});
        showHint(i18n("Saved as text and not sorted."), HintLabel::Kind::Warning);
    } else {
        ui->textLineEdit->setText(formatDate(date));
        ui->asWrittenLineEdit->setText(date.text());
        showFields(DateFields::fromDate(date));
        showHint({}, HintLabel::Kind::Information);
    }

    ui->textLineEdit->setFocus();
    ui->textLineEdit->selectAll();
}

GenealogicalDateEditorDialog::~GenealogicalDateEditorDialog() = default;

std::optional<GenealogicalDate>
GenealogicalDateEditorDialog::editDate(const GenealogicalDate& date, const QString& context, QWidget* parent) {
    GenealogicalDateEditorDialog dialog(date, context, parent);
    if (dialog.exec() != Accepted) {
        return std::nullopt;
    }
    return dialog.date();
}

GenealogicalDate GenealogicalDateEditorDialog::date() const {
    return current;
}

void GenealogicalDateEditorDialog::textEdited(const QString& text) {
    const auto input = DateInput::read(text);
    switch (input.status) {
        case DateInput::Status::Empty:
            current = {};
            showFields({});
            showHint(i18n("No date. OK clears the date."), HintLabel::Kind::Information);
            break;
        case DateInput::Status::Recognised: {
            showFields(input.fields);
            // The parser does not know the wording of the source; keep what is in "As written".
            const auto withText = readFields().toDate();
            current = withText.value_or(input.date);
            showHint(input.readAsHint(), HintLabel::Kind::Information);
            break;
        }
        case DateInput::Status::NotRecognised:
            current = input.date;
            showFields({});
            showHint(i18n("Not recognised as a date. Saved as text and not sorted."), HintLabel::Kind::Warning);
            break;
        case DateInput::Status::Invalid:
            current = input.date;
            showFields(input.fields);
            showHint(input.problem, HintLabel::Kind::Error);
            break;
    }
}

void GenealogicalDateEditorDialog::fieldsChanged() {
    if (updating_) {
        return;
    }
    {
        const QScopedValueRollback guard(updating_, true);
        updateFieldStates();
    }
    const auto date = readFields().toDate();
    if (!date) {
        showHint(date.error(), HintLabel::Kind::Error);
        return;
    }
    current = *date;
    ui->textLineEdit->setText(formatDate(current));
    // The text now shows the date as Opa writes it, so "Read as" would only repeat it.
    if (current.isNull()) {
        showHint(i18n("No date. OK clears the date."), HintLabel::Kind::Information);
    } else {
        showHint({}, HintLabel::Kind::Information);
    }
}

void GenealogicalDateEditorDialog::showFields(const DateFields& fields) {
    // Showing fields must not rewrite the text the user is typing.
    const QScopedValueRollback guard(updating_, true);

    const bool single = fields.kind == DateFields::Kind::Single || fields.kind == DateFields::Kind::Before ||
                        fields.kind == DateFields::Kind::After;
    ui->singleRadioButton->setChecked(single);
    ui->rangeRadioButton->setChecked(fields.kind == DateFields::Kind::Between);
    ui->spanRadioButton->setChecked(!single && fields.kind != DateFields::Kind::Between);
    if (single) {
        ui->modifierComboBox->setCurrentIndex(ui->modifierComboBox->findData(static_cast<int>(fields.kind)));
    }

    switch (fields.kind) {
        case DateFields::Kind::From:
            // "From … to" with an open end.
            showPoint(points_[0], fields.start);
            showPoint(points_[1], {});
            break;
        case DateFields::Kind::To:
            // "From … to" with an open start.
            showPoint(points_[0], {});
            showPoint(points_[1], fields.start);
            break;
        case DateFields::Kind::Between:
        case DateFields::Kind::FromTo:
            showPoint(points_[0], fields.start);
            showPoint(points_[1], fields.end);
            break;
        default:
            // A single date has no end; keep what the end fields hold, for when the kind changes back.
            showPoint(points_[0], fields.start);
            break;
    }

    updateFieldStates();
}

DateFields GenealogicalDateEditorDialog::readFields() const {
    DateFields fields {
        .kind = selectedKind(),
        .start = readPoint(points_[0]),
        .end = readPoint(points_[1]),
        .text = ui->asWrittenLineEdit->text().trimmed(),
    };
    // "From … to" with one side left empty is open on that side.
    if (fields.kind == DateFields::Kind::FromTo && !fields.start.isEmpty() && fields.end.isEmpty()) {
        fields.kind = DateFields::Kind::From;
    } else if (fields.kind == DateFields::Kind::FromTo && fields.start.isEmpty() && !fields.end.isEmpty()) {
        fields.kind = DateFields::Kind::To;
        fields.start = std::exchange(fields.end, {});
    }
    return fields;
}

// The kind as chosen with the radio buttons; an open side of "From … to" is only known from the points.
DateFields::Kind GenealogicalDateEditorDialog::selectedKind() const {
    if (ui->rangeRadioButton->isChecked()) {
        return DateFields::Kind::Between;
    }
    if (ui->spanRadioButton->isChecked()) {
        return DateFields::Kind::FromTo;
    }
    return static_cast<DateFields::Kind>(ui->modifierComboBox->currentData().toInt());
}

void GenealogicalDateEditorDialog::updateFieldStates() const {
    const auto kind = selectedKind();
    const bool twoPoints = DateFields::hasTwoPoints(kind);

    ui->modifierComboBox->setEnabled(ui->singleRadioButton->isChecked());
    ui->modifierLabel->setEnabled(ui->singleRadioButton->isChecked());
    points_[0].label->setText(pointLabel(kind));
    const auto& end = points_[1];
    for (auto* widget:
         std::initializer_list<QWidget*> {end.label, end.quality, end.day, end.month, end.year, end.details}) {
        widget->setVisible(twoPoints);
    }

    for (const auto& point: points_) {
        // About is for a single date: the source itself is vague about when.
        if (auto* model = qobject_cast<QStandardItemModel*>(point.quality->model())) {
            auto* about = model->item(point.quality->findData(QVariant::fromValue(DatePoint::ABOUT)));
            about->setEnabled(kind == DateFields::Kind::Single);
            about->setToolTip(
                kind == DateFields::Kind::Single ? QString() : i18n("Only a single date can be approximate.")
            );
        }

        const auto calendar = selectedCalendar(point);
        const DateFields::Point fields {
            .month = point.month->currentData().toInt(),
            .year = point.year->value(),
            .calendar = calendar,
        };
        point.day->setMaximum(fields.maximumDay());
        const bool hasDay = point.day->value() > 0;
        point.timeCheck->setEnabled(hasDay);
        point.time->setEnabled(hasDay && point.timeCheck->isChecked());

        // A calendar with a fixed start of the year, such as the French Republican one, cannot have another.
        const bool canHaveNewYear = !GenealogicalCalendar::get(calendar).hasFixedNewYear();
        if (!canHaveNewYear) {
            showNewYear(point, std::nullopt);
        }
        point.newYearDay->setMaximum(newYearMaximumDay(point.newYearMonth->currentData().toInt()));
        const auto newYearTip = canHaveNewYear
                                    ? i18n(
                                          "The day the year number went up in the source, such as 25 March in "
                                          "England until 1752"
                                      )
                                    : i18n("The year of this calendar always starts on the same day.");
        for (auto* widget: std::initializer_list<QWidget*> {point.newYearLabel, point.newYearDay, point.newYearMonth}) {
            widget->setEnabled(canHaveNewYear);
            widget->setToolTip(newYearTip);
        }
    }
}

void GenealogicalDateEditorDialog::showHint(const QString& text, const HintLabel::Kind kind) const {
    const bool acceptable = kind != HintLabel::Kind::Error;
    // Only a date with points has wording of its own; a text-only date is all wording.
    ui->asWrittenLineEdit->setEnabled(hasPoints(current));
    ui->asWrittenLabel->setEnabled(hasPoints(current));
    ui->coversValueLabel->setText(acceptable ? coversText(current) : u"—"_s);

    // An empty hint still takes a line, so the fields don't move while typing.
    ui->textHintLabel->setHint(text.isEmpty() ? u"\u00A0"_s : text, kind);
    ui->textLineEdit->setAccessibleDescription(text);
    ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(acceptable);
}
