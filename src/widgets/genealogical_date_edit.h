/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "dates/genealogical_date.h"
#include "widgets/hint_label.h"

#include <QWidget>
#include <functional>

class QLineEdit;
class QPushButton;

/**
 * A field for a GenealogicalDate: a line edit to type the date, a button that opens the date editor dialog, and a
 * hint line that says how the text was read.
 *
 * Text that is not recognised as a date is kept as a text-only date, so nothing typed is lost.
 */
class GenealogicalDateEdit : public QWidget {
    Q_OBJECT

public:
    explicit GenealogicalDateEdit(QWidget* parent = nullptr);

    /**
     * The date as typed: null when empty, text-only when not recognised.
     */
    [[nodiscard]] GenealogicalDate date() const;

    void setDate(const GenealogicalDate& date);

    /**
     * Gives the date editor dialog its title, such as "Date of Birth [E0042]". Called when the dialog opens.
     */
    void setContextProvider(std::function<QString()> provider);

Q_SIGNALS:
    void dateChanged(const GenealogicalDate& date);

private:
    void readText(const QString& text);
    void openEditor();
    void showHint(const QString& text, HintLabel::Kind kind);

    QLineEdit* lineEdit;
    QPushButton* editorButton;
    HintLabel* hintLabel;
    GenealogicalDate current;
    std::function<QString()> contextProvider;
};
