/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "dates/date_fields.h"

#include "dates/date_formatter.h"
#include "dates/date_parser.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;

using System = GenealogicalCalendar::System;
using Kind = DateFields::Kind;

Q_DECLARE_METATYPE(DateFields)

namespace {
DatePoint point(
    int year,
    std::optional<int> month = {},
    std::optional<int> day = {},
    DatePoint::Quality quality = DatePoint::EXACT,
    System calendar = System::GREGORIAN,
    std::optional<QTime> time = {},
    std::optional<GenealogicalCalendar::NewYear> newYear = {}
) {
    auto result = DatePoint::fromParts(quality, calendar, year, month, day, newYear, time);
    if (!result) {
        qFatal("Invalid point in test data: %s", qPrintable(result.error()));
    }
    return *result;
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

GenealogicalDate single(const DatePoint& value) {
    return date(GenealogicalDate::MOMENT, value, value);
}

DateFields::Point fieldsPoint(int day, int month, int year, System calendar = System::GREGORIAN) {
    return {.day = day, .month = month, .year = year, .calendar = calendar};
}

DateFields fields(Kind kind, const DateFields::Point& start, const DateFields::Point& end = {}) {
    return {.kind = kind, .start = start, .end = end};
}

const GenealogicalCalendar::NewYear ladyDay {.month = 3, .day = 25};

// A point in a year that starts on 25 March.
DatePoint
oldStyle(int year, std::optional<int> month = {}, std::optional<int> day = {}, System calendar = System::JULIAN) {
    return point(year, month, day, DatePoint::EXACT, calendar, {}, ladyDay);
}

// The dates the formatter writes and the parser must read back.
void addDates() {
    QTest::addColumn<GenealogicalDate>("date");

    using G = GenealogicalDate;
    QTest::newRow("year") << single(point(1850));
    QTest::newRow("month") << single(point(1850, 3));
    QTest::newRow("day") << single(point(1850, 3, 12));
    QTest::newRow("time") << single(point(1950, 7, 4, DatePoint::EXACT, System::GREGORIAN, QTime(3, 47)));
    QTest::newRow("about") << single(point(1850, {}, {}, DatePoint::ABOUT));
    QTest::newRow("estimated") << single(point(1850, 3, {}, DatePoint::ESTIMATED));
    QTest::newRow("calculated") << single(point(1850, {}, {}, DatePoint::CALCULATED));
    QTest::newRow("before") << date(G::MOMENT, {}, point(1850));
    QTest::newRow("after") << date(G::MOMENT, point(1850, 3), {});
    QTest::newRow("between") << date(G::MOMENT, point(1850), point(1855, 9, 30));
    QTest::newRow("from to") << date(G::RANGE, point(1850), point(1860));
    QTest::newRow("from") << date(G::RANGE, point(1850), {});
    QTest::newRow("to") << date(G::RANGE, {}, point(1860));
    QTest::newRow(
        "quality per point"
    ) << date(G::RANGE, point(1850, {}, {}, DatePoint::CALCULATED), point(1865, {}, {}, DatePoint::ESTIMATED));
    QTest::newRow("Julian") << single(point(1700, 3, 12, DatePoint::EXACT, System::JULIAN));
    QTest::newRow("Julian year") << single(point(1700, {}, {}, DatePoint::EXACT, System::JULIAN));
    QTest::newRow("French day") << single(point(13, 6, 4, DatePoint::EXACT, System::FRENCH_REPUBLICAN));
    QTest::newRow("French month") << single(point(13, 6, {}, DatePoint::EXACT, System::FRENCH_REPUBLICAN));
    QTest::newRow("French year") << single(point(13, {}, {}, DatePoint::EXACT, System::FRENCH_REPUBLICAN));
    QTest::newRow("French complementary day") << single(point(11, 13, 6, DatePoint::EXACT, System::FRENCH_REPUBLICAN));
    QTest::newRow(
        "mixed calendars"
    ) << date(G::RANGE, point(13, {}, {}, DatePoint::EXACT, System::FRENCH_REPUBLICAN), point(1810));
    QTest::newRow("new year") << single(oldStyle(1700, 2, 10));
    QTest::newRow("new year, year only") << single(oldStyle(1700));
    QTest::newRow("new year, Gregorian") << single(oldStyle(1750, 2, {}, System::GREGORIAN));
    QTest::newRow("new year, other day") << single(
        point(1700, {}, {}, DatePoint::EXACT, System::JULIAN, {}, GenealogicalCalendar::NewYear {.month = 9, .day = 1})
    );
    QTest::newRow("new year with everything") << date(
        G::RANGE,
        point(1700, 2, 10, DatePoint::ESTIMATED, System::JULIAN, QTime(9, 30), ladyDay),
        oldStyle(1701)
    );
}
}

class DateFieldsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));
    }

    void fieldsRoundTrip_data() {
        addDates();
        using G = GenealogicalDate;
        QTest::newRow("text with a point")
            << date(G::MOMENT, point(1805, 2, 23), point(1805, 2, 23), u"4 ventôse an XIII"_s);
        QTest::newRow("text with a range") << date(G::RANGE, point(1850), {}, u"sedert 1850"_s);
    }

    void fieldsRoundTrip() {
        QFETCH(GenealogicalDate, date);
        const auto result = DateFields::fromDate(date).toDate();
        QVERIFY(result.has_value());
        QCOMPARE(*result, date);
    }

    void fieldsOfKinds() {
        using G = GenealogicalDate;
        QCOMPARE(DateFields::fromDate(single(point(1850))).kind, Kind::Single);
        QCOMPARE(DateFields::fromDate(date(G::MOMENT, {}, point(1850))).kind, Kind::Before);
        QCOMPARE(DateFields::fromDate(date(G::MOMENT, point(1850), {})).kind, Kind::After);
        QCOMPARE(DateFields::fromDate(date(G::MOMENT, point(1850), point(1860))).kind, Kind::Between);
        QCOMPARE(DateFields::fromDate(date(G::RANGE, point(1850), {})).kind, Kind::From);
        QCOMPARE(DateFields::fromDate(date(G::RANGE, {}, point(1860))).kind, Kind::To);
        QCOMPARE(DateFields::fromDate(date(G::RANGE, point(1850), point(1860))).kind, Kind::FromTo);
        // "From 1850 to 1850" lasted the whole year; it is not the single date "1850".
        QCOMPARE(DateFields::fromDate(date(G::RANGE, point(1850), point(1850))).kind, Kind::FromTo);

        // A kind with one point keeps it in start, also when the date stores it as the end.
        const auto before = DateFields::fromDate(date(G::MOMENT, {}, point(1850)));
        QCOMPARE(before.start.year, 1850);
        QVERIFY(before.end.isEmpty());
        QCOMPARE(DateFields::fromDate(date(G::RANGE, {}, point(1860))).start.year, 1860);
    }

    void emptyFieldsClearTheDate() {
        for (const auto kind:
             {Kind::Single, Kind::Before, Kind::After, Kind::Between, Kind::From, Kind::To, Kind::FromTo}) {
            const auto result = fields(kind, {}).toDate();
            QVERIFY(result.has_value());
            QVERIFY(result->isNull());
        }
    }

    void fieldsKeepText() {
        const auto withText = date(GenealogicalDate::MOMENT, point(1850), {}, u"na 1850"_s);
        QCOMPARE(DateFields::fromDate(withText).text, u"na 1850"_s);

        auto edited = fields(Kind::Single, fieldsPoint(0, 0, 1850));
        edited.text = u"anno 1850"_s;
        QCOMPARE(edited.toDate()->text(), u"anno 1850"_s);
    }

    void nullAndTextOnlyDatesGiveEmptyFields() {
        QCOMPARE(DateFields::fromDate({}), DateFields());
        QCOMPARE(DateFields::fromDate(textOnlyDate(u"Pasen 1850"_s)), DateFields());
    }

    void errors_data() {
        QTest::addColumn<DateFields>("input");

        QTest::newRow("no year") << fields(Kind::Single, fieldsPoint(12, 3, 0));
        QTest::newRow("day without month") << fields(Kind::Single, fieldsPoint(12, 0, 1850));
        QTest::newRow("30 February") << fields(Kind::Single, fieldsPoint(30, 2, 1852));
        QTest::newRow("French year XV") << fields(Kind::Single, fieldsPoint(0, 0, 15, System::FRENCH_REPUBLICAN));
        QTest::newRow("between without end") << fields(Kind::Between, fieldsPoint(0, 0, 1850));
        QTest::newRow("between without start") << fields(Kind::Between, {}, fieldsPoint(0, 0, 1850));
        QTest::newRow("end before start") << fields(Kind::FromTo, fieldsPoint(0, 0, 1855), fieldsPoint(0, 0, 1850));
        QTest::newRow("from to with a month but no year") << fields(Kind::FromTo, fieldsPoint(0, 3, 0));
        QTest::newRow("from to without end") << fields(Kind::FromTo, fieldsPoint(0, 0, 1850));
        QTest::newRow("from to without start") << fields(Kind::FromTo, {}, fieldsPoint(0, 0, 1850));

        auto timeWithoutDay = fields(Kind::Single, fieldsPoint(0, 3, 1850));
        timeWithoutDay.start.time = QTime(3, 47);
        QTest::newRow("time without day") << timeWithoutDay;

        auto aboutBetween = fields(Kind::Between, fieldsPoint(0, 0, 1850), fieldsPoint(0, 0, 1860));
        aboutBetween.start.quality = DatePoint::ABOUT;
        QTest::newRow("about on a between") << aboutBetween;
    }

    void errors() {
        QFETCH(DateFields, input);
        const auto result = input.toDate();
        QVERIFY(!result.has_value());
        QVERIFY(!result.error().isEmpty());
    }

    void partialEndCoversTheWholePeriod() {
        // "between May 1850 and 1850" is fine: 1850 lasts until 31 December.
        QVERIFY(fields(Kind::Between, fieldsPoint(0, 5, 1850), fieldsPoint(0, 0, 1850)).toDate().has_value());
    }

    void kindsWithOnePoint() {
        using G = GenealogicalDate;
        const auto year = fieldsPoint(0, 0, 1850);
        QCOMPARE(*fields(Kind::Before, year).toDate(), date(G::MOMENT, {}, point(1850)));
        QCOMPARE(*fields(Kind::After, year).toDate(), date(G::MOMENT, point(1850), {}));
        QCOMPARE(*fields(Kind::From, year).toDate(), date(G::RANGE, point(1850), {}));
        QCOMPARE(*fields(Kind::To, year).toDate(), date(G::RANGE, {}, point(1850)));
    }

    void kindsWithOnePointIgnoreTheEnd() {
        // The dialog keeps the end while switching kinds; it must not count.
        const auto withEnd = fields(Kind::After, fieldsPoint(0, 0, 1850), fieldsPoint(0, 0, 1840));
        QCOMPARE(*withEnd.toDate(), date(GenealogicalDate::MOMENT, point(1850), {}));
    }

    void maximumDay() {
        QCOMPARE(fieldsPoint(0, 2, 1852).maximumDay(), 29);
        QCOMPARE(fieldsPoint(0, 2, 1850).maximumDay(), 28);
        QCOMPARE(fieldsPoint(0, 2, 1900).maximumDay(), 28);
        QCOMPARE(fieldsPoint(0, 2, 1900, System::JULIAN).maximumDay(), 29);
        QCOMPARE(fieldsPoint(0, 4, 1850).maximumDay(), 30);
        QCOMPARE(fieldsPoint(0, 2, 0).maximumDay(), 29);
        QCOMPARE(fieldsPoint(0, 0, 1850).maximumDay(), 31);
        QCOMPARE(fieldsPoint(0, 1, 3, System::FRENCH_REPUBLICAN).maximumDay(), 30);
        QCOMPARE(fieldsPoint(0, 13, 3, System::FRENCH_REPUBLICAN).maximumDay(), 6);
        QCOMPARE(fieldsPoint(0, 13, 4, System::FRENCH_REPUBLICAN).maximumDay(), 5);
        QCOMPARE(fieldsPoint(0, 13, 0, System::FRENCH_REPUBLICAN).maximumDay(), 6);
        QCOMPARE(fieldsPoint(0, 0, 4, System::FRENCH_REPUBLICAN).maximumDay(), 30);
    }

    void monthsInYear() {
        QCOMPARE(fieldsPoint(0, 0, 1850).monthsInYear(), 12);
        QCOMPARE(fieldsPoint(0, 0, 0).monthsInYear(), 12);
        QCOMPARE(fieldsPoint(0, 0, 13, System::FRENCH_REPUBLICAN).monthsInYear(), 13);
        // A year the calendar does not have still gives the months of the calendar.
        QCOMPARE(fieldsPoint(0, 0, 1850, System::FRENCH_REPUBLICAN).monthsInYear(), 13);
    }

    void formatter_data() {
        QTest::addColumn<GenealogicalDate>("date");
        QTest::addColumn<QString>("expected");

        using G = GenealogicalDate;
        QTest::newRow("null") << GenealogicalDate() << QString();
        QTest::newRow("text only") << textOnlyDate(u"Pasen 1850"_s) << u"Pasen 1850"_s;
        QTest::newRow("day") << single(point(1850, 3, 12)) << u"12 March 1850"_s;
        QTest::newRow("about") << single(point(1850, {}, {}, DatePoint::ABOUT)) << u"about 1850"_s;
        QTest::newRow("before") << date(G::MOMENT, {}, point(1850)) << u"before 1850"_s;
        QTest::newRow("after") << date(G::MOMENT, point(1850), {}) << u"after 1850"_s;
        QTest::newRow("between") << date(G::MOMENT, point(1850), point(1855)) << u"between 1850 and 1855"_s;
        QTest::newRow("from to") << date(G::RANGE, point(1850), point(1860)) << u"from 1850 to 1860"_s;
        QTest::newRow("from") << date(G::RANGE, point(1850), {}) << u"from 1850"_s;
        QTest::newRow("to") << date(G::RANGE, {}, point(1860)) << u"to 1860"_s;
        QTest::newRow("time") << single(point(1950, 7, 4, DatePoint::EXACT, System::GREGORIAN, QTime(3, 47)))
                              << u"4 July 1950 03:47"_s;
        QTest::newRow("Julian") << single(point(1700, 3, 12, DatePoint::EXACT, System::JULIAN))
                                << u"12 March 1700 (Julian)"_s;
        QTest::newRow("new year") << single(oldStyle(1700, 2, 10))
                                  << u"10 February 1700 (Julian) (new year 25 March)"_s;
        QTest::newRow("text with points is not shown")
            << date(G::MOMENT, point(1850), point(1850), u"anno 1850"_s) << u"1850"_s;
        QTest::newRow("French") << single(point(13, 6, 4, DatePoint::EXACT, System::FRENCH_REPUBLICAN))
                                << u"4 Ventôse an XIII"_s;
    }

    void formatter() {
        QFETCH(GenealogicalDate, date);
        QFETCH(QString, expected);
        QCOMPARE(formatDate(date), expected);
    }

    void parserReadsFormatter_data() {
        addDates();
    }

    void parserReadsFormatter() {
        QFETCH(GenealogicalDate, date);
        const auto input = DateInput::read(formatDate(date));
        QCOMPARE(input.status, DateInput::Status::Recognised);
        QCOMPARE(input.date, date);
        QVERIFY(input.readAsHint().isEmpty());
    }

    void parser_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<GenealogicalDate>("expected");

        using G = GenealogicalDate;
        const auto french = [](int year, std::optional<int> month = {}, std::optional<int> day = {}) {
            return single(point(year, month, day, DatePoint::EXACT, System::FRENCH_REPUBLICAN));
        };
        QTest::newRow("ISO day") << u"1850-03-12"_s << single(point(1850, 3, 12));
        QTest::newRow("ISO month") << u"1850-03"_s << single(point(1850, 3));
        QTest::newRow("day first with dashes") << u"12-03-1850"_s << single(point(1850, 3, 12));
        QTest::newRow("day first with slashes") << u"12/03/1850"_s << single(point(1850, 3, 12));
        QTest::newRow("day first with dots") << u"12.03.1850"_s << single(point(1850, 3, 12));
        QTest::newRow("month and year") << u"03-1850"_s << single(point(1850, 3));
        QTest::newRow("short month") << u"12 Mar 1850"_s << single(point(1850, 3, 12));
        QTest::newRow("upper case") << u"12 MARCH 1850"_s << single(point(1850, 3, 12));
        QTest::newRow("comma") << u"12 March, 1850"_s << single(point(1850, 3, 12));
        QTest::newRow("abt") << u"abt 1850"_s << single(point(1850, {}, {}, DatePoint::ABOUT));
        QTest::newRow("ca.") << u"ca. 1850"_s << single(point(1850, {}, {}, DatePoint::ABOUT));
        QTest::newRow("est") << u"est 1850"_s << single(point(1850, {}, {}, DatePoint::ESTIMATED));
        QTest::newRow("calc") << u"calc 1850"_s << single(point(1850, {}, {}, DatePoint::CALCULATED));
        QTest::newRow("bef") << u"bef 1850"_s << date(G::MOMENT, {}, point(1850));
        QTest::newRow("aft") << u"aft 1850"_s << date(G::MOMENT, point(1850), {});
        QTest::newRow("bet") << u"bet 1850 and 1855"_s << date(G::MOMENT, point(1850), point(1855));
        QTest::newRow("between with quality")
            << u"between calc 1849 and calc 1850"_s
            << date(G::MOMENT, point(1849, {}, {}, DatePoint::CALCULATED), point(1850, {}, {}, DatePoint::CALCULATED));
        QTest::newRow("o.s.") << u"12 March 1700 o.s."_s
                              << single(point(1700, 3, 12, DatePoint::EXACT, System::JULIAN));
        QTest::newRow("French without accent") << u"4 ventose an 13"_s << french(13, 6, 4);
        QTest::newRow("French without an") << u"Ventôse XIII"_s << french(13, 6);
        QTest::newRow("French year") << u"an XIII"_s << french(13);
        QTest::newRow("new year before the calendar")
            << u"(new year 25 March) 10 February 1700 o.s."_s << single(oldStyle(1700, 2, 10));
        QTest::newRow("new year, short month")
            << u"1750 (new year 25 Mar)"_s << single(oldStyle(1750, {}, {}, System::GREGORIAN));
        QTest::newRow("French with time")
            << u"4 Ventôse an XIII 10:00"_s
            << single(point(13, 6, 4, DatePoint::EXACT, System::FRENCH_REPUBLICAN, QTime(10, 0)));
    }

    void parser() {
        QFETCH(QString, text);
        QFETCH(GenealogicalDate, expected);
        const auto input = DateInput::read(text);
        QCOMPARE(input.status, DateInput::Status::Recognised);
        QCOMPARE(input.date, expected);
    }

    void parserDoesNotRecognise_data() {
        QTest::addColumn<QString>("text");

        QTest::newRow("words") << u"Pasen 1850"_s;
        QTest::newRow("between without and") << u"between 1850"_s;
        QTest::newRow("unknown month") << u"12 Foo 1850"_s;
        QTest::newRow("two days") << u"12 13 March 1850"_s;
        QTest::newRow("only a keyword") << u"before"_s;
        QTest::newRow("French month with Julian") << u"4 Ventôse 1805 (Julian)"_s;
        QTest::newRow("new year without day") << u"1700 (new year March)"_s;
        QTest::newRow("new year with unknown month") << u"1700 (new year 25 Foo)"_s;
    }

    void parserDoesNotRecognise() {
        QFETCH(QString, text);
        QVERIFY(!parseDate(text).has_value());
        QCOMPARE(DateInput::read(text).status, DateInput::Status::NotRecognised);
    }

    void newYearOnFrenchIsInvalid() {
        // The parser reads it; the checks refuse it.
        const auto input = DateInput::read(u"4 Ventôse an XIII (new year 25 March)"_s);
        QCOMPARE(input.status, DateInput::Status::Invalid);
        QCOMPARE(input.fields.start.newYear, std::optional(ladyDay));
    }

    void readInput() {
        QCOMPARE(DateInput::read(u"  "_s).status, DateInput::Status::Empty);
        QVERIFY(DateInput::read(u""_s).date.isNull());

        const auto recognised = DateInput::read(u"abt 1850"_s);
        QCOMPARE(recognised.status, DateInput::Status::Recognised);
        QCOMPARE(recognised.date.start()->quality(), DatePoint::ABOUT);
        QCOMPARE(recognised.readAsHint(), u"Read as: about 1850"_s);

        const auto notRecognised = DateInput::read(u" Pasen 1850 "_s);
        QCOMPARE(notRecognised.status, DateInput::Status::NotRecognised);
        QCOMPARE(notRecognised.date, textOnlyDate(u"Pasen 1850"_s));
        QVERIFY(notRecognised.readAsHint().isEmpty());

        const auto invalid = DateInput::read(u"between 1855 and 1850"_s);
        QCOMPARE(invalid.status, DateInput::Status::Invalid);
        QCOMPARE(invalid.date, textOnlyDate(u"between 1855 and 1850"_s));
        QVERIFY(!invalid.problem.isEmpty());
        QCOMPARE(invalid.fields.kind, Kind::Between);

        const auto impossibleDay = DateInput::read(u"30 February 1850"_s);
        QCOMPARE(impossibleDay.status, DateInput::Status::Invalid);
        QCOMPARE(impossibleDay.fields.start.day, 30);
    }
};

QTEST_MAIN(DateFieldsTest)

#include "date_fields_test.moc"
