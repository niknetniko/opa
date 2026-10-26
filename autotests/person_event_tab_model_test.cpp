/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "ui/person/detail/person_event_tab_model.h"

#include "database/database.h"
#include "database/event/event_repository.h"
#include "dates/date_formatter.h"
#include "dates/genealogical_date.h"
#include "test_utils.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

using Model = PersonEventTabModel;

class TestPersonEventTabModel : public QObject {
    Q_OBJECT

    IntegerPrimaryKey insertPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    static GenealogicalDate dateInYear(int year) {
        const auto point =
            *DatePoint::fromParts(DatePoint::EXACT, GenealogicalCalendar::System::GREGORIAN, year, 1, 1, {}, {});
        return *GenealogicalDate::create(GenealogicalDate::MOMENT, point, point);
    }

    /**
     * Insert an event linked to the person. The year determines the order of the events in the model.
     */
    IntegerPrimaryKey insertEvent(IntegerPrimaryKey personId, const QString& role, int year) {
        const EventRepository repo;
        const auto date = dateInYear(year).toDatabaseFormat();
        const auto eventId = repo.insertFullEvent(u"Birth"_s, date, u"Event %1"_s.arg(year), u""_s, personId, role);
        VERIFY_OR_THROW(eventId.has_value());
        return *eventId;
    }

    static QStringList topLevelGroups(const Model& model) {
        QStringList groups;
        for (int row = 0; row < model.rowCount(); ++row) {
            groups.append(model.index(row, 0).data().toString());
        }
        return groups;
    }

    static const PersonEventEntity* eventAt(const Model& model, int groupRow, int row) {
        return model.itemAt(model.index(row, 0, model.index(groupRow, 0)));
    }

    static QList<IntegerPrimaryKey> eventIdsInGroup(const Model& model, int groupRow) {
        QList<IntegerPrimaryKey> ids;
        for (int row = 0; row < model.rowCount(model.index(groupRow, 0)); ++row) {
            const auto* event = eventAt(model, groupRow, row);
            VERIFY_OR_THROW(event != nullptr);
            ids.append(event->id);
        }
        return ids;
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void passesModelTester() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 1900);
        insertEvent(personId, u"Witness"_s, 1910);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void emptyForPersonWithoutEvents() {
        const auto personId = insertPerson();

        const Model model(personId);
        QCOMPARE(model.rowCount(), 0);
    }

    void groupsAreRolesInOrderOfFirstAppearance() {
        const auto personId = insertPerson();
        const auto first = insertEvent(personId, u"Witness"_s, 1900);
        const auto second = insertEvent(personId, u"Primary"_s, 1910);
        const auto third = insertEvent(personId, u"Witness"_s, 1920);

        const Model model(personId);
        QCOMPARE(topLevelGroups(model), QStringList({u"Witness"_s, u"Primary"_s}));
        QCOMPARE(eventIdsInGroup(model, 0), QList<IntegerPrimaryKey>({first, third}));
        QCOMPARE(eventIdsInGroup(model, 1), QList<IntegerPrimaryKey>({second}));
    }

    void groupRowsAreNotEvents() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 1900);

        const Model model(personId);
        const auto group = model.index(0, 0);
        QVERIFY(!group.parent().isValid());
        QVERIFY(model.itemAt(group) == nullptr);
        QVERIFY(!model.index(0, Model::TYPE).data().isValid());
        QVERIFY(!model.index(0, Model::NAME).data().isValid());
    }

    void eventRowColumns() {
        const auto personId = insertPerson();
        const auto eventId = insertEvent(personId, u"Primary"_s, 1900);
        const auto relations = EventRepository().findRelationsForEvent(eventId);
        QCOMPARE(relations.size(), 1);

        const Model model(personId);
        const auto event = model.index(0, 0, model.index(0, 0));
        QVERIFY(event.parent().isValid());
        QCOMPARE(event.siblingAtColumn(Model::ROLE).data().toString(), u"Primary"_s);
        QCOMPARE(event.siblingAtColumn(Model::TYPE).data().toString(), u"Birth"_s);
        QCOMPARE(event.siblingAtColumn(Model::NAME).data().toString(), u"Event 1900"_s);

        const auto* item = model.itemAt(event);
        QVERIFY(item != nullptr);
        QCOMPARE(item->id, eventId);
        QCOMPARE(item->relationId, relations.first().id);
    }

    void dateColumnIsLocalized() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 1900);

        const Model model(personId);
        const auto event = model.index(0, Model::DATE, model.index(0, 0));
        QCOMPARE(event.data().toString(), formatDate(dateInYear(1900)));
    }

    void emptyDateHasNoValue() {
        const auto personId = insertPerson();
        const EventRepository repo;
        QVERIFY(repo.insertEventWithRelation(u"Birth"_s, personId, u"Primary"_s).has_value());

        const Model model(personId);
        const auto event = model.index(0, Model::DATE, model.index(0, 0));
        QVERIFY(!event.data().isValid());
    }

    void onlyEventsOfThisPerson() {
        const auto personId = insertPerson();
        const auto otherId = insertPerson();
        const auto own = insertEvent(personId, u"Primary"_s, 1900);
        insertEvent(otherId, u"Primary"_s, 1910);
        insertEvent(otherId, u"Witness"_s, 1920);

        const Model model(personId);
        QCOMPARE(topLevelGroups(model), QStringList({u"Primary"_s}));
        QCOMPARE(eventIdsInGroup(model, 0), QList<IntegerPrimaryKey>({own}));
    }

    void linkingWithNewRoleAddsGroup() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 1900);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(topLevelGroups(model), QStringList({u"Primary"_s}));

        const EventRepository repo;
        const auto eventId = repo.insertEvent(u"Marriage"_s);
        QVERIFY(eventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Witness"_s).has_value());

        QCOMPARE(topLevelGroups(model), QStringList({u"Primary"_s, u"Witness"_s}));
        QCOMPARE(eventIdsInGroup(model, 1), QList<IntegerPrimaryKey>({*eventId}));
    }

    void unlinkingLastEventOfRoleRemovesGroup() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 1900);
        const auto witnessEvent = insertEvent(personId, u"Witness"_s, 1910);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(topLevelGroups(model), QStringList({u"Primary"_s, u"Witness"_s}));

        const EventRepository repo;
        const auto* witness = eventAt(model, 1, 0);
        QVERIFY(witness != nullptr);
        QCOMPARE(witness->id, witnessEvent);
        QVERIFY(repo.deleteEventRelation(witness->relationId));

        QCOMPARE(topLevelGroups(model), QStringList({u"Primary"_s}));
    }

    void changingRoleMovesEventToOtherGroup() {
        const auto personId = insertPerson();
        const auto primaryEvent = insertEvent(personId, u"Primary"_s, 1900);
        const auto witnessEvent = insertEvent(personId, u"Witness"_s, 1910);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        const EventRepository repo;
        const auto* witness = eventAt(model, 1, 0);
        QVERIFY(witness != nullptr);
        QVERIFY(repo.updateEventRelationRole(witness->relationId, u"Primary"_s));

        QCOMPARE(topLevelGroups(model), QStringList({u"Primary"_s}));
        QCOMPARE(eventIdsInGroup(model, 0), QList<IntegerPrimaryKey>({primaryEvent, witnessEvent}));
    }
};

QTEST_MAIN(TestPersonEventTabModel)
#include "person_event_tab_model_test.moc"
