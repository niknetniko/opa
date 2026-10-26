/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "date_parser.h"

#include "date_vocabulary.h"

#include <QRegularExpression>
#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace {
using System = GenealogicalCalendar::System;

QString withoutAccents(const QString& text) {
    QString result;
    for (const auto character: text.normalized(QString::NormalizationForm_D)) {
        if (character.category() != QChar::Mark_NonSpacing) {
            result.append(character);
        }
    }
    return result;
}

// Lower case words without accents, brackets, commas or a trailing dot: "(Julian)" becomes "julian", "ca." "ca".
QStringList tokenize(const QString& text) {
    static const QRegularExpression whitespace(u"\\s+"_s);
    QStringList tokens;
    for (auto word: text.split(whitespace, Qt::SkipEmptyParts)) {
        word = withoutAccents(word.toLower());
        while (word.startsWith(u'(')) {
            word.remove(0, 1);
        }
        while (word.endsWith(u')') || word.endsWith(u',')) {
            word.chop(1);
        }
        if (word.endsWith(u'.')) {
            word.chop(1);
        }
        if (!word.isEmpty()) {
            tokens.append(word);
        }
    }
    return tokens;
}

struct MonthName {
    QStringList words;
    System calendar;
    int month;
};

QList<MonthName> monthNames(const QLocale& locale) {
    QList<MonthName> result;
    const auto add = [&result](const QString& name, const System calendar, const int month) {
        const auto words = tokenize(name);
        const bool known = std::ranges::any_of(result, [&words](const MonthName& existing) {
            return existing.words == words;
        });
        if (!words.isEmpty() && !known) {
            result.append({.words = words, .calendar = calendar, .month = month});
        }
    };

    for (const auto& names: {locale, QLocale(QLocale::English)}) {
        for (int month = 1; month <= 12; ++month) {
            for (const auto format: {QLocale::LongFormat, QLocale::ShortFormat}) {
                add(names.monthName(month, format), System::GREGORIAN, month);
                add(names.standaloneMonthName(month, format), System::GREGORIAN, month);
            }
        }
    }
    const auto& french = GenealogicalCalendar::get(System::FRENCH_REPUBLICAN);
    for (const auto& names: {locale, QLocale::c()}) {
        for (int month = 1; month <= french.monthsInYear(1); ++month) {
            add(french.monthName(names, month, 1, QLocale::LongFormat), System::FRENCH_REPUBLICAN, month);
        }
    }
    // Names of more than one word first, so "complementary days" is not read as something shorter.
    std::ranges::stable_sort(result, std::greater {}, [](const MonthName& name) { return name.words.size(); });
    return result;
}

bool isDayFirst(const QLocale& locale) {
    const auto format = locale.dateFormat(QLocale::ShortFormat);
    const auto day = format.indexOf(u'd');
    const auto month = format.indexOf(u'M');
    return day < 0 || month < 0 || day < month;
}

qsizetype indexOfWords(const QStringList& tokens, const QStringList& words) {
    for (qsizetype index = 0; index + words.size() <= tokens.size(); ++index) {
        if (tokens.mid(index, words.size()) == words) {
            return index;
        }
    }
    return -1;
}

class Parser {
public:
    explicit Parser(const QLocale& locale) :
        words(DateVocabulary::forParsing()),
        months(monthNames(locale)),
        dayFirst(isDayFirst(locale)) {
    }

    [[nodiscard]] std::optional<DateFields> date(const QStringList& tokens) const {
        if (tokens.isEmpty()) {
            return std::nullopt;
        }
        const auto& first = tokens.first();
        const auto rest = tokens.mid(1);

        if (words.between.contains(first)) {
            const auto index = indexOfAny(rest, words.betweenAnd);
            const auto start = index < 0 ? std::nullopt : point(rest.mid(0, index));
            const auto end = index < 0 ? std::nullopt : point(rest.mid(index + 1));
            if (!start || !end) {
                return std::nullopt;
            }
            return DateFields {.kind = Kind::Between, .start = *start, .end = *end};
        }
        if (words.from.contains(first)) {
            const auto index = indexOfAny(rest, words.to);
            const auto start = point(rest.mid(0, index));
            if (!start) {
                return std::nullopt;
            }
            if (index < 0) {
                return DateFields {.kind = Kind::From, .start = *start, .end = {}};
            }
            const auto end = point(rest.mid(index + 1));
            if (!end) {
                return std::nullopt;
            }
            return DateFields {.kind = Kind::FromTo, .start = *start, .end = *end};
        }
        if (words.to.contains(first)) {
            const auto end = point(rest);
            if (!end) {
                return std::nullopt;
            }
            return DateFields {.kind = Kind::To, .start = *end, .end = {}};
        }

        auto kind = Kind::Single;
        auto pointTokens = tokens;
        if (words.before.contains(first)) {
            kind = Kind::Before;
            pointTokens = rest;
        } else if (words.after.contains(first)) {
            kind = Kind::After;
            pointTokens = rest;
        }
        const auto single = point(pointTokens);
        if (!single) {
            return std::nullopt;
        }
        return DateFields {.kind = kind, .start = *single, .end = {}};
    }

private:
    using Kind = DateFields::Kind;

    static qsizetype indexOfAny(const QStringList& tokens, const QStringList& separators) {
        const auto found = std::ranges::find_if(tokens, [&separators](const QString& token) {
            return separators.contains(token);
        });
        return found == tokens.end() ? -1 : std::distance(tokens.begin(), found);
    }

