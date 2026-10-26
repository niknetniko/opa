/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "dates/genealogical_calendar.h"

#include <QCalendar>
#include <QDate>
#include <QTest>
#include <optional>

using namespace Qt::Literals::StringLiterals;

using System = GenealogicalCalendar::System;
using NewYear = GenealogicalCalendar::NewYear;

Q_DECLARE_METATYPE(std::optional<NewYear>)

static QDate julian(int year, int month, int day) {
    return {year, month, day, QCalendar(QCalendar::System::Julian)};
}

static const GenealogicalCalendar& french() {
    return GenealogicalCalendar::get(System::FRENCH_REPUBLICAN);
}

class GenealogicalCalendarTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void getReturnsSameInstance() {
        QCOMPARE(&GenealogicalCalendar::get(System::GREGORIAN), &GenealogicalCalendar::get(System::GREGORIAN));
        QVERIFY(&GenealogicalCalendar::get(System::GREGORIAN) != &GenealogicalCalendar::get(System::JULIAN));
        QVERIFY(&GenealogicalCalendar::get(System::JULIAN) != &french());
    }

    void frenchToDate_data() {
        QTest::addColumn<int>("year");
        QTest::addColumn<int>("month");
        QTest::addColumn<int>("day");
        QTest::addColumn<QDate>("expected");

        QTest::newRow("1 Vendémiaire I") << 1 << 1 << 1 << QDate(1792, 9, 22);
        QTest::newRow("5th complementary day I") << 1 << 13 << 5 << QDate(1793, 9, 21);
        QTest::newRow("1 Vendémiaire II") << 2 << 1 << 1 << QDate(1793, 9, 22);
        QTest::newRow("1 Vendémiaire IV, after sextile year III") << 4 << 1 << 1 << QDate(1795, 9, 23);
        QTest::newRow("1 Vendémiaire XI") << 11 << 1 << 1 << QDate(1802, 9, 23);
        QTest::newRow("1st complementary day XI") << 11 << 13 << 1 << QDate(1803, 9, 18);
        QTest::newRow("6th complementary day XI") << 11 << 13 << 6 << QDate(1803, 9, 23);
        QTest::newRow("1 Vendémiaire XII, after sextile year XI") << 12 << 1 << 1 << QDate(1803, 9, 24);
        QTest::newRow("5th complementary day XII") << 12 << 13 << 5 << QDate(1804, 9, 22);
        QTest::newRow("1 Vendémiaire XIII") << 13 << 1 << 1 << QDate(1804, 9, 23);
        QTest::newRow("1 Ventôse XIII") << 13 << 6 << 1 << QDate(1805, 2, 20);
        QTest::newRow("4 Ventôse XIII") << 13 << 6 << 4 << QDate(1805, 2, 23);
        QTest::newRow("30 Ventôse XIII") << 13 << 6 << 30 << QDate(1805, 3, 21);
        QTest::newRow("10 Nivôse XIV, last day in use") << 14 << 4 << 10 << QDate(1805, 12, 31);
        QTest::newRow("5th complementary day XIV") << 14 << 13 << 5 << QDate(1806, 9, 22);
    }

    void frenchToDate() {
        QFETCH(int, year);
        QFETCH(int, month);
        QFETCH(int, day);
        QFETCH(QDate, expected);

        QCOMPARE(french().dateFromParts(year, month, day), expected);
    }

    void frenchDaysAreConsecutive() {
        // Walk every day of years I to XIV: each day must follow the previous one without gaps or overlaps.
        QDate previous = QDate(1792, 9, 21);
        int days = 0;
        for (int year = 1; year <= 14; ++year) {
            for (int month = 1; month <= french().monthsInYear(year); ++month) {
                for (int day = 1; day <= french().daysInMonth(month, year); ++day) {
                    const auto date = french().dateFromParts(year, month, day);
                    QVERIFY2(date.isValid(), qPrintable(u"%1/%2/%3"_s.arg(day).arg(month).arg(year)));
                    QCOMPARE(previous.daysTo(date), 1);
                    previous = date;
                    ++days;
                }
            }
        }
        QCOMPARE(previous, QDate(1806, 9, 22));
        // Fourteen years of 365 days, plus the sextile years III, VII and XI.
        QCOMPARE(days, 14 * 365 + 3);
    }

    void frenchInvalid_data() {
        QTest::addColumn<int>("year");
        QTest::addColumn<int>("month");
        QTest::addColumn<int>("day");

        QTest::newRow("6th complementary day in a normal year") << 10 << 13 << 6;
        QTest::newRow("6th complementary day in year IV") << 4 << 13 << 6;
        QTest::newRow("7th complementary day in a sextile year") << 3 << 13 << 7;
        QTest::newRow("day 31") << 1 << 1 << 31;
        QTest::newRow("day 0") << 1 << 1 << 0;
        QTest::newRow("negative day") << 1 << 1 << -1;
        QTest::newRow("month 14") << 1 << 14 << 1;
        QTest::newRow("month 0") << 1 << 0 << 1;
        QTest::newRow("year 0") << 0 << 1 << 1;
        QTest::newRow("negative year") << -1 << 1 << 1;
        QTest::newRow("year XV") << 15 << 1 << 1;
        QTest::newRow("year 1805") << 1805 << 1 << 1;
    }

    void frenchInvalid() {
        QFETCH(int, year);
        QFETCH(int, month);
        QFETCH(int, day);

        QVERIFY(!french().dateFromParts(year, month, day).isValid());
    }

    void frenchMonthsInYear() {
        for (int year = 1; year <= 14; ++year) {
            QCOMPARE(french().monthsInYear(year), 13);
        }
        QCOMPARE(french().monthsInYear(0), 0);
        QCOMPARE(french().monthsInYear(-1), 0);
        QCOMPARE(french().monthsInYear(15), 0);
    }

    void frenchDaysInMonth() {
        for (int year = 1; year <= 14; ++year) {
            for (int month = 1; month <= 12; ++month) {
                QCOMPARE(french().daysInMonth(month, year), 30);
            }
            const bool sextile = year == 3 || year == 7 || year == 11;
            QCOMPARE(french().daysInMonth(13, year), sextile ? 6 : 5);
        }
        QCOMPARE(french().daysInMonth(0, 1), 0);
        QCOMPARE(french().daysInMonth(14, 1), 0);
        QCOMPARE(french().daysInMonth(1, 0), 0);
        QCOMPARE(french().daysInMonth(1, 15), 0);
    }

    void frenchHasFixedNewYear() {
        QVERIFY(french().hasFixedNewYear());
    }

    void frenchMonthName_data() {
        QTest::addColumn<int>("month");
        QTest::addColumn<QString>("expected");

        QTest::newRow("1") << 1 << u"Vendémiaire"_s;
        QTest::newRow("2") << 2 << u"Brumaire"_s;
        QTest::newRow("3") << 3 << u"Frimaire"_s;
        QTest::newRow("4") << 4 << u"Nivôse"_s;
        QTest::newRow("5") << 5 << u"Pluviôse"_s;
        QTest::newRow("6") << 6 << u"Ventôse"_s;
        QTest::newRow("7") << 7 << u"Germinal"_s;
        QTest::newRow("8") << 8 << u"Floréal"_s;
        QTest::newRow("9") << 9 << u"Prairial"_s;
        QTest::newRow("10") << 10 << u"Messidor"_s;
        QTest::newRow("11") << 11 << u"Thermidor"_s;
        QTest::newRow("12") << 12 << u"Fructidor"_s;
    }

    void frenchMonthName() {
        QFETCH(int, month);
        QFETCH(QString, expected);

        // Without a translation, the French name is kept, in every format.
        const QLocale dutch(QLocale::Dutch, QLocale::Belgium);
        QCOMPARE(french().monthName(dutch, month, 13, QLocale::LongFormat), expected);
        QCOMPARE(french().monthName(dutch, month, 13, QLocale::ShortFormat), expected);
        QCOMPARE(french().monthName(QLocale::c(), month, 13, QLocale::NarrowFormat), expected);
    }

    void frenchMonthNameComplementaryDays() {
        QVERIFY(!french().monthName(QLocale::c(), 13, 13, QLocale::LongFormat).isEmpty());
    }

    void frenchMonthNameInvalid() {
        QVERIFY(french().monthName(QLocale::c(), 0, 13, QLocale::LongFormat).isEmpty());
        QVERIFY(french().monthName(QLocale::c(), 14, 13, QLocale::LongFormat).isEmpty());
        QVERIFY(french().monthName(QLocale::c(), -1, 13, QLocale::LongFormat).isEmpty());
    }

    void qtCalendarsToDate() {
        const auto& gregorian = GenealogicalCalendar::get(System::GREGORIAN);
        const auto& julianCalendar = GenealogicalCalendar::get(System::JULIAN);

        QCOMPARE(gregorian.dateFromParts(1850, 3, 12), QDate(1850, 3, 12));
        QCOMPARE(julianCalendar.dateFromParts(1850, 3, 12), QDate(1850, 3, 24));
        QCOMPARE(julianCalendar.dateFromParts(1582, 10, 4), QDate(1582, 10, 14));
        QCOMPARE(gregorian.dateFromParts(1582, 10, 15), QDate(1582, 10, 15));
    }

    void qtCalendarsLeapYears() {
        const auto& gregorian = GenealogicalCalendar::get(System::GREGORIAN);
        const auto& julianCalendar = GenealogicalCalendar::get(System::JULIAN);

        // 1900 is a leap year in the Julian calendar only; 2000 in both.
        QVERIFY(!gregorian.dateFromParts(1900, 2, 29).isValid());
        QVERIFY(julianCalendar.dateFromParts(1900, 2, 29).isValid());
        QCOMPARE(gregorian.daysInMonth(2, 1900), 28);
        QCOMPARE(julianCalendar.daysInMonth(2, 1900), 29);
        QCOMPARE(gregorian.daysInMonth(2, 2000), 29);
        QCOMPARE(julianCalendar.daysInMonth(2, 2000), 29);
        QCOMPARE(gregorian.daysInMonth(2, 1850), 28);
    }

    void qtCalendarsLengths() {
        const auto& gregorian = GenealogicalCalendar::get(System::GREGORIAN);
        const auto& julianCalendar = GenealogicalCalendar::get(System::JULIAN);

        const QList<int> days {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        for (int month = 1; month <= 12; ++month) {
            QCOMPARE(gregorian.daysInMonth(month, 1850), days[month - 1]);
            QCOMPARE(julianCalendar.daysInMonth(month, 1850), days[month - 1]);
        }
        QCOMPARE(gregorian.monthsInYear(1850), 12);
        QCOMPARE(julianCalendar.monthsInYear(1850), 12);
        // There is no year 0.
        QCOMPARE(gregorian.monthsInYear(0), 0);
        QVERIFY(!gregorian.dateFromParts(0, 1, 1).isValid());
        QVERIFY(!gregorian.dateFromParts(1850, 13, 1).isValid());
        QVERIFY(!gregorian.dateFromParts(1850, 4, 31).isValid());
    }

    void qtCalendarsHaveNoFixedNewYear() {
        QVERIFY(!GenealogicalCalendar::get(System::GREGORIAN).hasFixedNewYear());
        QVERIFY(!GenealogicalCalendar::get(System::JULIAN).hasFixedNewYear());
    }

    void qtCalendarsMonthName() {
        const QLocale english(QLocale::English, QLocale::UnitedKingdom);
        const QLocale dutch(QLocale::Dutch, QLocale::Belgium);
        const auto& gregorian = GenealogicalCalendar::get(System::GREGORIAN);
        const auto& julianCalendar = GenealogicalCalendar::get(System::JULIAN);

        QCOMPARE(gregorian.monthName(english, 3, 1850, QLocale::LongFormat), u"March"_s);
        QCOMPARE(gregorian.monthName(english, 3, 1850, QLocale::ShortFormat), u"Mar"_s);
        QCOMPARE(gregorian.monthName(dutch, 3, 1850, QLocale::LongFormat), u"maart"_s);
        QCOMPARE(julianCalendar.monthName(english, 3, 1850, QLocale::LongFormat), u"March"_s);
    }

    void newYear_data() {
        QTest::addColumn<int>("year");
        QTest::addColumn<int>("month");
        QTest::addColumn<int>("day");
        QTest::addColumn<std::optional<NewYear>>("newYear");
        QTest::addColumn<QDate>("expected");

        const std::optional<NewYear> ladyDay = NewYear {.month = 3, .day = 25};
        const std::optional<NewYear> september = NewYear {.month = 9, .day = 1};
        QTest::newRow("no new year") << 1700 << 2 << 10 << std::optional<NewYear>() << julian(1700, 2, 10);
        QTest::newRow("1 January") << 1700 << 2 << 10 << std::optional(NewYear {.month = 1, .day = 1})
                                   << julian(1700, 2, 10);
        QTest::newRow("1 January as written") << 1700 << 1 << 1 << ladyDay << julian(1701, 1, 1);
        QTest::newRow("before new year") << 1700 << 2 << 10 << ladyDay << julian(1701, 2, 10);
        QTest::newRow("day before new year") << 1700 << 3 << 24 << ladyDay << julian(1701, 3, 24);
        QTest::newRow("on new year") << 1700 << 3 << 25 << ladyDay << julian(1700, 3, 25);
        QTest::newRow("after new year") << 1700 << 12 << 31 << ladyDay << julian(1700, 12, 31);
        QTest::newRow("new year in September, before") << 1700 << 8 << 31 << september << julian(1701, 8, 31);
        QTest::newRow("new year in September, on") << 1700 << 9 << 1 << september << julian(1700, 9, 1);
        QTest::newRow("leap day before new year") << 1699 << 2 << 29 << ladyDay << julian(1700, 2, 29);
    }

    void newYear() {
        QFETCH(int, year);
        QFETCH(int, month);
        QFETCH(int, day);
        QFETCH(std::optional<NewYear>, newYear);
        QFETCH(QDate, expected);

        QCOMPARE(GenealogicalCalendar::get(System::JULIAN).dateFromParts(year, month, day, newYear), expected);
    }

    void newYearOnGregorian() {
        const auto& gregorian = GenealogicalCalendar::get(System::GREGORIAN);
        const NewYear ladyDay {.month = 3, .day = 25};
        QCOMPARE(gregorian.dateFromParts(1750, 2, 10, ladyDay), QDate(1751, 2, 10));
        QCOMPARE(gregorian.dateFromParts(1750, 4, 10, ladyDay), QDate(1750, 4, 10));
    }

    void newYearCalendarYear() {
        const NewYear ladyDay {.month = 3, .day = 25};
        QCOMPARE(ladyDay.calendarYear(1700, 1, 1), 1701);
        QCOMPARE(ladyDay.calendarYear(1700, 3, 24), 1701);
        QCOMPARE(ladyDay.calendarYear(1700, 3, 25), 1700);
        QCOMPARE(ladyDay.calendarYear(1700, 12, 31), 1700);

        const NewYear january {.month = 1, .day = 1};
        QCOMPARE(january.calendarYear(1700, 1, 1), 1700);
        QCOMPARE(january.calendarYear(1700, 12, 31), 1700);
    }

    void newYearEquality() {
        QCOMPARE((NewYear {.month = 3, .day = 25}), (NewYear {.month = 3, .day = 25}));
        QVERIFY((NewYear {.month = 3, .day = 25}) != (NewYear {.month = 3, .day = 24}));
    }
};

QTEST_MAIN(GenealogicalCalendarTest)

#include "genealogical_calendar_test.moc"
