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
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "database/location/location_repository.h"
#include "dates/date_formatter.h"
#include "dates/genealogical_date.h"
#include "test_utils.h"
#include "widgets/formatted_identifier_delegate.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

using Model = PersonEventTabModel;
using Grouping = PersonEventTabModel::Grouping;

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
        const auto eventId =
            repo.insertFullEvent({.type = u"Birth"_s, .date = date, .name = u"Event %1"_s.arg(year)}, personId, role);
        VERIFY_OR_THROW(eventId.has_value());
        return *eventId;
    }

    /**
     * The event IDs in the order of the rows.
     */
    static QList<IntegerPrimaryKey> eventIds(const Model& model) {
        QList<IntegerPrimaryKey> ids;
        for (int row = 0; row < model.rowCount(); ++row) {
            const auto* event = model.itemAt(model.index(row, 0));
            VERIFY_OR_THROW(event != nullptr);
            ids.append(event->id);
        }
        return ids;
    }

    /**
     * Insert an event of the given type, linked to the person.
     */
    IntegerPrimaryKey insertTypedEvent(IntegerPrimaryKey personId, const QString& type, const QString& role, int year) {
        const auto date = dateInYear(year).toDatabaseFormat();
        const auto eventId = EventRepository().insertFullEvent({.type = type, .date = date}, personId, role);
        VERIFY_OR_THROW(eventId.has_value());
        return *eventId;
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

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(model.rowCount(), 0);
    }

    void isFlatListInDateOrder() {
        const auto personId = insertPerson();
        const auto late = insertEvent(personId, u"Witness"_s, 1920);
        const auto early = insertEvent(personId, u"Primary"_s, 1900);
        const auto middle = insertEvent(personId, u"Witness"_s, 1910);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({early, middle, late}));
        QVERIFY(!model.index(0, 0).parent().isValid());
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);
    }

    void eventRowColumns() {
        const auto personId = insertPerson();
        const auto eventId = insertEvent(personId, u"Primary"_s, 1900);
        const auto relations = EventRepository().findRelationsForEvent(eventId);
        QCOMPARE(relations.size(), 1);

        Model model(personId);
        model.setGrouping(Grouping::None);
        const auto event = model.index(0, 0);
        QCOMPARE(
            event.siblingAtColumn(Model::ID).data().toString(),
            format_id(FormattedIdentifierDelegate::EVENT, eventId)
        );
        QCOMPARE(event.siblingAtColumn(Model::ROLE).data().toString(), EventRoles::toDisplayString(u"Primary"_s));
        QCOMPARE(event.siblingAtColumn(Model::TYPE).data().toString(), EventTypes::toDisplayString(u"Birth"_s));
        QCOMPARE(event.siblingAtColumn(Model::DESCRIPTION).data().toString(), u"Event 1900"_s);
        QVERIFY(event.siblingAtColumn(Model::PLACE).data().toString().isEmpty());

        const auto* item = model.itemAt(event);
        QVERIFY(item != nullptr);
        QCOMPARE(item->id, eventId);
        QCOMPARE(item->relationId, relations.first().id);
    }

    void idSortsOnNumber() {
        const auto personId = insertPerson();
        const auto eventId = insertEvent(personId, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(model.index(0, Model::ID).data(SortRole).toLongLong(), eventId);
    }

    void placeIsLocationName() {
        const auto personId = insertPerson();
        const auto locationId = LocationRepository().insert(u"Gent"_s, u"City"_s, std::nullopt);
        QVERIFY(locationId.has_value());
        const auto date = dateInYear(1900).toDatabaseFormat();
        QVERIFY(
            EventRepository()
                .insertFullEvent({.type = u"Birth"_s, .date = date, .locationId = locationId}, personId, u"Primary"_s)
                .has_value()
        );

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(model.index(0, Model::PLACE).data().toString(), u"Gent"_s);
    }

    void dateColumnIsLocalized() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(model.index(0, Model::DATE).data().toString(), formatDate(dateInYear(1900)));
    }

    void dateSortsChronologically() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Primary"_s, 900);
        insertEvent(personId, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        const auto first = model.index(0, Model::DATE).data(SortRole);
        const auto second = model.index(1, Model::DATE).data(SortRole);
        // As text, "1900" would sort before "900".
        QVERIFY(first.toLongLong() < second.toLongLong());
    }

    void emptyDateHasNoValueAndSortsLast() {
        const auto personId = insertPerson();
        const EventRepository repo;
        QVERIFY(repo.insertFullEvent({.type = u"Birth"_s}, personId, u"Primary"_s).has_value());
        insertEvent(personId, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(!model.index(1, Model::DATE).data().isValid());
        QVERIFY(
            model.index(0, Model::DATE).data(SortRole).toLongLong() <
            model.index(1, Model::DATE).data(SortRole).toLongLong()
        );
    }

    void onlyEventsOfThisPerson() {
        const auto personId = insertPerson();
        const auto otherId = insertPerson();
        const auto own = insertEvent(personId, u"Primary"_s, 1900);
        insertEvent(otherId, u"Primary"_s, 1910);
        insertEvent(otherId, u"Witness"_s, 1920);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({own}));
    }

    void linkingAddsRow() {
        const auto personId = insertPerson();
        const auto first = insertEvent(personId, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        const EventRepository repo;
        const auto eventId = repo.insertEvent({.type = u"Marriage"_s});
        QVERIFY(eventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Witness"_s).has_value());

        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({first, *eventId}));
    }

    void unlinkingRemovesRow() {
        const auto personId = insertPerson();
        const auto primaryEvent = insertEvent(personId, u"Primary"_s, 1900);
        insertEvent(personId, u"Witness"_s, 1910);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        const auto* witness = model.itemAt(model.index(1, 0));
        QVERIFY(witness != nullptr);
        QVERIFY(EventRepository().deleteEventRelation(witness->relationId));

        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({primaryEvent}));
    }

    void changingRoleUpdatesRow() {
        const auto personId = insertPerson();
        insertEvent(personId, u"Witness"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        const auto* witness = model.itemAt(model.index(0, 0));
        QVERIFY(witness != nullptr);
        QVERIFY(EventRepository().updateEventRelationRole(witness->relationId, u"Primary"_s));

        QCOMPARE(model.index(0, Model::ROLE).data().toString(), EventRoles::toDisplayString(u"Primary"_s));
    }

    void groupedByTypeInOrderOfFirstAppearance() {
        const auto personId = insertPerson();
        const auto birth = insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        const auto marriage = insertTypedEvent(personId, u"Marriage"_s, u"Primary"_s, 1920);
        const auto otherBirth = insertTypedEvent(personId, u"Birth"_s, u"Father"_s, 1925);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setGrouping(Grouping::Type);
        QCOMPARE(model.grouping(), Grouping::Type);

        QCOMPARE(model.rowCount(), 2);
        const auto birthGroup = model.index(0, 0);
        const auto marriageGroup = model.index(1, 0);
        QVERIFY(model.itemAt(birthGroup) == nullptr);
        QCOMPARE(birthGroup.data().toString(), EventTypes::toDisplayString(u"Birth"_s));
        QCOMPARE(marriageGroup.data().toString(), EventTypes::toDisplayString(u"Marriage"_s));

        QCOMPARE(model.rowCount(birthGroup), 2);
        QCOMPARE(model.itemAt(model.index(0, 0, birthGroup))->id, birth);
        QCOMPARE(model.itemAt(model.index(1, 0, birthGroup))->id, otherBirth);
        QCOMPARE(model.itemAt(model.index(0, 0, marriageGroup))->id, marriage);
    }

    void ungroupingGivesFlatListAgain() {
        const auto personId = insertPerson();
        const auto birth = insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        const auto marriage = insertTypedEvent(personId, u"Marriage"_s, u"Primary"_s, 1920);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setGrouping(Grouping::Type);
        model.setGrouping(Grouping::None);

        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({birth, marriage}));
    }

    void groupingSurvivesReload() {
        const auto personId = insertPerson();
        insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::Type);
        insertTypedEvent(personId, u"Marriage"_s, u"Primary"_s, 1920);

        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.itemAt(model.index(1, 0)) == nullptr);
    }

    void hidingOtherRolesKeepsPrimaryAndPartner() {
        const auto personId = insertPerson();
        const auto primary = insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        const auto partner = insertTypedEvent(personId, u"Marriage"_s, u"Partner"_s, 1920);
        insertTypedEvent(personId, u"Marriage"_s, u"Witness"_s, 1930);
        insertTypedEvent(personId, u"Birth"_s, u"Father"_s, 1925);

        Model model(personId);
        model.setGrouping(Grouping::None);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model.isShowingOtherRoles());
        QCOMPARE(model.rowCount(), 4);

        model.setShowingOtherRoles(false);
        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({primary, partner}));

        model.setShowingOtherRoles(true);
        QCOMPARE(model.rowCount(), 4);
    }

    void hiddenRolesStayHiddenAfterReload() {
        const auto personId = insertPerson();
        const auto primary = insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);

        Model model(personId);
        model.setGrouping(Grouping::None);
        model.setShowingOtherRoles(false);
        insertTypedEvent(personId, u"Marriage"_s, u"Witness"_s, 1930);

        QCOMPARE(eventIds(model), QList<IntegerPrimaryKey>({primary}));
    }

    void filterAndGroupingCombine() {
        const auto personId = insertPerson();
        insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        insertTypedEvent(personId, u"Marriage"_s, u"Witness"_s, 1930);

        Model model(personId);
        model.setGrouping(Grouping::Type);
        model.setShowingOtherRoles(false);

        // The marriage group is gone with its only event.
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.index(0, 0).data().toString(), EventTypes::toDisplayString(u"Birth"_s));
    }

    void groupedByRoleByDefault() {
        const auto personId = insertPerson();
        const auto witness = insertTypedEvent(personId, u"Marriage"_s, u"Witness"_s, 1890);
        const auto birth = insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        const auto otherWitness = insertTypedEvent(personId, u"Marriage"_s, u"Witness"_s, 1930);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(model.grouping(), Grouping::Role);

        // Groups in the order of their first event, named with the translated role.
        QCOMPARE(model.rowCount(), 2);
        const auto witnessGroup = model.index(0, 0);
        const auto primaryGroup = model.index(1, 0);
        QVERIFY(model.itemAt(witnessGroup) == nullptr);
        QCOMPARE(witnessGroup.data().toString(), EventRoles::toDisplayString(u"Witness"_s));
        QCOMPARE(primaryGroup.data().toString(), EventRoles::toDisplayString(u"Primary"_s));

        QCOMPARE(model.rowCount(witnessGroup), 2);
        QCOMPARE(model.itemAt(model.index(0, 0, witnessGroup))->id, witness);
        QCOMPARE(model.itemAt(model.index(1, 0, witnessGroup))->id, otherWitness);
        QCOMPARE(model.itemAt(model.index(0, 0, primaryGroup))->id, birth);
    }

    void changingRoleMovesEventToOtherRoleGroup() {
        const auto personId = insertPerson();
        insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        insertTypedEvent(personId, u"Marriage"_s, u"Witness"_s, 1930);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(model.rowCount(), 2);

        const auto* witness = model.itemAt(model.index(0, 0, model.index(1, 0)));
        QVERIFY(witness != nullptr);
        QVERIFY(EventRepository().updateEventRelationRole(witness->relationId, u"Primary"_s));

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.rowCount(model.index(0, 0)), 2);
    }

    void switchingBetweenGroupings() {
        const auto personId = insertPerson();
        insertTypedEvent(personId, u"Birth"_s, u"Primary"_s, 1900);
        insertTypedEvent(personId, u"Birth"_s, u"Father"_s, 1925);

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(model.rowCount(), 2);

        model.setGrouping(Grouping::Type);
        QCOMPARE(model.rowCount(), 1);

        model.setGrouping(Grouping::None);
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.itemAt(model.index(0, 0)) != nullptr);

        model.setGrouping(Grouping::Role);
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.itemAt(model.index(0, 0)) == nullptr);
    }
};

QTEST_MAIN(TestPersonEventTabModel)
#include "person_event_tab_model_test.moc"
