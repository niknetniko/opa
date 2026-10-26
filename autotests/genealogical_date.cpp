/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "dates/genealogical_date.h"

#include <QCalendar>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

using System = GenealogicalCalendar::System;
using NewYear = GenealogicalCalendar::NewYear;

Q_DECLARE_METATYPE(std::optional<DatePoint>)
Q_DECLARE_METATYPE(std::optional<QDate>)
Q_DECLARE_METATYPE(std::optional<qint64>)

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
    DatePoint::Quality quality = DatePoint::EXACT,
    std::optional<NewYear> newYear = {},
    std::optional<QTime> time = {}
) {
    auto result = DatePoint::fromParts(quality, calendar, year, month, day, newYear, time);
    if (!result) {
        qFatal("Invalid point in test data: %s", qPrintable(result.error()));
    }
    return *result;
}

DatePoint gregorian(int year, std::optional<int> month = {}, std::optional<int> day = {}) {
    return point(System::GREGORIAN, year, month, day);
}

GenealogicalDate date(
    GenealogicalDate::DateType type,
    const std::optional<DatePoint>& start,
    const std::optional<DatePoint>& end,
    const QString& text = {}
) {
    auto result = GenealogicalDate::create(type, start, end, text);
    if (!result) {
        qFatal("Invalid date in test data: %s", qPrintable(result.error()));
    }
    return *result;
}

GenealogicalDate single(const DatePoint& point) {
    return date(GenealogicalDate::MOMENT, point, point);
}

const NewYear ladyDay {.month = 3, .day = 25};
}

class GenealogicalDateTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void defaultIsNull() {
        const GenealogicalDate date;
        QVERIFY(date.isNull());
        QCOMPARE(date.type(), GenealogicalDate::MOMENT);
        QCOMPARE(date.start(), std::nullopt);
        QCOMPARE(date.end(), std::nullopt);
        QVERIFY(date.text().isEmpty());
        QCOMPARE(date.earliest(), std::nullopt);
        QCOMPARE(date.latest(), std::nullopt);
        QCOMPARE(date.sortKey(), std::nullopt);
        QCOMPARE(date, GenealogicalDate());
    }

    void createWithoutAnythingIsNull() {
        const auto result = GenealogicalDate::create(GenealogicalDate::MOMENT, {}, {});
        QVERIFY(result.has_value());
        QVERIFY(result->isNull());
        QCOMPARE(*result, GenealogicalDate());
    }

    void createTextOnly() {
        const auto result = GenealogicalDate::create(GenealogicalDate::MOMENT, {}, {}, u"Pasen 1850"_s);
        QVERIFY(result.has_value());
        QVERIFY(!result->isNull());
        QCOMPARE(result->text(), u"Pasen 1850"_s);
        QCOMPARE(result->start(), std::nullopt);
        QCOMPARE(result->end(), std::nullopt);
        QCOMPARE(result->earliest(), std::nullopt);
        QCOMPARE(result->latest(), std::nullopt);
        QCOMPARE(result->sortKey(), std::nullopt);
    }

    void createTextOnlyIgnoresType() {
        const auto result = GenealogicalDate::create(GenealogicalDate::RANGE, {}, {}, u"Pasen 1850"_s);
        QVERIFY(result.has_value());
        QCOMPARE(result->type(), GenealogicalDate::MOMENT);
    }

    void createKeepsTextWithPoints() {
        const auto result = single(gregorian(1805, 2, 23));
        const auto withText = date(GenealogicalDate::MOMENT, gregorian(1805, 2, 23), gregorian(1805, 2, 23),
                                   u"4 ventôse an XIII"_s);
        QCOMPARE(withText.text(), u"4 ventôse an XIII"_s);
        QCOMPARE(withText.earliest(), result.earliest());
        QVERIFY(withText != result);
    }

    void create_data() {
        QTest::addColumn<GenealogicalDate::DateType>("type");
        QTest::addColumn<std::optional<DatePoint>>("start");
        QTest::addColumn<std::optional<DatePoint>>("end");
        QTest::addColumn<std::optional<QDate>>("earliest");
        QTest::addColumn<std::optional<QDate>>("latest");
        QTest::addColumn<std::optional<QDate>>("sortDate");

        using G = GenealogicalDate;
        const std::optional<DatePoint> none;
        const std::optional<QDate> open;
        const auto y1850 = std::optional(gregorian(1850));

        QTest::newRow("1850") << G::MOMENT << y1850 << y1850 << std::optional(QDate(1850, 1, 1))
                              << std::optional(QDate(1850, 12, 31)) << std::optional(QDate(1850, 1, 1));
        QTest::newRow("12 March 1850") << G::MOMENT << std::optional(gregorian(1850, 3, 12))
                                       << std::optional(gregorian(1850, 3, 12)) << std::optional(QDate(1850, 3, 12))
                                       << std::optional(QDate(1850, 3, 12)) << std::optional(QDate(1850, 3, 12));
        QTest::newRow("before 1850") << G::MOMENT << none << y1850 << open << std::optional(QDate(1850, 12, 31))
                                     << std::optional(QDate(1850, 12, 31));
        QTest::newRow("after 1850") << G::MOMENT << y1850 << none << std::optional(QDate(1850, 1, 1)) << open
                                    << std::optional(QDate(1850, 1, 1));
        QTest::newRow("between 1850 and March 1852") << G::MOMENT << y1850 << std::optional(gregorian(1852, 3))
                                                     << std::optional(QDate(1850, 1, 1))
                                                     << std::optional(QDate(1852, 3, 31))
                                                     << std::optional(QDate(1850, 1, 1));
        QTest::newRow("between 1850 and March 1850") << G::MOMENT << y1850 << std::optional(gregorian(1850, 3))
                                                     << std::optional(QDate(1850, 1, 1))
                                                     << std::optional(QDate(1850, 3, 31))
                                                     << std::optional(QDate(1850, 1, 1));
        QTest::newRow("from 1850 to 1860") << G::RANGE << y1850 << std::optional(gregorian(1860))
                                           << std::optional(QDate(1850, 1, 1)) << std::optional(QDate(1860, 12, 31))
                                           << std::optional(QDate(1850, 1, 1));
        QTest::newRow("from 1850") << G::RANGE << y1850 << none << std::optional(QDate(1850, 1, 1)) << open
                                   << std::optional(QDate(1850, 1, 1));
        QTest::newRow("to 1860") << G::RANGE << none << std::optional(gregorian(1860)) << open
                                 << std::optional(QDate(1860, 12, 31)) << std::optional(QDate(1860, 12, 31));
        QTest::newRow("from Ventôse XIII to 1810")
            << G::RANGE << std::optional(point(System::FRENCH_REPUBLICAN, 13, 6)) << std::optional(gregorian(1810))
            << std::optional(QDate(1805, 2, 20)) << std::optional(QDate(1810, 12, 31))
            << std::optional(QDate(1805, 2, 20));
        QTest::newRow("from 1 October 1582 Julian to 20 December 1582")
            << G::RANGE << std::optional(point(System::JULIAN, 1582, 10, 1)) << std::optional(gregorian(1582, 12, 20))
            << std::optional(julian(1582, 10, 1)) << std::optional(QDate(1582, 12, 20))
            << std::optional(julian(1582, 10, 1));
        const auto oldStyle = std::optional(point(System::JULIAN, 1700, {}, {}, DatePoint::EXACT, ladyDay));
        QTest::newRow("1700, new year 25 March") << G::MOMENT << oldStyle << oldStyle
                                                 << std::optional(julian(1700, 3, 25))
                                                 << std::optional(julian(1701, 3, 24))
                                                 << std::optional(julian(1700, 3, 25));
        QTest::newRow("before 1700, new year 25 March") << G::MOMENT << none << oldStyle << open
                                                        << std::optional(julian(1701, 3, 24))
                                                        << std::optional(julian(1701, 3, 24));
        const auto about = std::optional(point(System::GREGORIAN, 1850, {}, {}, DatePoint::ABOUT));
        QTest::newRow("about 1850") << G::MOMENT << about << about << std::optional(QDate(1850, 1, 1))
                                    << std::optional(QDate(1850, 12, 31)) << std::optional(QDate(1850, 1, 1));
        QTest::newRow("from 1850 to estimated 1865")
            << G::RANGE << y1850 << std::optional(point(System::GREGORIAN, 1865, {}, {}, DatePoint::ESTIMATED))
            << std::optional(QDate(1850, 1, 1)) << std::optional(QDate(1865, 12, 31))
            << std::optional(QDate(1850, 1, 1));
        QTest::newRow("calculated between 1849 and 1850")
            << G::MOMENT << std::optional(point(System::GREGORIAN, 1849, {}, {}, DatePoint::CALCULATED))
            << std::optional(point(System::GREGORIAN, 1850, {}, {}, DatePoint::CALCULATED))
            << std::optional(QDate(1849, 1, 1)) << std::optional(QDate(1850, 12, 31))
            << std::optional(QDate(1849, 1, 1));
    }

    void create() {
        QFETCH(GenealogicalDate::DateType, type);
        QFETCH(std::optional<DatePoint>, start);
        QFETCH(std::optional<DatePoint>, end);
        QFETCH(std::optional<QDate>, earliest);
        QFETCH(std::optional<QDate>, latest);
        QFETCH(std::optional<QDate>, sortDate);

        const auto result = GenealogicalDate::create(type, start, end);
        QVERIFY2(result.has_value(), qPrintable(errorOf(result)));
        QVERIFY(!result->isNull());
        QCOMPARE(result->type(), type);
        QCOMPARE(result->start(), start);
        QCOMPARE(result->end(), end);
        QCOMPARE(result->earliest(), earliest);
        QCOMPARE(result->latest(), latest);
        QCOMPARE(result->sortKey(), std::optional(sortDate->toJulianDay()));
        QVERIFY(result->text().isEmpty());
    }

    void createInvalid_data() {
        QTest::addColumn<GenealogicalDate::DateType>("type");
        QTest::addColumn<std::optional<DatePoint>>("start");
        QTest::addColumn<std::optional<DatePoint>>("end");

        using G = GenealogicalDate;
        const std::optional<DatePoint> none;
        const auto about = std::optional(point(System::GREGORIAN, 1850, {}, {}, DatePoint::ABOUT));

        QTest::newRow("between 1851 and 1850") << G::MOMENT << std::optional(gregorian(1851))
                                               << std::optional(gregorian(1850));
        QTest::newRow("from 1851 to 1850") << G::RANGE << std::optional(gregorian(1851))
                                           << std::optional(gregorian(1850));
        QTest::newRow("between March 1850 and February 1850") << G::MOMENT << std::optional(gregorian(1850, 3))
                                                              << std::optional(gregorian(1850, 2));
        QTest::newRow("between 2 and 1 March 1850") << G::MOMENT << std::optional(gregorian(1850, 3, 2))
                                                    << std::optional(gregorian(1850, 3, 1));
        QTest::newRow("Gregorian end before Julian start")
            << G::MOMENT << std::optional(point(System::JULIAN, 1850, 3, 12)) << std::optional(gregorian(1850, 3, 20));
        QTest::newRow("about on a between") << G::MOMENT << about << std::optional(gregorian(1860));
        QTest::newRow("about on a before") << G::MOMENT << none << about;
        QTest::newRow("about on an after") << G::MOMENT << about << none;
        QTest::newRow("about on a range") << G::RANGE << std::optional(gregorian(1840)) << about;
    }

    void createInvalid() {
        QFETCH(GenealogicalDate::DateType, type);
        QFETCH(std::optional<DatePoint>, start);
        QFETCH(std::optional<DatePoint>, end);

        const auto result = GenealogicalDate::create(type, start, end);
        QVERIFY(!result.has_value());
        QVERIFY(!result.error().isEmpty());
    }

    void sortKeyIgnoresTime() {
        const auto morning = point(System::GREGORIAN, 1950, 7, 4, DatePoint::EXACT, {}, QTime(3, 47));
        const auto evening = point(System::GREGORIAN, 1950, 7, 4, DatePoint::EXACT, {}, QTime(22, 15));
        QCOMPARE(single(morning).sortKey(), single(evening).sortKey());
        QCOMPARE(single(morning).sortKey(), single(gregorian(1950, 7, 4)).sortKey());
        QVERIFY(single(morning) != single(evening));
    }

    void sortKeyOrder() {
        // Before 1850 sorts at the end of 1850, after 1850 at the start.
        const auto before = date(GenealogicalDate::MOMENT, {}, gregorian(1850));
        const auto after = date(GenealogicalDate::MOMENT, gregorian(1850), {});
        QVERIFY(*after.sortKey() < *single(gregorian(1850, 6)).sortKey());
        QVERIFY(*single(gregorian(1850, 6)).sortKey() < *before.sortKey());
    }

    void equality() {
        QCOMPARE(single(gregorian(1850)), single(gregorian(1850)));
        QVERIFY(single(gregorian(1850)) != single(gregorian(1851)));
        QVERIFY(single(gregorian(1850)) != date(GenealogicalDate::MOMENT, gregorian(1850), {}));
        QVERIFY(date(GenealogicalDate::MOMENT, gregorian(1850), gregorian(1860))
                != date(GenealogicalDate::RANGE, gregorian(1850), gregorian(1860)));
        QVERIFY(single(gregorian(1850)) != date(GenealogicalDate::MOMENT, gregorian(1850), gregorian(1850), u"1850"_s));
        QVERIFY(single(gregorian(1850)) != GenealogicalDate());
    }

    void databaseRoundTrip_data() {
        QTest::addColumn<GenealogicalDate>("date");

        using G = GenealogicalDate;
        const auto withTime = point(System::GREGORIAN, 1950, 7, 4, DatePoint::EXACT, {}, QTime(3, 47));
        const auto oldStyle = point(System::JULIAN, 1700, 2, 10, DatePoint::EXACT, ladyDay);

        QTest::newRow("null") << GenealogicalDate();
        QTest::newRow("text only") << date(G::MOMENT, {}, {}, u"Pasen 1850"_s);
        QTest::newRow("text only with quotes") << date(G::MOMENT, {}, {}, u"\"ca.\" 1850 {}"_s);
        QTest::newRow("year") << single(gregorian(1850));
        QTest::newRow("month") << single(gregorian(1850, 3));
        QTest::newRow("day") << single(gregorian(1850, 3, 12));
        QTest::newRow("time") << single(withTime);
        QTest::newRow("before") << date(G::MOMENT, {}, gregorian(1850));
        QTest::newRow("after") << date(G::MOMENT, gregorian(1850), {});
        QTest::newRow("between") << date(G::MOMENT, gregorian(1850, 2), gregorian(1855, 9, 30));
        QTest::newRow("range") << date(G::RANGE, gregorian(1850), gregorian(1860));
        QTest::newRow("open range") << date(G::RANGE, gregorian(1850), {});
        QTest::newRow("range with times") << date(G::RANGE, withTime,
                                                  point(System::GREGORIAN, 1950, 7, 5, DatePoint::EXACT, {},
                                                        QTime(12, 0)));
        QTest::newRow("Julian") << single(point(System::JULIAN, 1582, 10, 4));
        QTest::newRow("French Republican") << single(point(System::FRENCH_REPUBLICAN, 13, 6, 4));
        QTest::newRow("French complementary day") << single(point(System::FRENCH_REPUBLICAN, 11, 13, 6));
        QTest::newRow("new year") << single(oldStyle);
        QTest::newRow("about") << single(point(System::GREGORIAN, 1850, {}, {}, DatePoint::ABOUT));
        QTest::newRow("quality per point")
            << date(G::RANGE, point(System::GREGORIAN, 1850, {}, {}, DatePoint::CALCULATED),
                    point(System::GREGORIAN, 1865, {}, {}, DatePoint::ESTIMATED));
        QTest::newRow("mixed calendars") << date(G::RANGE, point(System::FRENCH_REPUBLICAN, 13), gregorian(1810));
        QTest::newRow("points with text") << date(G::MOMENT, point(System::FRENCH_REPUBLICAN, 13, 6, 4),
                                                  point(System::FRENCH_REPUBLICAN, 13, 6, 4),
                                                  u"4 ventôse an XIII"_s);
    }

    void databaseRoundTrip() {
        QFETCH(GenealogicalDate, date);

        const auto stored = date.toDatabaseFormat();
        QCOMPARE(GenealogicalDate::fromDatabase(stored), date);
    }

    void databaseFormatOfNullIsEmpty() {
        QVERIFY(GenealogicalDate().toDatabaseFormat().isEmpty());
        QVERIFY(GenealogicalDate::fromDatabase({}).isNull());
    }

    void databaseFormatLeavesOutEmptyFields() {
        const auto stored = date(GenealogicalDate::MOMENT, {}, gregorian(1850, 2)).toDatabaseFormat();
        const auto object = QJsonDocument::fromJson(stored.toUtf8()).object();

        QCOMPARE(object[u"type"_s].toString(), u"MOMENT"_s);
        QVERIFY(!object.contains(u"text"_s));
        QVERIFY(!object.contains(u"start"_s));

        const auto end = object[u"end"_s].toObject();
        QCOMPARE(end[u"calendar"_s].toString(), u"GREGORIAN"_s);
        QCOMPARE(end[u"year"_s].toInt(), 1850);
        QCOMPARE(end[u"month"_s].toInt(), 2);
        QVERIFY(!end.contains(u"day"_s));
        QVERIFY(!end.contains(u"time"_s));
        QVERIFY(!end.contains(u"newYear"_s));
    }

    void databaseFormatOfFullPoint() {
        const auto stored = single(point(System::JULIAN, 1700, 2, 10, DatePoint::ESTIMATED, ladyDay, QTime(9, 5)))
                                .toDatabaseFormat();
        const auto start = QJsonDocument::fromJson(stored.toUtf8()).object()[u"start"_s].toObject();

        QCOMPARE(start[u"calendar"_s].toString(), u"JULIAN"_s);
        QCOMPARE(start[u"year"_s].toInt(), 1700);
        QCOMPARE(start[u"month"_s].toInt(), 2);
        QCOMPARE(start[u"day"_s].toInt(), 10);
        QCOMPARE(start[u"quality"_s].toString(), u"ESTIMATED"_s);
        QCOMPARE(start[u"time"_s].toString(), u"09:05"_s);
        QCOMPARE(start[u"newYear"_s].toObject()[u"month"_s].toInt(), 3);
        QCOMPARE(start[u"newYear"_s].toObject()[u"day"_s].toInt(), 25);
    }

    void databaseFormatOfTextOnly() {
        const auto stored = date(GenealogicalDate::MOMENT, {}, {}, u"Pasen 1850"_s).toDatabaseFormat();
        const auto object = QJsonDocument::fromJson(stored.toUtf8()).object();

        QCOMPARE(object[u"text"_s].toString(), u"Pasen 1850"_s);
        QVERIFY(!object.contains(u"start"_s));
        QVERIFY(!object.contains(u"end"_s));
    }

    void fromDatabaseDefaults() {
        // A missing type is a moment, a missing quality is exact.
        const auto read = GenealogicalDate::fromDatabase(
            uR"({"start": {"calendar": "GREGORIAN", "year": 1850}, "end": {"calendar": "GREGORIAN", "year": 1850}})"_s
        );
        QCOMPARE(read, single(gregorian(1850)));

        const auto unknown = GenealogicalDate::fromDatabase(
            uR"({"type": "SOMETIMES", "start": {"calendar": "GREGORIAN", "year": 1850, "quality": "MAYBE"}})"_s
        );
        QCOMPARE(unknown, date(GenealogicalDate::MOMENT, gregorian(1850), {}));
    }

    void fromDatabaseUnreadable_data() {
        QTest::addColumn<QString>("stored");
        QTest::addColumn<GenealogicalDate>("expected");
        QTest::addColumn<bool>("warns");

        const auto pasen = date(GenealogicalDate::MOMENT, {}, {}, u"Pasen 1850"_s);

        QTest::newRow("broken JSON") << u"{"_s << GenealogicalDate() << false;
        QTest::newRow("not an object") << u"[1850]"_s << GenealogicalDate() << false;
        QTest::newRow("missing year, with text")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "GREGORIAN"}})"_s << pasen << true;
        QTest::newRow("missing year, without text") << uR"({"start": {"calendar": "GREGORIAN"}})"_s
                                                    << GenealogicalDate() << true;
        QTest::newRow("year as text") << uR"({"start": {"calendar": "GREGORIAN", "year": "1850"}})"_s
                                      << GenealogicalDate() << true;
        QTest::newRow("unknown calendar")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "MAYAN", "year": 1850}})"_s << pasen << true;
        QTest::newRow("missing calendar") << uR"({"text": "Pasen 1850", "start": {"year": 1850}})"_s << pasen << true;
        QTest::newRow("30 February")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "GREGORIAN", "year": 1850, "month": 2, "day": 30}})"_s
            << pasen << true;
        QTest::newRow("invalid time")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "GREGORIAN", "year": 1850, "month": 2, "day": 3, "time": "25:00"}})"_s
            << pasen << true;
        QTest::newRow("new year without day")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "JULIAN", "year": 1700, "newYear": {"month": 3}}})"_s
            << pasen << true;
        QTest::newRow("ends before it starts")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "GREGORIAN", "year": 1851}, "end": {"calendar": "GREGORIAN", "year": 1850}})"_s
            << pasen << true;
        QTest::newRow("valid start, invalid end")
            << uR"({"text": "Pasen 1850", "start": {"calendar": "GREGORIAN", "year": 1850}, "end": {"calendar": "GREGORIAN", "year": 0}})"_s
            << pasen << true;
    }

    void fromDatabaseUnreadable() {
        QFETCH(QString, stored);
        QFETCH(GenealogicalDate, expected);
        QFETCH(bool, warns);

        if (warns) {
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"^Cannot read stored date"_s));
        }
        QCOMPARE(GenealogicalDate::fromDatabase(stored), expected);
    }
};

QTEST_MAIN(GenealogicalDateTest)

#include "genealogical_date.moc"
