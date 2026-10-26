/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "genealogical_date_edit.h"

#include "dates/date_fields.h"
#include "dates/date_formatter.h"
#include "dates/genealogical_date_editor_dialog.h"
#include "hint_label.h"

#include <KLocalizedString>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

GenealogicalDateEdit::GenealogicalDateEdit(QWidget* parent) :
    QWidget(parent),
    lineEdit(new QLineEdit(this)),
    editorButton(new QPushButton(this)),
    hintLabel(new HintLabel(this)) {
    lineEdit->setPlaceholderText(i18n("Optional, e.g. \"abt 1850\""));
    lineEdit->setClearButtonEnabled(true);

    editorButton->setIcon(QIcon::fromTheme(QStringLiteral("edit-entry")));
    editorButton->setToolTip(i18n("Edit the date field by field…"));
    editorButton->setAccessibleName(i18n("Edit date…"));

    auto* fieldLayout = new QHBoxLayout;
    fieldLayout->addWidget(lineEdit);
    fieldLayout->addWidget(editorButton);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->addLayout(fieldLayout);
    layout->addWidget(hintLabel);
    hintLabel->hide();

    setFocusProxy(lineEdit);

    // Only typing is read; setDate() shows a date without reading its text back.
    connect(lineEdit, &QLineEdit::textEdited, this, &GenealogicalDateEdit::readText);
    connect(editorButton, &QPushButton::clicked, this, &GenealogicalDateEdit::openEditor);
}

GenealogicalDate GenealogicalDateEdit::date() const {
    return current;
}

void GenealogicalDateEdit::setDate(const GenealogicalDate& date) {
    // formatDate() gives the text of a text-only date. That text stays text until it is edited, even when it would now
    // be read as a date.
    lineEdit->setText(formatDate(date));
    const bool textOnly = !date.isNull() && !date.start() && !date.end();
    showHint(textOnly ? i18n("Saved as text and not sorted.") : QString(), HintLabel::Kind::Warning);
    if (current != date) {
        current = date;
        Q_EMIT dateChanged(current);
    }
}

void GenealogicalDateEdit::setContextProvider(std::function<QString()> provider) {
    contextProvider = std::move(provider);
}

void GenealogicalDateEdit::readText(const QString& text) {
    const auto input = DateInput::read(text);
    switch (input.status) {
        case DateInput::Status::Empty:
            showHint({}, HintLabel::Kind::Information);
            break;
        case DateInput::Status::Recognised:
            showHint(input.readAsHint(), HintLabel::Kind::Information);
            break;
        case DateInput::Status::NotRecognised:
            showHint(i18n("Not recognised as a date. Saved as text and not sorted."), HintLabel::Kind::Warning);
            break;
        case DateInput::Status::Invalid:
            showHint(
                i18nc("%1 says what is wrong with the date", "%1 Saved as text and not sorted.", input.problem),
                HintLabel::Kind::Warning
            );
            break;
    }

    if (current != input.date) {
        current = input.date;
        Q_EMIT dateChanged(current);
    }
}

void GenealogicalDateEdit::openEditor() {
    const auto context = contextProvider ? contextProvider() : QString();
    if (const auto date = GenealogicalDateEditorDialog::editDate(current, context, this)) {
        setDate(*date);
    }
}

void GenealogicalDateEdit::showHint(const QString& text, HintLabel::Kind kind) {
    hintLabel->setHint(text, kind);
    hintLabel->setVisible(!text.isEmpty());
    lineEdit->setAccessibleDescription(text);
}
