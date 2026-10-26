/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "dates/date_point.h"

#include <QCalendar>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

using System = GenealogicalCalendar::System;
using NewYear = GenealogicalCalendar::NewYear;

Q_DECLARE_METATYPE(std::optional<int>)
Q_DECLARE_METATYPE(std::optional<NewYear>)
Q_DECLARE_METATYPE(std::optional<QTime>)
Q_DECLARE_METATYPE(std::optional<DatePoint>)

namespace {
// The error of a result, or nothing when it has a value; QVERIFY2 evaluates its message even when it passes.
template<typename T>
QString errorOf(const std::expected<T, QString>& result) {
    return result ? QString() : result.error();
}

QDate julian(int year, int month, int day) {
    return {year, month, day, QCalendar(QCalendar::System::Julian)};
}

DatePoint point(
    System calendar,
    int year,
    std::optional<int> month = {},
    std::optional<int> day = {},
    std::optional<NewYear> newYear = {},
    DatePoint::Quality quality = DatePoint::EXACT,
    std::optional<QTime> time = {}
) {
    auto result = DatePoint::fromParts(quality, calendar, year, month, day, newYear, time);
    if (!result) {
        qFatal("Invalid point in test data: %s", qPrintable(result.error()));
    }
    return *result;
}

const NewYear ladyDay {.month = 3, .day = 25};
}

class DatePointTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void fromPartsKeepsParts() {
        const auto result = DatePoint::fromParts(
            DatePoint::ESTIMATED, System::JULIAN, 1700, 2, 10, ladyDay, QTime(14, 30)
        );
        QVERIFY2(result.has_value(), qPrintable(errorOf(result)));
        QCOMPARE(result->quality(), DatePoint::ESTIMATED);
        QCOMPARE(result->calendar(), System::JULIAN);
        QCOMPARE(result->year(), 1700);
        QCOMPARE(result->month(), std::optional(2));
        QCOMPARE(result->day(), std::optional(10));
        QCOMPARE(result->newYear(), std::optional(ladyDay));
        QCOMPARE(result->time(), std::optional(QTime(14, 30)));
    }

    void fromPartsYearOnly() {
        const auto result = DatePoint::fromParts(DatePoint::EXACT, System::GREGORIAN, 1850, {}, {}, {}, {});
        QVERIFY2(result.has_value(), qPrintable(errorOf(result)));
        QCOMPARE(result->year(), 1850);
        QCOMPARE(result->month(), std::nullopt);
        QCOMPARE(result->day(), std::nullopt);
        QCOMPARE(result->newYear(), std::nullopt);
        QCOMPARE(result->time(), std::nullopt);
    }

    void fromPartsValid_data() {
        QTest::addColumn<System>("calendar");
        QTest::addColumn<int>("year");
        QTest::addColumn<std::optional<int>>("month");
        QTest::addColumn<std::optional<int>>("day");
        QTest::addColumn<std::optional<NewYear>>("newYear");
        QTest::addColumn<std::optional<QTime>>("time");

        const std::optional<int> none;
        const std::optional<NewYear> noNewYear;
        const std::optional<QTime> noTime;
        QTest::newRow("year") << System::GREGORIAN << 1850 << none << none << noNewYear << noTime;
        QTest::newRow("month") << System::GREGORIAN << 1850 << std::optional(3) << none << noNewYear << noTime;
        QTest::newRow("day") << System::GREGORIAN << 1850 << std::optional(3) << std::optional(12) << noNewYear
                             << noTime;
        QTest::newRow("time") << System::GREGORIAN << 1850 << std::optional(3) << std::optional(12) << noNewYear
                              << std::optional(QTime(0, 0));
        QTest::newRow("last day of month") << System::GREGORIAN << 1850 << std::optional(4) << std::optional(30)
                                           << noNewYear << noTime;
        QTest::newRow("Gregorian leap day") << System::GREGORIAN << 2000 << std::optional(2) << std::optional(29)
                                            << noNewYear << noTime;
        QTest::newRow("Julian leap day in 1900") << System::JULIAN << 1900 << std::optional(2) << std::optional(29)
                                                 << noNewYear << noTime;
        QTest::newRow("French sextile day") << System::FRENCH_REPUBLICAN << 11 << std::optional(13)
                                            << std::optional(6) << noNewYear << noTime;
        QTest::newRow("French first year") << System::FRENCH_REPUBLICAN << 1 << none << none << noNewYear << noTime;
        QTest::newRow("French last year") << System::FRENCH_REPUBLICAN << 14 << none << none << noNewYear << noTime;
        QTest::newRow("new year, year only") << System::JULIAN << 1700 << none << none << std::optional(ladyDay)
                                             << noTime;
        QTest::newRow("new year on Gregorian") << System::GREGORIAN << 1750 << std::optional(2) << std::optional(10)
                                               << std::optional(ladyDay) << noTime;
        QTest::newRow("new year on 1 January") << System::JULIAN << 1700 << none << none
                                               << std::optional(NewYear {.month = 1, .day = 1}) << noTime;
    }

    void fromPartsValid() {
        QFETCH(System, calendar);
        QFETCH(int, year);
        QFETCH(std::optional<int>, month);
        QFETCH(std::optional<int>, day);
        QFETCH(std::optional<NewYear>, newYear);
        QFETCH(std::optional<QTime>, time);

        const auto result = DatePoint::fromParts(DatePoint::EXACT, calendar, year, month, day, newYear, time);
        QVERIFY2(result.has_value(), qPrintable(errorOf(result)));
    }

    void fromPartsInvalid_data() {
        QTest::addColumn<System>("calendar");
        QTest::addColumn<int>("year");
        QTest::addColumn<std::optional<int>>("month");
        QTest::addColumn<std::optional<int>>("day");
        QTest::addColumn<std::optional<NewYear>>("newYear");
        QTest::addColumn<std::optional<QTime>>("time");

        const std::optional<int> none;
        const std::optional<NewYear> noNewYear;
        const std::optional<QTime> noTime;
        const std::optional<QTime> time = QTime(14, 30);
        QTest::newRow("day without month") << System::GREGORIAN << 1850 << none << std::optional(12) << noNewYear
                                           << noTime;
        QTest::newRow("time without day") << System::GREGORIAN << 1850 << std::optional(3) << none << noNewYear
                                          << time;
        QTest::newRow("time with year only") << System::GREGORIAN << 1850 << none << none << noNewYear << time;
        QTest::newRow("Gregorian year 0") << System::GREGORIAN << 0 << none << none << noNewYear << noTime;
        QTest::newRow("French year 0") << System::FRENCH_REPUBLICAN << 0 << none << none << noNewYear << noTime;
        QTest::newRow("French year XV") << System::FRENCH_REPUBLICAN << 15 << none << none << noNewYear << noTime;
        QTest::newRow("French year 1805") << System::FRENCH_REPUBLICAN << 1805 << none << none << noNewYear
                                          << noTime;
        QTest::newRow("month 0") << System::GREGORIAN << 1850 << std::optional(0) << none << noNewYear << noTime;
        QTest::newRow("negative month") << System::GREGORIAN << 1850 << std::optional(-1) << none << noNewYear
                                        << noTime;
        QTest::newRow("Gregorian month 13") << System::GREGORIAN << 1850 << std::optional(13) << none << noNewYear
                                            << noTime;
        QTest::newRow("French month 14") << System::FRENCH_REPUBLICAN << 13 << std::optional(14) << none
                                         << noNewYear << noTime;
        QTest::newRow("day 0") << System::GREGORIAN << 1850 << std::optional(3) << std::optional(0) << noNewYear
                               << noTime;
        QTest::newRow("day 32") << System::GREGORIAN << 1850 << std::optional(3) << std::optional(32) << noNewYear
                                << noTime;
        QTest::newRow("31 April") << System::GREGORIAN << 1850 << std::optional(4) << std::optional(31) << noNewYear
                                  << noTime;
        QTest::newRow("30 February") << System::GREGORIAN << 1850 << std::optional(2) << std::optional(30)
                                     << noNewYear << noTime;
        QTest::newRow("Gregorian 29 February 1900") << System::GREGORIAN << 1900 << std::optional(2)
                                                    << std::optional(29) << noNewYear << noTime;
        QTest::newRow("French 31st day") << System::FRENCH_REPUBLICAN << 13 << std::optional(6) << std::optional(31)
                                         << noNewYear << noTime;
        QTest::newRow("French 6th complementary day in year X") << System::FRENCH_REPUBLICAN << 10
                                                                << std::optional(13) << std::optional(6)
                                                                << noNewYear << noTime;
        QTest::newRow("new year on French calendar") << System::FRENCH_REPUBLICAN << 13 << none << none
                                                     << std::optional(ladyDay) << noTime;
        QTest::newRow("new year month 0") << System::JULIAN << 1700 << none << none
                                          << std::optional(NewYear {.month = 0, .day = 1}) << noTime;
        QTest::newRow("new year month 13") << System::JULIAN << 1700 << none << none
                                           << std::optional(NewYear {.month = 13, .day = 1}) << noTime;
        QTest::newRow("new year day 0") << System::JULIAN << 1700 << none << none
                                        << std::optional(NewYear {.month = 3, .day = 0}) << noTime;
        QTest::newRow("new year on 30 February") << System::JULIAN << 1700 << none << none
                                                 << std::optional(NewYear {.month = 2, .day = 30}) << noTime;
    }

    void fromPartsInvalid() {
        QFETCH(System, calendar);
        QFETCH(int, year);
        QFETCH(std::optional<int>, month);
        QFETCH(std::optional<int>, day);
        QFETCH(std::optional<NewYear>, newYear);
        QFETCH(std::optional<QTime>, time);

        const auto result = DatePoint::fromParts(DatePoint::EXACT, calendar, year, month, day, newYear, time);
        QVERIFY(!result.has_value());
        QVERIFY(!result.error().isEmpty());
    }

    void bounds_data() {
        QTest::addColumn<std::optional<DatePoint>>("point");
        QTest::addColumn<QDate>("earliest");
        QTest::addColumn<QDate>("latest");

        const auto G = System::GREGORIAN;
        const auto J = System::JULIAN;
        const auto F = System::FRENCH_REPUBLICAN;
        const std::optional<NewYear> march {NewYear {.month = 3, .day = 1}};
        const std::optional<NewYear> january {NewYear {.month = 1, .day = 1}};

        QTest::newRow("Gregorian day") << std::optional(point(G, 1850, 3, 12)) << QDate(1850, 3, 12)
                                       << QDate(1850, 3, 12);
        QTest::newRow("Gregorian day with time") << std::optional(point(G, 1850, 3, 12, {}, DatePoint::EXACT,
                                                                        QTime(23, 59)))
                                                 << QDate(1850, 3, 12) << QDate(1850, 3, 12);
        QTest::newRow("Gregorian month") << std::optional(point(G, 1850, 2)) << QDate(1850, 2, 1)
                                         << QDate(1850, 2, 28);
        QTest::newRow("Gregorian leap month") << std::optional(point(G, 2000, 2)) << QDate(2000, 2, 1)
                                              << QDate(2000, 2, 29);
        QTest::newRow("Gregorian year") << std::optional(point(G, 1850)) << QDate(1850, 1, 1) << QDate(1850, 12, 31);
        QTest::newRow("Julian day") << std::optional(point(J, 1850, 3, 12)) << julian(1850, 3, 12)
                                    << julian(1850, 3, 12);
        QTest::newRow("Julian leap month 1900") << std::optional(point(J, 1900, 2)) << julian(1900, 2, 1)
                                                << julian(1900, 2, 29);
        QTest::newRow("Julian year") << std::optional(point(J, 1700)) << julian(1700, 1, 1) << julian(1700, 12, 31);
        QTest::newRow("French day") << std::optional(point(F, 13, 6, 4)) << QDate(1805, 2, 23) << QDate(1805, 2, 23);
        QTest::newRow("French month") << std::optional(point(F, 13, 6)) << QDate(1805, 2, 20) << QDate(1805, 3, 21);
        QTest::newRow("French complementary days, sextile") << std::optional(point(F, 11, 13)) << QDate(1803, 9, 18)
                                                            << QDate(1803, 9, 23);
        QTest::newRow("French year") << std::optional(point(F, 13)) << QDate(1804, 9, 23) << QDate(1805, 9, 22);
        QTest::newRow("French sextile year") << std::optional(point(F, 11)) << QDate(1802, 9, 23)
                                             << QDate(1803, 9, 23);

        QTest::newRow("new year 25 March, year") << std::optional(point(J, 1700, {}, {}, ladyDay))
                                                 << julian(1700, 3, 25) << julian(1701, 3, 24);
        QTest::newRow("new year 25 March, year before leap day") << std::optional(point(J, 1699, {}, {}, ladyDay))
                                                                 << julian(1699, 3, 25) << julian(1700, 3, 24);
        QTest::newRow("new year 25 March, March") << std::optional(point(J, 1700, 3, {}, ladyDay))
                                                  << julian(1700, 3, 25) << julian(1701, 3, 24);
        QTest::newRow("new year 25 March, January") << std::optional(point(J, 1700, 1, {}, ladyDay))
                                                    << julian(1701, 1, 1) << julian(1701, 1, 31);
        QTest::newRow("new year 25 March, February") << std::optional(point(J, 1700, 2, {}, ladyDay))
                                                     << julian(1701, 2, 1) << julian(1701, 2, 28);
        QTest::newRow("new year 25 March, April") << std::optional(point(J, 1700, 4, {}, ladyDay))
                                                  << julian(1700, 4, 1) << julian(1700, 4, 30);
        QTest::newRow("new year 25 March, December") << std::optional(point(J, 1700, 12, {}, ladyDay))
                                                     << julian(1700, 12, 1) << julian(1700, 12, 31);
        QTest::newRow("new year 25 March, day before") << std::optional(point(J, 1700, 2, 10, ladyDay))
                                                       << julian(1701, 2, 10) << julian(1701, 2, 10);
        QTest::newRow("new year 25 March, 24 March") << std::optional(point(J, 1700, 3, 24, ladyDay))
                                                     << julian(1701, 3, 24) << julian(1701, 3, 24);
        QTest::newRow("new year 25 March, 25 March") << std::optional(point(J, 1700, 3, 25, ladyDay))
                                                     << julian(1700, 3, 25) << julian(1700, 3, 25);
        QTest::newRow("new year 25 March, Gregorian year") << std::optional(point(G, 1750, {}, {}, ladyDay))
                                                           << QDate(1750, 3, 25) << QDate(1751, 3, 24);
        QTest::newRow("new year 1 March, year") << std::optional(point(J, 1700, {}, {}, march)) << julian(1700, 3, 1)
                                                << julian(1701, 2, 28);
        QTest::newRow("new year 1 March, March") << std::optional(point(J, 1700, 3, {}, march))
                                                 << julian(1700, 3, 1) << julian(1700, 3, 31);
        QTest::newRow("new year 1 March, February") << std::optional(point(J, 1700, 2, {}, march))
                                                    << julian(1701, 2, 1) << julian(1701, 2, 28);
        QTest::newRow("new year 1 January, year") << std::optional(point(J, 1700, {}, {}, january))
                                                  << julian(1700, 1, 1) << julian(1700, 12, 31);
    }

    void bounds() {
        QFETCH(std::optional<DatePoint>, point);
        QFETCH(QDate, earliest);
        QFETCH(QDate, latest);

        QCOMPARE(point->earliestDate(), earliest);
        QCOMPARE(point->latestDate(), latest);
    }

    void quality() {
        const auto about = point(System::GREGORIAN, 1850, {}, {}, {}, DatePoint::ABOUT);
        QCOMPARE(about.quality(), DatePoint::ABOUT);
        // Quality does not change the bounds.
        QCOMPARE(about.earliestDate(), QDate(1850, 1, 1));
        QCOMPARE(about.latestDate(), QDate(1850, 12, 31));
    }

    void equality() {
        QCOMPARE(point(System::GREGORIAN, 1850, 3), point(System::GREGORIAN, 1850, 3));
        QVERIFY(point(System::GREGORIAN, 1850, 3) != point(System::GREGORIAN, 1850, 4));
        QVERIFY(point(System::GREGORIAN, 1850, 3) != point(System::GREGORIAN, 1850, 3, 1));
        QVERIFY(point(System::GREGORIAN, 1850, 3) != point(System::JULIAN, 1850, 3));
        QVERIFY(point(System::JULIAN, 1700) != point(System::JULIAN, 1700, {}, {}, ladyDay));
        QVERIFY(point(System::GREGORIAN, 1850) != point(System::GREGORIAN, 1850, {}, {}, {}, DatePoint::ABOUT));
        QVERIFY(point(System::GREGORIAN, 1850, 3, 12)
                != point(System::GREGORIAN, 1850, 3, 12, {}, DatePoint::EXACT, QTime(10, 0)));
    }
};

QTEST_MAIN(DatePointTest)

#include "date_point_test.moc"
