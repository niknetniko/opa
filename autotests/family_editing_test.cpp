/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "database/family/family_editing.h"

#include "database/database.h"
#include "database/event/event_repository.h"
#include "database/family/family_repository.h"
#include "test_utils.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTest>
#include <algorithm>

using namespace Qt::Literals::StringLiterals;

class TestFamilyEditing : public QObject {
    Q_OBJECT

    IntegerPrimaryKey addPerson(const QString& sex) {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, '%1')"_s.arg(sex));
    }

    IntegerPrimaryKey addEvent(const QString& type) {
        return insertQuery(u"INSERT INTO events (type) VALUES ('%1')"_s.arg(type));
    }

    void link(const IntegerPrimaryKey eventId, const IntegerPrimaryKey personId, const QString& role) {
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, '%3')"_s.arg(eventId)
                        .arg(personId)
                        .arg(role));
    }

    /**
     * The roles on an event as "person:role", sorted.
     */
    static QStringList roles(const IntegerPrimaryKey eventId) {
        QStringList result;
        for (const auto& participant: EventRepository().findRelationsForEvent(eventId)) {
            result.append(u"%1:%2"_s.arg(participant.personId).arg(participant.role));
        }
        result.sort();
        return result;
    }

    static QStringList expected(QStringList list) {
        list.sort();
        return list;
    }

    static QString role(const IntegerPrimaryKey personId, const QString& role) {
        return u"%1:%2"_s.arg(personId).arg(role);
    }

    /**
     * The children of a family, by the views.
     */
    static QList<IntegerPrimaryKey> childrenOf(const FamilyKey& family) {
        QList<IntegerPrimaryKey> children;
        for (const auto& member: FamilyRepository().findFamiliesOfPerson(family.first)) {
            if (member.family == family && member.position == FamilyPosition::Child) {
                children.append(member.personId);
            }
        }
        return children;
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        auto db = QSqlDatabase::database();
        db.close();
    }

    void testBiologicalParentRole() {
        QCOMPARE(FamilyEditing::biologicalParentRole(u"Male"_s), u"Father"_s);
        QCOMPARE(FamilyEditing::biologicalParentRole(u"Female"_s, u"Mother"_s), u"Mother"_s);
        QCOMPARE(FamilyEditing::biologicalParentRole(u"Unknown"_s), u"Father"_s);
        QCOMPARE(FamilyEditing::biologicalParentRole(u"Unknown"_s, u"Father"_s), u"Mother"_s);
    }

    void testFindOrAddBirth() {
        const auto child = addPerson(u"Male"_s);

        const auto added = FamilyEditing::findOrAddBirth(child);
        QVERIFY(added.has_value());
        QCOMPARE(roles(*added), QStringList {role(child, u"Primary"_s)});
        QCOMPARE(FamilyEditing::findOrAddBirth(child), added);
    }

    void testSetParentsOnEventReplacesOnlyWhenAsked() {
        const auto child = addPerson(u"Male"_s);
        const auto father = addPerson(u"Male"_s);
        const auto otherFather = addPerson(u"Male"_s);
        const auto mother = addPerson(u"Female"_s);
        const auto birth = addEvent(u"Birth"_s);
        link(birth, child, u"Primary"_s);
        link(birth, father, u"Father"_s);

        QVERIFY(
            FamilyEditing::setParentsOnEvent(
                birth,
                {{.personId = otherFather, .role = u"Father"_s}, {.personId = mother, .role = u"Mother"_s}},
                false
            )
        );
        QCOMPARE(
            roles(birth),
            expected(
                {role(child, u"Primary"_s),
                 role(father, u"Father"_s),
                 role(otherFather, u"Father"_s),
                 role(mother, u"Mother"_s)}
            )
        );

        QVERIFY(FamilyEditing::setParentsOnEvent(birth, {{.personId = father, .role = u"Father"_s}}, true));
        QCOMPARE(
            roles(birth),
            expected({role(child, u"Primary"_s), role(father, u"Father"_s), role(mother, u"Mother"_s)})
        );
    }

    void testBiologicalParentsOf() {
        const auto mother = addPerson(u"Female"_s);
        const auto father = addPerson(u"Male"_s);
        const auto unknown = addPerson(u"Unknown"_s);

        const auto couple = FamilyEditing::biologicalParentsOf(FamilyKey::of(mother, father));
        QCOMPARE(couple.size(), 2);
        QCOMPARE(couple[0].personId, mother);
        QCOMPARE(couple[0].role, u"Mother"_s);
        QCOMPARE(couple[1].personId, father);
        QCOMPARE(couple[1].role, u"Father"_s);

        const auto withUnknown = FamilyEditing::biologicalParentsOf(FamilyKey::of(mother, unknown));
        QCOMPARE(withUnknown[1].role, u"Father"_s);

        const auto single = FamilyEditing::biologicalParentsOf(FamilyKey::of(father));
        QCOMPARE(single.size(), 1);
        QCOMPARE(single[0].role, u"Father"_s);
    }

    void testAddRelationshipEventMakesTheLowestIdPrimary() {
        const auto first = addPerson(u"Male"_s);
        const auto second = addPerson(u"Female"_s);

        const auto marriage = FamilyEditing::addRelationshipEvent(u"Marriage"_s, second, first, {}, std::nullopt);

        QVERIFY(marriage.has_value());
        QCOMPARE(roles(*marriage), expected({role(first, u"Primary"_s), role(second, u"Partner"_s)}));
    }

    void testAddOtherParent() {
        const auto father = addPerson(u"Male"_s);
        const auto partner = addPerson(u"Female"_s);
        const auto child = addPerson(u"Female"_s);
        const auto birth = addEvent(u"Birth"_s);
        link(birth, child, u"Primary"_s);
        link(birth, father, u"Father"_s);
        const auto adopted = addPerson(u"Male"_s);
        const auto adoption = addEvent(u"Adoption"_s);
        link(adoption, adopted, u"Primary"_s);
        link(adoption, father, u"AdoptiveParent"_s);

        QVERIFY(FamilyEditing::addOtherParent(child, father, partner, u"Female"_s));
        QVERIFY(FamilyEditing::addOtherParent(adopted, father, partner, u"Female"_s));

        QVERIFY(roles(birth).contains(role(partner, u"Mother"_s)));
        QVERIFY(roles(adoption).contains(role(partner, u"AdoptiveParent"_s)));
        auto children = childrenOf(FamilyKey::of(father, partner));
        std::ranges::sort(children);
        QCOMPARE(children, (QList<IntegerPrimaryKey> {child, adopted}));
    }

    void testAddOtherParentWithoutALink() {
        const auto father = addPerson(u"Male"_s);
        const auto child = addPerson(u"Female"_s);

        QVERIFY(!FamilyEditing::addOtherParent(child, father, addPerson(u"Female"_s), u"Female"_s));
    }

    void testRemoveChildFromFamily() {
        const auto father = addPerson(u"Male"_s);
        const auto mother = addPerson(u"Female"_s);
        const auto child = addPerson(u"Male"_s);
        const auto birth = addEvent(u"Birth"_s);
        link(birth, child, u"Primary"_s);
        link(birth, father, u"Father"_s);
        link(birth, mother, u"Mother"_s);
        const auto baptism = addEvent(u"Baptism"_s);
        link(baptism, child, u"Primary"_s);
        link(baptism, father, u"Father"_s);
        const auto godparent = addPerson(u"Female"_s);
        link(baptism, godparent, u"Witness"_s);
        const auto family = FamilyKey::of(father, mother);

        QVERIFY(FamilyEditing::eventsLeftWithOnlyTheChild(child, family).isEmpty());
        QVERIFY(FamilyEditing::removeChildFromFamily(child, family));

        QVERIFY(childrenOf(family).isEmpty());
        QCOMPARE(roles(birth), QStringList {role(child, u"Primary"_s)});
        QCOMPARE(roles(baptism), expected({role(child, u"Primary"_s), role(godparent, u"Witness"_s)}));
    }

    void testEventsLeftWithOnlyTheChild() {
        const auto father = addPerson(u"Male"_s);
        const auto mother = addPerson(u"Female"_s);
        const auto child = addPerson(u"Male"_s);
        const auto adoption = addEvent(u"Adoption"_s);
        link(adoption, child, u"Primary"_s);
        link(adoption, father, u"AdoptiveParent"_s);
        link(adoption, mother, u"AdoptiveParent"_s);

        QCOMPARE(
            FamilyEditing::eventsLeftWithOnlyTheChild(child, FamilyKey::of(father, mother)),
            QList<IntegerPrimaryKey> {adoption}
        );
    }

    void testUnlinkPartner() {
        const auto person = addPerson(u"Male"_s);
        const auto partner = addPerson(u"Female"_s);
        const auto other = addPerson(u"Female"_s);
        const auto marriage = addEvent(u"Marriage"_s);
        link(marriage, person, u"Primary"_s);
        link(marriage, partner, u"Partner"_s);
        const auto otherMarriage = addEvent(u"Marriage"_s);
        link(otherMarriage, partner, u"Primary"_s);
        link(otherMarriage, other, u"Partner"_s);

        QVERIFY(FamilyEditing::unlinkPartner(FamilyKey::of(person, partner), partner));

        QCOMPARE(roles(marriage), QStringList {role(person, u"Primary"_s)});
        QCOMPARE(roles(otherMarriage), expected({role(partner, u"Primary"_s), role(other, u"Partner"_s)}));
    }
};

QTEST_MAIN(TestFamilyEditing)

#include "family_editing_test.moc"