    [[nodiscard]] std::optional<DateFields::Point> point(QStringList tokens) const {
        DateFields::Point result;
        if (!takeNewYear(tokens, result)) {
            return std::nullopt;
        }
        if (!tokens.isEmpty()) {
            if (words.about.contains(tokens.first())) {
                result.quality = DatePoint::ABOUT;
                tokens.removeFirst();
            } else if (words.estimated.contains(tokens.first())) {
                result.quality = DatePoint::ESTIMATED;
                tokens.removeFirst();
            } else if (words.calculated.contains(tokens.first())) {
                result.quality = DatePoint::CALCULATED;
                tokens.removeFirst();
            }
        }

        // The calendar marker and the time can be anywhere after the quality.
        bool calendarGiven = false;
        QStringList rest;
        for (const auto& token: tokens) {
            if (words.julian.contains(token)) {
                result.calendar = System::JULIAN;
                calendarGiven = true;
            } else if (words.gregorian.contains(token)) {
                result.calendar = System::GREGORIAN;
                calendarGiven = true;
            } else if (const auto time = QTime::fromString(token, u"H:mm"_s); token.contains(u':') && time.isValid()) {
                if (result.time) {
                    return std::nullopt;
                }
                result.time = time;
            } else {
                rest.append(token);
            }
        }
        if (rest.isEmpty()) {
            return std::nullopt;
        }
        if (rest.size() == 1 && numeric(rest.first(), result)) {
            return result;
        }

        for (const auto& name: months) {
            const auto index = indexOfWords(rest, name.words);
            if (index < 0) {
                continue;
            }
            if (name.calendar == System::FRENCH_REPUBLICAN) {
                if (calendarGiven) {
                    return std::nullopt;
                }
                result.calendar = System::FRENCH_REPUBLICAN;
            }
            result.month = name.month;
            const auto before = rest.mid(0, index);
            if (before.size() > 1) {
                return std::nullopt;
            }
            if (before.size() == 1) {
                bool ok = false;
                result.day = before.first().toInt(&ok);
                if (!ok) {
                    return std::nullopt;
                }
            }
            return year(rest.mid(index + name.words.size()), result) ? std::optional(result) : std::nullopt;
        }
        return year(rest, result) ? std::optional(result) : std::nullopt;
    }

    // Takes "new year 25 march" out of the tokens. Returns false when the words are there but not a day and month.
    bool takeNewYear(QStringList& tokens, DateFields::Point& result) const {
        for (const auto& phrase: words.newYear) {
            const auto phraseWords = tokenize(phrase);
            const auto index = indexOfWords(tokens, phraseWords);
            if (index < 0) {
                continue;
            }
            const auto dayIndex = index + phraseWords.size();
            bool ok = false;
            const int day = dayIndex < tokens.size() ? tokens.at(dayIndex).toInt(&ok) : 0;
            if (!ok) {
                return false;
            }
            for (const auto& name: months) {
                if (name.calendar != System::GREGORIAN || tokens.mid(dayIndex + 1, name.words.size()) != name.words) {
                    continue;
                }
                result.newYear = GenealogicalCalendar::NewYear {.month = name.month, .day = day};
                tokens.remove(index, phraseWords.size() + 1 + name.words.size());
                return true;
            }
            return false;
        }
        return true;
    }

    // "1850", or for the French Republican calendar "an XIII", "XIII" or "13".
    bool year(QStringList tokens, DateFields::Point& result) const {
        bool french = result.calendar == System::FRENCH_REPUBLICAN;
        if (!tokens.isEmpty() && words.frenchYear.contains(tokens.first())) {
            french = true;
            tokens.removeFirst();
        }
        if (tokens.size() != 1) {
            return false;
        }
        bool ok = false;
        int value = tokens.first().toInt(&ok);
        if (!ok && french) {
            value = fromRoman(tokens.first());
            ok = value > 0;
        }
        if (!ok || value < 0) {
            return false;
        }
        if (french) {
            result.calendar = System::FRENCH_REPUBLICAN;
        }
        result.year = value;
        return true;
    }

    // "1850", "1850-03", "1850-03-12", "12-03-1850", "12/03/1850" or "03-1850".
    bool numeric(const QString& token, DateFields::Point& result) const {
        static const QRegularExpression iso(u"^(\\d{1,4})(?:-(\\d{1,2})(?:-(\\d{1,2}))?)?$"_s);
        static const QRegularExpression dayMonthYear(u"^(\\d{1,2})[-/.](\\d{1,2})[-/.](\\d{1,4})$"_s);
        static const QRegularExpression monthYear(u"^(\\d{1,2})[-/.](\\d{3,4})$"_s);

        if (const auto match = iso.match(token); match.hasMatch()) {
            result.year = match.captured(1).toInt();
            result.month = match.captured(2).toInt();
            result.day = match.captured(3).toInt();
            return true;
        }
        if (const auto match = dayMonthYear.match(token); match.hasMatch()) {
            result.day = match.captured(dayFirst ? 1 : 2).toInt();
            result.month = match.captured(dayFirst ? 2 : 1).toInt();
            result.year = match.captured(3).toInt();
            return true;
        }
        if (const auto match = monthYear.match(token); match.hasMatch()) {
            result.month = match.captured(1).toInt();
            result.year = match.captured(2).toInt();
            return true;
        }
        return false;
    }

    DateVocabulary words;
    QList<MonthName> months;
    bool dayFirst;
};
}

std::optional<DateFields> parseDate(const QString& text, const QLocale& locale) {
    return Parser(locale).date(tokenize(text));
}
