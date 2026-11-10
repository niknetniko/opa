/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
#include "database/event/event_types.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;
using EventTypes::Values;

class TestEventTypes : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void testChildEventsIncludeBirthEvents() {
        const auto children = EventTypes::childEventsInOrder();
        for (const auto type: EventTypes::birthEventsInOrder()) {
            QVERIFY(children.contains(type));
        }
        QVERIFY(children.contains(Values::Adoption));
        QVERIFY(children.contains(Values::Recognition));
    }

    void testAdoptionIsNoBirthEvent() {
        // Birth events give the date of birth; an adoption or recognition never does.
        QVERIFY(!EventTypes::birthEventsInOrder().contains(Values::Adoption));
        QVERIFY(!EventTypes::birthEventsInOrder().contains(Values::Recognition));
    }

    void testFamilyEventsAreRelationshipAndChildEvents() {
        QCOMPARE(
            EventTypes::familyEvents(),
            EventTypes::relationshipEventsInOrder() + EventTypes::childEventsInOrder()
        );
    }

    void testIsFamilyEvent_data() {
        QTest::addColumn<QString>("type");
        QTest::addColumn<bool>("expected");

        QTest::newRow("birth") << u"Birth"_s << true;
        QTest::newRow("baptism") << u"Baptism"_s << true;
        QTest::newRow("adoption") << u"Adoption"_s << true;
        QTest::newRow("recognition") << u"Recognition"_s << true;
        QTest::newRow("marriage") << u"Marriage"_s << true;
        QTest::newRow("divorce") << u"Divorce"_s << true;
        QTest::newRow("death") << u"Death"_s << false;
        QTest::newRow("funeral") << u"Funeral"_s << false;
        QTest::newRow("typed by the user") << u"Emigration"_s << false;
        QTest::newRow("empty") << QString() << false;
    }

    void testIsFamilyEvent() {
        QFETCH(QString, type);
        QFETCH(bool, expected);

        QCOMPARE(EventTypes::isFamilyEvent(type), expected);
    }
};

QTEST_MAIN(TestEventTypes)

#include "event_types_test.moc"
