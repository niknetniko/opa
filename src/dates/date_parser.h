/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "date_fields.h"

#include <QLocale>
#include <QString>
#include <optional>

/*
 * TODO: THIS PARSER IS A PLACEHOLDER, so the date field and dialog work. Keep the interface (text in, DateFields out)
 * so a real parser can be dropped in. No existing library fits: GEDCOM date libraries only read English GEDCOM syntax,
 * and general parsers (chrono, dateparser) know no qualifiers, ranges or historical calendars. Plan for the real one:
 * the structure of chrono (small parsers per format, then refiners that merge results), and the words and tests of
 * Gramps (gramps/gen/datehandler: qualifiers, month spellings such as "7ber" and "xbris", per language).
 *
 * It reads what formatDate() writes, plus a few common forms:
 *
 * - a point: "1850", "March 1850", "12 March 1850", "1850-03-12", "12-03-1850" (day and month in the order of the
 *   locale), with an optional quality before it ("about", "abt", "est", "calc"), a time after it ("14:30"),
 *   "(Julian)" for the Julian calendar and "(new year 25 March)" for the start of the year. French Republican months
 *   set that calendar: "4 Ventôse an XIII".
 * - "before …", "after …", "between … and …", "from … to …", "from …" and "to …".
 *
 * Month names come from the locale and English; keywords from the UI language and English.
 */

/**
 * The fields of a typed date, not yet checked (see DateFields::toDate()), or nothing when the text is not a date
 * this parser knows.
 */
[[nodiscard]] std::optional<DateFields> parseDate(const QString& text, const QLocale& locale = QLocale());
