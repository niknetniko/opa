/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "dates/date_fields.h"
#include "dates/genealogical_date.h"
#include "widgets/hint_label.h"

#include <QDialog>
#include <array>
#include <memory>
#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QTimeEdit;
class YearSpinBox;

namespace Ui {
class GenealogicalDateEditorDialog;
}

/**
 * The widgets of one point of the date editor dialog.
 */
struct DatePointWidgets {
    QLabel* label;
    QComboBox* quality;
    QSpinBox* day;
    QComboBox* month;
    YearSpinBox* year;
    // The second line: calendar, start of the year and time.
    QWidget* details;
    QComboBox* calendar;
    QLabel* newYearLabel;
    QSpinBox* newYearDay;
    QComboBox* newYearMonth;
    QCheckBox* timeCheck;
    QTimeEdit* time;
};

/**
 * Builds a date field by field, and shows how typed text was read.
 *
 * The text field and the fields follow each other: typing fills the fields, changing a field rewrites the text.
 * Text that is not recognised as a date is kept as a text-only date.
 */
class GenealogicalDateEditorDialog : public QDialog {
    Q_OBJECT

public:
    /**
     * @param context What the date is, for the window title, such as "Date of Birth [E0042]". Can be empty.
     */
    GenealogicalDateEditorDialog(const GenealogicalDate& date, const QString& context, QWidget* parent);
    ~GenealogicalDateEditorDialog() override;

    /**
     * Shows the dialog. Returns nothing on Cancel; a null date means the date was cleared.
     */
    static std::optional<GenealogicalDate>
    editDate(const GenealogicalDate& date, const QString& context, QWidget* parent);

    [[nodiscard]] GenealogicalDate date() const;

private:
    void textEdited(const QString& text);
    void fieldsChanged();
    void showFields(const DateFields& fields);
    [[nodiscard]] DateFields readFields() const;
    [[nodiscard]] DateFields::Kind selectedKind() const;
    void updateFieldStates() const;
    // An error disables OK; information and warnings do not.
    void showHint(const QString& text, HintLabel::Kind kind) const;

    std::unique_ptr<Ui::GenealogicalDateEditorDialog> ui;
    std::array<DatePointWidgets, 2> points_;
    GenealogicalDate current;
    // Set while the dialog fills the fields itself, so their change signals do not rewrite the date.
    bool updating_ = false;
};
