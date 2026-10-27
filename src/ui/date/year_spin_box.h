/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QSpinBox>

/**
 * A spin box for a year, which can show the year in Roman numerals, as the French Republican calendar writes it.
 *
 * In Roman mode, typing digits still works.
 */
class YearSpinBox : public QSpinBox {
    Q_OBJECT

public:
    explicit YearSpinBox(QWidget* parent = nullptr);

    void setRoman(bool roman);

protected:
    [[nodiscard]] QString textFromValue(int value) const override;
    [[nodiscard]] int valueFromText(const QString& text) const override;
    QValidator::State validate(QString& text, int& pos) const override;

private:
    // fromRoman() reads numerals up to this value.
    static constexpr int romanMaximum = 89;

    bool roman = false;
};
