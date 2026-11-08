/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "genealogical_date.h"

#include <QLocale>
#include <QString>

/*
 * TODO: THIS FORMATTER IS A PLACEHOLDER, like the parser in date_parser.h.
 *
 * It writes dates in a single simple form ("about 12 March 1850", "between 1850 and 1855", "4 Ventôse an XIII",
 * "10 February 1700 (Julian) (new year 25 March)") that parseDate() reads back. It builds sentences from single
 * translated words, and does not write the text ("as written") of a date that has points. Replace it together with the
 * parser.
 */

/**
 * A date as shown to the user: the text of a text-only date, nothing for a null date.
 */
[[nodiscard]] QString formatDate(const GenealogicalDate& date, const QLocale& locale = QLocale());

/**
 * One point of a date, with its quality and calendar: "about 12 March 1850", "Ventôse an XIII".
 */
[[nodiscard]] QString formatDatePoint(const DatePoint& point, const QLocale& locale = QLocale());

/**
 * The years of birth and death of a person, as in a list of people: "1823–1890", "1886–", "–1921".
 * Empty if neither date has a year. The years are Gregorian, from the earliest day of each date (or the latest if the
 * date has no earliest day).
 */
[[nodiscard]] QString formatLifeSpan(const GenealogicalDate& born, const GenealogicalDate& died);
