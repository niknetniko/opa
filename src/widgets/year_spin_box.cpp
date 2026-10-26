/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "year_spin_box.h"

#include "dates/date_vocabulary.h"

#include <QLineEdit>

using namespace Qt::Literals::StringLiterals;

YearSpinBox::YearSpinBox(QWidget* parent) : QSpinBox(parent) {
}

void YearSpinBox::setRoman(const bool roman) {
    if (this->roman == roman) {
        return;
    }
    this->roman = roman;
    // Rewrite the text of the current value in the new form.
    lineEdit()->setText(textFromValue(value()));
    updateGeometry();
}

QString YearSpinBox::textFromValue(const int value) const {
    // Larger numbers stay digits: they are not French Republican years, and the spin box sizes itself for its maximum.
    if (roman && value > 0 && value <= romanMaximum) {
        return toRoman(value);
    }
    return QSpinBox::textFromValue(value);
}

int YearSpinBox::valueFromText(const QString& text) const {
    if (roman) {
        if (const auto value = fromRoman(text.trimmed()); value > 0) {
            return value;
        }
    }
    return QSpinBox::valueFromText(text);
}

QValidator::State YearSpinBox::validate(QString& text, int& pos) const {
    if (!roman) {
        return QSpinBox::validate(text, pos);
    }
    const auto trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed == specialValueText()) {
        return QSpinBox::validate(text, pos);
    }
    if (const auto value = fromRoman(trimmed); value > 0) {
        return value >= minimum() && value <= maximum() ? QValidator::Acceptable : QValidator::Invalid;
    }
    // Part of a numeral, such as "XI" on the way to "XIV", or digits.
    static const auto numerals = u"IVXLivxl"_s;
    if (std::ranges::all_of(trimmed, [](const QChar c) { return numerals.contains(c); })) {
        return QValidator::Intermediate;
    }
    return QSpinBox::validate(text, pos);
}
