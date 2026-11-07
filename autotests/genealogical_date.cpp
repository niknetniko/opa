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
#include <functional>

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

/**
 * The stored format of a date, with something changed in its JSON.
 */
QString changed(const GenealogicalDate& date, const std::function<void(QJsonObject&)>& change) {
    auto object = QJsonDocument::fromJson(date.toDatabaseFormat().toUtf8()).object();
    change(object);
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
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
        const auto withText =
            date(GenealogicalDate::MOMENT, gregorian(1805, 2, 23), gregorian(1805, 2, 23), u"4 ventôse an XIII"_s);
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
        QTest::newRow("between 1850 and March 1852")
            << G::MOMENT << y1850 << std::optional(gregorian(1852, 3)) << std::optional(QDate(1850, 1, 1))
            << std::optional(QDate(1852, 3, 31)) << std::optional(QDate(1850, 1, 1));
        QTest::newRow("between 1850 and March 1850")
            << G::MOMENT << y1850 << std::optional(gregorian(1850, 3)) << std::optional(QDate(1850, 1, 1))
            << std::optional(QDate(1850, 3, 31)) << std::optional(QDate(1850, 1, 1));
        QTest::newRow("from 1850 to 1860")
            << G::RANGE << y1850 << std::optional(gregorian(1860)) << std::optional(QDate(1850, 1, 1))
            << std::optional(QDate(1860, 12, 31)) << std::optional(QDate(1850, 1, 1));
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
        QTest::newRow("1700, new year 25 March")
            << G::MOMENT << oldStyle << oldStyle << std::optional(julian(1700, 3, 25))
            << std::optional(julian(1701, 3, 24)) << std::optional(julian(1700, 3, 25));
        QTest::newRow("before 1700, new year 25 March")
            << G::MOMENT << none << oldStyle << open << std::optional(julian(1701, 3, 24))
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

        QTest::newRow("between 1851 and 1850")
            << G::MOMENT << std::optional(gregorian(1851)) << std::optional(gregorian(1850));
        QTest::newRow("from 1851 to 1850")
            << G::RANGE << std::optional(gregorian(1851)) << std::optional(gregorian(1850));
        QTest::newRow("between March 1850 and February 1850")
            << G::MOMENT << std::optional(gregorian(1850, 3)) << std::optional(gregorian(1850, 2));
        QTest::newRow("between 2 and 1 March 1850")
            << G::MOMENT << std::optional(gregorian(1850, 3, 2)) << std::optional(gregorian(1850, 3, 1));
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
        QVERIFY(
            date(GenealogicalDate::MOMENT, gregorian(1850), gregorian(1860)) !=
            date(GenealogicalDate::RANGE, gregorian(1850), gregorian(1860))
        );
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
        QTest::newRow("range with times")
            << date(G::RANGE, withTime, point(System::GREGORIAN, 1950, 7, 5, DatePoint::EXACT, {}, QTime(12, 0)));
        QTest::newRow("Julian") << single(point(System::JULIAN, 1582, 10, 4));
        QTest::newRow("French Republican") << single(point(System::FRENCH_REPUBLICAN, 13, 6, 4));
        QTest::newRow("French complementary day") << single(point(System::FRENCH_REPUBLICAN, 11, 13, 6));
        QTest::newRow("new year") << single(oldStyle);
        QTest::newRow("about") << single(point(System::GREGORIAN, 1850, {}, {}, DatePoint::ABOUT));
        QTest::newRow("quality per point") << date(
            G::RANGE,
            point(System::GREGORIAN, 1850, {}, {}, DatePoint::CALCULATED),
            point(System::GREGORIAN, 1865, {}, {}, DatePoint::ESTIMATED)
        );
        QTest::newRow("mixed calendars") << date(G::RANGE, point(System::FRENCH_REPUBLICAN, 13), gregorian(1810));
        QTest::newRow("points with text") << date(
            G::MOMENT,
            point(System::FRENCH_REPUBLICAN, 13, 6, 4),
            point(System::FRENCH_REPUBLICAN, 13, 6, 4),
            u"4 ventôse an XIII"_s
        );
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
        const auto stored =
            single(point(System::JULIAN, 1700, 2, 10, DatePoint::ESTIMATED, ladyDay, QTime(9, 5))).toDatabaseFormat();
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

    void databaseFormatHasBounds() {
        const auto range = date(GenealogicalDate::RANGE, gregorian(1850), gregorian(1855));
        const auto object = QJsonDocument::fromJson(range.toDatabaseFormat().toUtf8()).object();

        QCOMPARE(object[u"earliest"_s].toInteger(), QDate(1850, 1, 1).toJulianDay());
        QCOMPARE(object[u"latest"_s].toInteger(), QDate(1855, 12, 31).toJulianDay());

        const auto before = date(GenealogicalDate::RANGE, {}, gregorian(1850));
        const auto beforeObject = QJsonDocument::fromJson(before.toDatabaseFormat().toUtf8()).object();
        QVERIFY(!beforeObject.contains(u"earliest"_s));
        QVERIFY(beforeObject.contains(u"latest"_s));
    }

    void fromDatabaseTrustsStoredBounds() {
        // The bounds are not calculated again, so SQL and C++ always use the same days.
        const auto stored = changed(single(gregorian(1850)), [](QJsonObject& object) {
            object[u"earliest"_s] = QDate(1849, 6, 1).toJulianDay();
        });

        QCOMPARE(GenealogicalDate::fromDatabase(stored).earliest(), std::optional(QDate(1849, 6, 1)));
    }

    void fromDatabaseUnreadable_data() {
        QTest::addColumn<QString>("stored");
        QTest::addColumn<GenealogicalDate>("expected");

        // Valid stored dates with one thing changed. With text, the text is kept; without, nothing is.
        const auto valid = date(GenealogicalDate::MOMENT, gregorian(1850), gregorian(1850), u"Pasen 1850"_s);
        const auto range = date(GenealogicalDate::RANGE, gregorian(1850), gregorian(1855), u"Pasen 1850"_s);
        const auto pasen = date(GenealogicalDate::MOMENT, {}, {}, u"Pasen 1850"_s);
        const auto start = [](const QString& field, const QJsonValue& value) {
            return [field, value](QJsonObject& object) {
                auto point = object[u"start"_s].toObject();
                if (value.isUndefined()) {
                    point.remove(field);
                } else {
                    point[field] = value;
                }
                object[u"start"_s] = point;
            };
        };
        const auto removed = [](const QString& key) { return [key](QJsonObject& object) { object.remove(key); }; };

        QTest::newRow("broken JSON") << u"{"_s << GenealogicalDate();
        QTest::newRow("not an object") << u"[1850]"_s << GenealogicalDate();
        QTest::newRow("missing type") << changed(valid, removed(u"type"_s)) << pasen;
        QTest::newRow("unknown type") << changed(valid, [](QJsonObject& o) { o[u"type"_s] = u"SOMETIMES"_s; }) << pasen;
        QTest::newRow("missing year, with text") << changed(valid, start(u"year"_s, QJsonValue::Undefined)) << pasen;
        QTest::newRow("missing year, without text")
            << changed(single(gregorian(1850)), start(u"year"_s, QJsonValue::Undefined)) << GenealogicalDate();
        QTest::newRow("year as text") << changed(valid, start(u"year"_s, u"1850"_s)) << pasen;
        QTest::newRow("unknown calendar") << changed(valid, start(u"calendar"_s, u"MAYAN"_s)) << pasen;
        QTest::newRow("missing calendar") << changed(valid, start(u"calendar"_s, QJsonValue::Undefined)) << pasen;
        QTest::newRow("unknown quality") << changed(valid, start(u"quality"_s, u"MAYBE"_s)) << pasen;
        QTest::newRow("missing quality") << changed(valid, start(u"quality"_s, QJsonValue::Undefined)) << pasen;
        QTest::newRow("30 February") << changed(valid, [&start](QJsonObject& o) {
            start(u"month"_s, 2)(o);
            start(u"day"_s, 30)(o);
        }) << pasen;
        QTest::newRow("invalid time") << changed(valid, start(u"time"_s, u"25:00"_s)) << pasen;
        QTest::newRow("new year without day")
            << changed(valid, start(u"newYear"_s, QJsonObject {{u"month"_s, 3}})) << pasen;
        QTest::newRow("valid start, invalid end") << changed(valid, [](QJsonObject& o) {
            auto end = o[u"end"_s].toObject();
            end[u"year"_s] = 0;
            o[u"end"_s] = end;
        }) << pasen;
        QTest::newRow("missing earliest") << changed(range, removed(u"earliest"_s)) << pasen;
        QTest::newRow("latest without end") << changed(range, removed(u"end"_s)) << pasen;
        QTest::newRow("earliest as text")
            << changed(range, [](QJsonObject& o) { o[u"earliest"_s] = u"soon"_s; }) << pasen;
        QTest::newRow("ends before it starts")
            << changed(range, [](QJsonObject& o) { o[u"earliest"_s] = o[u"latest"_s].toInteger() + 1; }) << pasen;
    }

    void fromDatabaseUnreadable() {
        QFETCH(QString, stored);
        QFETCH(GenealogicalDate, expected);

        QTest::ignoreMessage(QtCriticalMsg, QRegularExpression(u"^Cannot read stored date"_s));
        QCOMPARE(GenealogicalDate::fromDatabase(stored), expected);
    }
};

QTEST_MAIN(GenealogicalDateTest)

#include "genealogical_date.moc"
