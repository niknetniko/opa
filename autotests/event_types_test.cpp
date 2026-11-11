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
};

QTEST_MAIN(TestEventTypes)

#include "event_types_test.moc"
