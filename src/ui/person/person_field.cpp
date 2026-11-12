/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_field.h"

#include "person_chooser.h"
#include "person_create_dialog.h"
#include "person_label.h"

#include <KLocalizedString>
#include <QAction>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>

using namespace Qt::StringLiterals;

PersonField::PersonField(QWidget* parent) : QWidget(parent) {
    edit = new QLineEdit(this);
    edit->setReadOnly(true);
    edit->setPlaceholderText(i18nc("@info:placeholder no person chosen", "Not chosen"));

    // The field is read-only, so the clear button of QLineEdit does not show; this action does the same.
    clearAction = edit->addAction(QIcon::fromTheme(u"edit-clear"_s), QLineEdit::TrailingPosition);
    clearAction->setToolTip(i18nc("@info:tooltip", "Clear"));
    clearAction->setVisible(false);
    connect(clearAction, &QAction::triggered, this, [this] { setPerson(std::nullopt); });

    auto* selectButton = new QPushButton(i18nc("@action:button", "Select…"), this);
    connect(selectButton, &QPushButton::clicked, this, [this] {
        if (const auto id = PersonChooser::selectPerson(this); id.isValid()) {
            setPerson(id.toLongLong());
        }
    });

    auto* newButton = new QPushButton(i18nc("@action:button", "New…"), this);
    connect(newButton, &QPushButton::clicked, this, [this] {
        PersonCreateDialog dialog(this);
        dialog.exec();
        if (dialog.addedPersonId.isValid()) {
            setPerson(dialog.addedPersonId.toLongLong());
        }
    });

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins({});
    layout->addWidget(edit, 1);
    layout->addWidget(selectButton);
    layout->addWidget(newButton);
    setFocusProxy(edit);
}

std::optional<IntegerPrimaryKey> PersonField::person() const {
    return current;
}

void PersonField::setPerson(const std::optional<IntegerPrimaryKey> personId) {
    current = personId;
    edit->setText(personId ? personSummary(*personId) : QString());
    edit->setCursorPosition(0);
    clearAction->setVisible(personId.has_value());
    Q_EMIT personChanged(personId);
}

void PersonField::setPlaceholderText(const QString& text) const {
    edit->setPlaceholderText(text);
}
