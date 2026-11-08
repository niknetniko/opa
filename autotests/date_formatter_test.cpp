/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
#include "dates/date_formatter.h"

#include "dates/genealogical_date.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestDateFormatter : public QObject {
    Q_OBJECT

    static GenealogicalDate exact(const int year, const int month = 6, const int day = 15) {
        const auto point =
            *DatePoint::fromParts(DatePoint::EXACT, GenealogicalCalendar::System::GREGORIAN, year, month, day, {}, {});
        return *GenealogicalDate::create(GenealogicalDate::MOMENT, point, point);
    }

private Q_SLOTS:
    void testLifeSpanBothYears() {
        QCOMPARE(formatLifeSpan(exact(1823), exact(1890)), u"1823–1890"_s);
    }

    void testLifeSpanOnlyBirth() {
        QCOMPARE(formatLifeSpan(exact(1886), {}), u"1886–"_s);
    }

    void testLifeSpanOnlyDeath() {
        QCOMPARE(formatLifeSpan({}, exact(1921)), u"–1921"_s);
    }

    void testLifeSpanNoDates() {
        QVERIFY(formatLifeSpan({}, {}).isEmpty());
    }

    void testLifeSpanRangeUsesEarliestYear() {
        const auto start =
            *DatePoint::fromParts(DatePoint::EXACT, GenealogicalCalendar::System::GREGORIAN, 1850, {}, {}, {}, {});
        const auto end =
            *DatePoint::fromParts(DatePoint::EXACT, GenealogicalCalendar::System::GREGORIAN, 1855, {}, {}, {}, {});
        const auto between = *GenealogicalDate::create(GenealogicalDate::MOMENT, start, end);

        QCOMPARE(formatLifeSpan(between, {}), u"1850–"_s);
    }

    void testLifeSpanTextOnlyDateHasNoYear() {
        const auto text = *GenealogicalDate::create(GenealogicalDate::MOMENT, std::nullopt, std::nullopt, u"young"_s);

        QCOMPARE(formatLifeSpan(exact(1823), text), u"1823–"_s);
    }
};

QTEST_GUILESS_MAIN(TestDateFormatter)

#include "date_formatter_test.moc"
