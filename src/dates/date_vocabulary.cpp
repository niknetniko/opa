/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "date_vocabulary.h"

#include <KLocalizedString>
#include <array>

using namespace Qt::Literals::StringLiterals;

DateVocabulary DateVocabulary::localized() {
    return {
        .before = {i18nc("date, as in 'before 1850'", "before")},
        .after = {i18nc("date, as in 'after 1850'", "after")},
        .between = {i18nc("date, as in 'between 1850 and 1860'", "between")},
        .betweenAnd = {i18nc("date, as in 'between 1850 and 1860'", "and")},
        .from = {i18nc("date, as in 'from 1850 to 1860'", "from")},
        .to = {i18nc("date, as in 'from 1850 to 1860'", "to")},
        .about = {i18nc("date, as in 'about 1850'", "about")},
        .estimated = {i18nc("date, as in 'estimated 1850'", "estimated")},
        .calculated = {i18nc("date, as in 'calculated 1850'", "calculated")},
        .julian = {i18nc("date in the Julian calendar, as in '12 March 1700 (Julian)'", "Julian")},
        .gregorian = {i18nc("date in the Gregorian calendar, as in '12 March 1700 (Gregorian)'", "Gregorian")},
        .frenchYear = {i18nc("year of the French Republican calendar, as in '4 Ventôse an XIII'", "an")},
        .newYear = {i18nc("day the year starts on, as in '10 February 1700 (new year 25 March)'", "new year")},
    };
}

static QStringList normalizedWords(const QStringList& localized, const QStringList& english) {
    QStringList result;
    for (const auto& word: localized + english) {
        auto normalized = word.toLower();
        if (normalized.endsWith(u'.')) {
            normalized.chop(1);
        }
        if (!normalized.isEmpty() && !result.contains(normalized)) {
            result.append(normalized);
        }
    }
    return result;
}

DateVocabulary DateVocabulary::forParsing() {
    const auto words = localized();
    return {
        .before = normalizedWords(words.before, {u"before"_s, u"bef"_s}),
        .after = normalizedWords(words.after, {u"after"_s, u"aft"_s}),
        .between = normalizedWords(words.between, {u"between"_s, u"bet"_s, u"btw"_s}),
        .betweenAnd = normalizedWords(words.betweenAnd, {u"and"_s}),
        .from = normalizedWords(words.from, {u"from"_s}),
        .to = normalizedWords(words.to, {u"to"_s}),
        .about = normalizedWords(words.about, {u"about"_s, u"abt"_s, u"ca"_s, u"c"_s, u"circa"_s}),
        .estimated = normalizedWords(words.estimated, {u"estimated"_s, u"est"_s}),
        .calculated = normalizedWords(words.calculated, {u"calculated"_s, u"calc"_s, u"cal"_s}),
        .julian = normalizedWords(words.julian, {u"julian"_s, u"os"_s, u"o.s"_s}),
        .gregorian = normalizedWords(words.gregorian, {u"gregorian"_s, u"ns"_s, u"n.s"_s}),
        .frenchYear = normalizedWords(words.frenchYear, {u"an"_s}),
        .newYear = normalizedWords(words.newYear, {u"new year"_s}),
    };
}

QString toRoman(int value) {
    static constexpr std::array<std::pair<int, QLatin1StringView>, 7> digits {{
        {50, "L"_L1},
        {40, "XL"_L1},
        {10, "X"_L1},
        {9, "IX"_L1},
        {5, "V"_L1},
        {4, "IV"_L1},
        {1, "I"_L1},
    }};
    QString result;
    for (const auto& [digit, letters]: digits) {
        while (value >= digit) {
            result += letters;
            value -= digit;
        }
    }
    return result;
}

int fromRoman(const QString& text) {
    // Only small numbers are needed; check by writing every candidate back.
    const auto upper = text.toUpper();
    for (int value = 1; value < 90; ++value) {
        if (toRoman(value) == upper) {
            return value;
        }
    }
    return 0;
}
