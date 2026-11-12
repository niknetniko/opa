/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

#include <QWidget>
#include <optional>

class QAction;
class QLineEdit;

/**
 * A field in a form for one person: the person with their dates (see personSummary), a Select… button to choose an
 * existing person and a New… button to create one. The field can be cleared.
 */
class PersonField : public QWidget {
    Q_OBJECT

public:
    explicit PersonField(QWidget* parent = nullptr);

    [[nodiscard]] std::optional<IntegerPrimaryKey> person() const;

    void setPerson(std::optional<IntegerPrimaryKey> personId);

    void setPlaceholderText(const QString& text) const;

Q_SIGNALS:
    void personChanged(std::optional<IntegerPrimaryKey> personId);

private:
    QLineEdit* edit;
    QAction* clearAction;
    std::optional<IntegerPrimaryKey> current;
};
