/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QString>
#include <QStringList>

/**
 * The words used to write dates, shared by the formatter and the parser so that the parser reads what the formatter
 * writes.
 *
 * TODO: part of the placeholder parser and formatter (see date_parser.h).
 */
struct DateVocabulary {
    // The first word of each list is the one the formatter writes.
    QStringList before;
    QStringList after;
    QStringList between;
    QStringList betweenAnd;
    QStringList from;
    QStringList to;
    QStringList about;
    QStringList estimated;
    QStringList calculated;
    QStringList julian;
    QStringList gregorian;
    // Before the year of the French Republican calendar: "an XIII".
    QStringList frenchYear;
    // Before the start of the year, as in "10 February 1700 (new year 25 March)". Can be more than one word.
    QStringList newYear;

    /**
     * The words in the UI language. The parser also accepts the English words and abbreviations (abt, bef, …).
     */
    static DateVocabulary localized();

    /**
     * The words in the UI language followed by the English words, all lower case and without a trailing dot.
     */
    static DateVocabulary forParsing();
};

/**
 * Roman numerals for the years of the French Republican calendar.
 */
QString toRoman(int value);

/**
 * The value of a Roman numeral, or 0 when the text is not one.
 */
int fromRoman(const QString& text);
