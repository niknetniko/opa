/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "ui/person/detail/person_family_pane.h"

#include "database/data_event_broker.h"
#include "database/database.h"
#include "database/family/family_repository.h"
#include "dates/genealogical_date.h"
#include "gui_client_test_utils.h"
#include "test_utils.h"
#include "ui/person/detail/person_name_tab.h"
#include "widgets/formatted_identifier_delegate.h"

#include <QAction>
#include <QApplication>
#include <QLabel>
#include <QMenu>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestPersonFamilyPane : public QObject {
    Q_OBJECT

    IntegerPrimaryKey addPerson(const QString& givenNames, const QString& surname, const QString& sex) {
        const auto personId = insertQuery(u"INSERT INTO people (root, sex) VALUES (false, '%1')"_s.arg(sex));
        insertQuery(u"INSERT INTO names (person_id, sort, given_names, surname) VALUES (%1, 1, '%2', '%3')"_s
                        .arg(personId)
                        .arg(givenNames, surname));
        return personId;
    }

    static QString inYear(const int year) {
        const auto point =
            *DatePoint::fromParts(DatePoint::EXACT, GenealogicalCalendar::System::GREGORIAN, year, 1, 1, {}, {});
        return GenealogicalDate::create(GenealogicalDate::MOMENT, point, point)->toDatabaseFormat();
    }

    IntegerPrimaryKey addEvent(const QString& type, const int year) {
        QSqlQuery query;
        query.prepare(u"INSERT INTO events (type, date) VALUES (:type, :date)"_s);
        query.bindValue(u":type"_s, type);
        query.bindValue(u":date"_s, inYear(year));
        VERIFY_OR_THROW2(query.exec(), query);
        return query.lastInsertId().toLongLong();
    }

    void link(const IntegerPrimaryKey eventId, const IntegerPrimaryKey personId, const QString& role) {
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, '%3')"_s.arg(eventId)
                        .arg(personId)
                        .arg(role));
    }

    /**
     * Jan, with his parents and a sister, married to Anna in 1880 with a son Karel, and a daughter Rosalie whose
     * mother is not known.
     */
    struct Peeters {
        IntegerPrimaryKey jan;
        IntegerPrimaryKey pieter;
        IntegerPrimaryKey maria;
        IntegerPrimaryKey sophie;
        IntegerPrimaryKey anna;
        IntegerPrimaryKey karel;
        IntegerPrimaryKey rosalie;
    };

    Peeters addPeeters() {
        Peeters p {};
        p.jan = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        p.pieter = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        p.maria = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        p.sophie = addPerson(u"Sophie"_s, u"Peeters"_s, u"Female"_s);
        p.anna = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        p.karel = addPerson(u"Karel"_s, u"Peeters"_s, u"Male"_s);
        p.rosalie = addPerson(u"Rosalie"_s, u"Peeters"_s, u"Female"_s);

        for (const auto& [child, year]: {std::pair {p.jan, 1854}, std::pair {p.sophie, 1851}}) {
            const auto birth = addEvent(u"Birth"_s, year);
            link(birth, child, u"Primary"_s);
            link(birth, p.pieter, u"Father"_s);
            link(birth, p.maria, u"Mother"_s);
        }

        const auto marriage = addEvent(u"Marriage"_s, 1880);
        link(marriage, p.jan, u"Primary"_s);
        link(marriage, p.anna, u"Partner"_s);
        const auto karelBirth = addEvent(u"Birth"_s, 1881);
        link(karelBirth, p.karel, u"Primary"_s);
        link(karelBirth, p.jan, u"Father"_s);
        link(karelBirth, p.anna, u"Mother"_s);

        const auto rosalieBirth = addEvent(u"Birth"_s, 1878);
        link(rosalieBirth, p.rosalie, u"Primary"_s);
        link(rosalieBirth, p.jan, u"Father"_s);

        return p;
    }

    /**
     * A half-sister of Jan: a daughter of Pieter with another, unknown mother.
     */
    IntegerPrimaryKey addHalfSister(const Peeters& p) {
        const auto halfSister = addPerson(u"Leonie"_s, u"Peeters"_s, u"Female"_s);
        const auto birth = addEvent(u"Birth"_s, 1875);
        link(birth, halfSister, u"Primary"_s);
        link(birth, p.pieter, u"Father"_s);
        return halfSister;
    }

    static QStringList labelTexts(const QWidget& widget) {
        QStringList texts;
        for (const auto* label: widget.findChildren<QLabel*>()) {
            texts.append(label->text());
        }
        return texts;
    }

    /**
     * The row of a relative or of a relationship event in the pane, by person or event ID.
     */
    static std::optional<PersonFamilyPaneItem> rowOf(
        const PersonFamilyPaneItem::Kind kind,
        const IntegerPrimaryKey id,
        const FamilyKey& family,
        const FamilyPosition personPosition = FamilyPosition::Partner
    ) {
        PersonFamilyPaneItem item;
        item.kind = kind;
        item.family.key = family;
        item.family.personPosition = personPosition;
        if (kind == PersonFamilyPaneItem::Kind::RelationshipEvent) {
            FamilyEventEntity event;
            event.eventId = id;
            item.event = event;
        } else {
            PersonFamilyMemberEntity member;
            member.personId = id;
            item.member = member;
        }
        return item;
    }

    static QStringList texts(const QList<QAction*>& actions) {
        QStringList result;
        for (const auto* action: actions) {
            result.append(action->isSeparator() ? u"-"_s : action->text());
        }
        return result;
    }

    static QLabel* labelContaining(const QWidget& widget, const QString& text) {
        for (auto* label: widget.findChildren<QLabel*>()) {
            if (label->text().contains(text)) {
                return label;
            }
        }
        return nullptr;
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void testGroupByFamilyKeepsOrderAndSplitsPartnersAndChildren() {
        const auto parents = FamilyKey::of(10, 11);
        const auto own = FamilyKey::of(12);
        const auto member = [&](const FamilyKey& family, IntegerPrimaryKey person, FamilyPosition position) {
            PersonFamilyMemberEntity entity;
            entity.family = family;
            entity.personId = person;
            entity.position = position;
            entity.personPosition = family == parents ? FamilyPosition::Child : FamilyPosition::Partner;
            return entity;
        };

        const auto families = PersonFamilyPane::groupByFamily({
            member(parents, 10, FamilyPosition::Partner),
            member(parents, 11, FamilyPosition::Partner),
            member(parents, 12, FamilyPosition::Child),
            member(own, 12, FamilyPosition::Partner),
            member(own, 13, FamilyPosition::Child),
        });

        QCOMPARE(families.size(), 2);
        QCOMPARE(families[0].key, parents);
        QCOMPARE(families[0].personPosition, FamilyPosition::Child);
        QCOMPARE(families[0].partners.size(), 2);
        QCOMPARE(families[0].children.size(), 1);
        QCOMPARE(families[1].key, own);
        QCOMPARE(families[1].personPosition, FamilyPosition::Partner);
        QCOMPARE(families[1].partners.size(), 1);
        QCOMPARE(families[1].children.first().personId, 13LL);
    }

    void testShowsEveryFamily() {
        const auto p = addPeeters();

        const PersonFamilyPane pane(p.jan, nullptr);
        const auto texts = labelTexts(pane);

        QVERIFY(texts.contains(u"Parents"_s));
        QVERIFY(texts.contains(u"Family with Anna Claeys"_s));
        // Rosalie has no other known parent, so there is no name for the heading of her family.
        QVERIFY(texts.contains(u"Family"_s));
        QVERIFY(labelContaining(pane, u">Pieter Peeters<"_s) != nullptr);
        QVERIFY(labelContaining(pane, u">Anna Claeys<"_s) != nullptr);
        QVERIFY(labelContaining(pane, u">Karel Peeters<"_s) != nullptr);
        QVERIFY(labelContaining(pane, u">Rosalie Peeters<"_s) != nullptr);
        QVERIFY(texts.contains(u"other parent unknown"_s));
        QVERIFY(texts.contains(u"[%1]"_s.arg(format_id(FormattedIdentifierDelegate::PERSON, p.karel))));
    }

    void testMarriageAsASentence() {
        const auto p = addPeeters();

        const PersonFamilyPane pane(p.jan, nullptr);

        // The parents have no marriage event; Jan and Anna do.
        int married = 0;
        for (const auto& text: labelTexts(pane)) {
            if (text.startsWith(u"Married "_s)) {
                ++married;
            }
        }
        QCOMPARE(married, 1);
    }

    void testEveryRelationshipEventAsASentence() {
        const auto p = addPeeters();
        // Jan and Anna divorced and remarried: still one family.
        for (const auto& [type, year]: {std::pair {u"Marriage"_s, 1892}, std::pair {u"Divorce"_s, 1890}}) {
            const auto event = addEvent(type, year);
            link(event, p.anna, u"Primary"_s);
            link(event, p.jan, u"Partner"_s);
        }

        const PersonFamilyPane pane(p.jan, nullptr);

        QStringList sentences;
        for (const auto& text: labelTexts(pane)) {
            if (text.startsWith(u"Married "_s) || text.startsWith(u"Divorced "_s)) {
                sentences.append(text.section(u' ', 0, 0));
            }
        }
        QCOMPARE(sentences, (QStringList {u"Married"_s, u"Divorced"_s, u"Married"_s}));
        int families = 0;
        for (const auto& text: labelTexts(pane)) {
            if (text == u"Family with Anna Claeys"_s) {
                ++families;
            }
        }
        QCOMPARE(families, 1);
    }

    void testMarriageWithoutAKnownPartner() {
        const auto person = addPerson(u"Lone"_s, u"Wolf"_s, u"Unknown"_s);
        link(addEvent(u"Marriage"_s, 1880), person, u"Primary"_s);

        const PersonFamilyPane pane(person, nullptr);
        const auto texts = labelTexts(pane);

        QVERIFY(texts.contains(u"Family"_s));
        QVERIFY(texts.contains(u"partner unknown"_s));
        QVERIFY(labelContaining(pane, u"Married "_s) != nullptr);
    }

    void testSaysHowAChildIsLinked() {
        const auto p = addPeeters();
        // Anna had a son before, whom Jan adopted; and together they adopted a girl.
        const auto frans = addPerson(u"Frans"_s, u"Claeys"_s, u"Male"_s);
        const auto fransBirth = addEvent(u"Birth"_s, 1876);
        link(fransBirth, frans, u"Primary"_s);
        link(fransBirth, p.anna, u"Mother"_s);
        const auto fransAdoption = addEvent(u"Adoption"_s, 1882);
        link(fransAdoption, frans, u"Primary"_s);
        link(fransAdoption, p.jan, u"AdoptiveParent"_s);
        const auto lena = addPerson(u"Lena"_s, u"Peeters"_s, u"Female"_s);
        const auto lenaAdoption = addEvent(u"Adoption"_s, 1885);
        link(lenaAdoption, lena, u"Primary"_s);
        link(lenaAdoption, p.jan, u"AdoptiveParent"_s);
        link(lenaAdoption, p.anna, u"AdoptiveParent"_s);

        const PersonFamilyPane pane(p.jan, nullptr);
        const auto texts = labelTexts(pane);

        QVERIFY(texts.contains(u"adopted by Jan Peeters"_s));
        QVERIFY(texts.contains(u"adopted"_s));
        // Frans is in the family of Jan and Anna, not in a family of his own with Jan.
        int found = 0;
        for (const auto* label: pane.findChildren<QLabel*>()) {
            if (label->text().contains(u">Frans Claeys<"_s)) {
                ++found;
            }
        }
        QCOMPARE(found, 1);
    }

    void testHalfSiblingsInTheCardOfTheParents() {
        const auto p = addPeeters();
        const auto halfSister = addHalfSister(p);

        const PersonFamilyPane pane(p.jan, nullptr);
        const auto texts = labelTexts(pane);

        QVERIFY(texts.contains(u"Half-siblings through Pieter Peeters"_s));
        QVERIFY(labelContaining(pane, u">Leonie Peeters<"_s) != nullptr);
        QVERIFY(texts.contains(u"[%1]"_s.arg(format_id(FormattedIdentifierDelegate::PERSON, halfSister))));
    }

    void testNoHalfSiblingsHeadingWithoutHalfSiblings() {
        const auto p = addPeeters();

        const PersonFamilyPane pane(p.jan, nullptr);

        QCOMPARE(labelContaining(pane, u"Half-siblings"_s), nullptr);
    }

    void testThePersonIsBoldAndNotALink() {
        const auto p = addPeeters();

        const PersonFamilyPane pane(p.jan, nullptr);

        // Jan is among the children of his parents and in the couple of his two families.
        int found = 0;
        for (const auto* label: pane.findChildren<QLabel*>()) {
            if (label->text() == u"Jan Peeters"_s) {
                QVERIFY(label->font().bold());
                ++found;
            }
        }
        QCOMPARE(found, 3);
        QCOMPARE(labelContaining(pane, u">Jan Peeters<"_s), nullptr);
    }

    void testClickingARelativeAsksToOpenThem() {
        const auto p = addPeeters();

        PersonFamilyPane pane(p.jan, nullptr);
        QSignalSpy spy(&pane, &PersonFamilyPane::personActivated);

        auto* anna = labelContaining(pane, u">Anna Claeys<"_s);
        QVERIFY(anna != nullptr);
        Q_EMIT anna->linkActivated(QString::number(p.anna));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toLongLong(), p.anna);
    }

    void testNothingSelectedAtFirst() {
        const auto p = addPeeters();
        const PersonFamilyPane pane(p.jan, nullptr);

        QVERIFY(!pane.selectedItem().has_value());
        QVERIFY(pane.selectionActions().isEmpty());
        QVERIFY(pane.familyActions().isEmpty());
    }

    void testActionsOfAChild() {
        const auto p = addPeeters();
        PersonFamilyPane pane(p.jan, nullptr);
        const auto family = FamilyKey::of(p.jan, p.anna);

        pane.selectItem(rowOf(PersonFamilyPaneItem::Kind::Child, p.karel, family));

        QVERIFY(pane.selectedItem().has_value());
        QCOMPARE(pane.selectedItem()->member->personId, p.karel);
        const auto actions = texts(pane.selectionActions());
        QCOMPARE(actions.size(), 5);
        QCOMPARE(actions[0], u"Go to Karel Peeters"_s);
        QCOMPARE(actions[1], u"-"_s);
        QVERIFY(actions[2].startsWith(u"Edit Birth [E"_s));
        QCOMPARE(actions[3], u"-"_s);
        QCOMPARE(actions[4], u"Remove from This Family…"_s);
        QCOMPARE(texts(pane.familyActions()), QStringList {u"Add Child to Family with Anna Claeys"_s});
        QVERIFY(pane.familyActions().first()->menu() != nullptr);
    }

    void testActionsOfTheOtherPartner() {
        const auto p = addPeeters();
        PersonFamilyPane pane(p.jan, nullptr);

        pane.selectItem(rowOf(PersonFamilyPaneItem::Kind::Partner, p.anna, FamilyKey::of(p.jan, p.anna)));

        const auto actions = texts(pane.selectionActions());
        QCOMPARE(actions.first(), u"Go to Anna Claeys"_s);
        QVERIFY(actions.contains(u"Add Marriage…"_s));
        QVERIFY(actions.contains(u"Add Divorce…"_s));
        QCOMPARE(actions.last(), u"Unlink Anna Claeys…"_s);
    }

    void testActionsOfARelationshipEvent() {
        const auto p = addPeeters();
        PersonFamilyPane pane(p.jan, nullptr);
        const auto family = FamilyKey::of(p.jan, p.anna);
        const auto marriage = FamilyRepository().findRelationshipEventsOfPerson(p.jan).first().eventId;

        pane.selectItem(rowOf(PersonFamilyPaneItem::Kind::RelationshipEvent, marriage, family));

        const auto actions = texts(pane.selectionActions());
        QVERIFY(actions.first().startsWith(u"Edit Marriage [E"_s));
        QCOMPARE(actions[1], u"Sources (0)…"_s);
        QVERIFY(actions.last().startsWith(u"Delete Marriage [E"_s));
    }

    void testActionsInTheFamilyOfTheParents() {
        const auto p = addPeeters();
        PersonFamilyPane pane(p.jan, nullptr);

        pane.selectItem(rowOf(
            PersonFamilyPaneItem::Kind::Partner,
            p.pieter,
            FamilyKey::of(p.pieter, p.maria),
            FamilyPosition::Child
        ));

        QCOMPARE(texts(pane.selectionActions()), QStringList {u"Go to Pieter Peeters"_s});
        QCOMPARE(texts(pane.familyActions()), QStringList {u"Change Parents…"_s});
    }

    void testSelectionSurvivesARebuild() {
        const auto p = addPeeters();
        PersonFamilyPane pane(p.jan, nullptr);
        pane.selectItem(rowOf(PersonFamilyPaneItem::Kind::Child, p.karel, FamilyKey::of(p.jan, p.anna)));

        pane.reload();

        QVERIFY(pane.selectedItem().has_value());
        QCOMPARE(pane.selectedItem()->member->personId, p.karel);
    }

    void testCoupleWithoutMarriageOffersToAddOne() {
        const auto p = addPeeters();
        const auto els = addPerson(u"Els"_s, u"Maes"_s, u"Female"_s);
        const auto frans = addPerson(u"Frans"_s, u"Peeters"_s, u"Male"_s);
        const auto birth = addEvent(u"Birth"_s, 1896);
        link(birth, frans, u"Primary"_s);
        link(birth, p.jan, u"Father"_s);
        link(birth, els, u"Mother"_s);

        const PersonFamilyPane pane(p.jan, nullptr);

        QVERIFY(labelContaining(pane, u"No marriage recorded"_s) != nullptr);
    }

    void testEditMenuHasThePaneActions() {
        const auto p = addPeeters();
        const auto window = createAppWindow();
        PersonFamilyPane pane(p.jan, nullptr);
        window->guiFactory()->addClient(&pane);
        pane.plugActionLists();

        pane.selectItem(rowOf(PersonFamilyPaneItem::Kind::Child, p.karel, FamilyKey::of(p.jan, p.anna)));

        QStringList menuTexts;
        for (const auto* action: windowMenu(*window, u"edit"_s)->actions()) {
            menuTexts.append(action->isSeparator() ? u"-"_s : action->text());
        }
        // The separator before the actions of the pane; a menu does not show a separator at its top.
        QCOMPARE(menuTexts.takeFirst(), u"-"_s);
        QCOMPARE(
            menuTexts.mid(0, 4),
            (QStringList {u"Add Parents…"_s, u"Add Partner…"_s, u"Add Child to Family with Anna Claeys"_s, u"-"_s})
        );
        QCOMPARE(menuTexts[4], u"Go to Karel Peeters"_s);
        QVERIFY(menuTexts.contains(u"Remove from This Family…"_s));
        window->guiFactory()->removeClient(&pane);
    }

    void testEditMenuHasTheTabActionsFirst() {
        const auto p = addPeeters();
        const auto window = createAppWindow();
        PersonNameTab tab(p.jan, nullptr);
        PersonFamilyPane pane(p.jan, nullptr);
        window->guiFactory()->addClient(&tab);
        window->guiFactory()->addClient(&pane);
        pane.plugActionLists();

        const auto names = actionNamesIn(windowMenu(*window, u"edit"_s));
        const auto tabAction = names.indexOf(u"person_names_add"_s);
        const auto paneAction = names.indexOf(u"family_pane_add_parents"_s);
        QVERIFY(tabAction >= 0);
        QVERIFY(paneAction > tabAction);
        QCOMPARE(names[paneAction - 1], u"-"_s);
        QVERIFY(names.indexOf(u"person_add_new"_s) > paneAction);
        window->guiFactory()->removeClient(&pane);
        window->guiFactory()->removeClient(&tab);
    }

    void testClickingARowGivesThePaneTheFocus() {
        const auto p = addPeeters();
        PersonFamilyPane pane(p.jan, nullptr);
        pane.resize(400, 800);
        pane.show();
        QVERIFY(QTest::qWaitForWindowActive(&pane));

        auto* karel = labelContaining(pane, u">Karel Peeters<"_s);
        QVERIFY(karel != nullptr);
        // On the row, but not on the link.
        const auto geometry = karel->geometry();
        QTest::mouseClick(
            karel->parentWidget(),
            Qt::LeftButton,
            {},
            QPoint(geometry.right() - 2, geometry.center().y())
        );

        QVERIFY(pane.isAncestorOf(QApplication::focusWidget()));
        QVERIFY(pane.selectedItem().has_value());
    }

    void testWithoutFamilies() {
        const auto person = addPerson(u"Lone"_s, u"Wolf"_s, u"Unknown"_s);

        const PersonFamilyPane pane(person, nullptr);

        QVERIFY(labelContaining(pane, u"No parents or partners known."_s) != nullptr);
    }

    void testRebuildsWhenAFamilyChanges() {
        const auto p = addPeeters();
        const PersonFamilyPane pane(p.anna, nullptr);
        QVERIFY(!labelTexts(pane).contains(u"Parents"_s));

        // Anna's father becomes known.
        const auto father = addPerson(u"Petrus"_s, u"Claeys"_s, u"Male"_s);
        const auto birth = addEvent(u"Birth"_s, 1858);
        link(birth, p.anna, u"Primary"_s);
        link(birth, father, u"Father"_s);
        DataEventBroker::instance().notifyChanged<Schema::EventRelations>(std::nullopt);

        QTRY_VERIFY(labelContaining(pane, u">Petrus Claeys<"_s) != nullptr);
    }
};

QTEST_MAIN(TestPersonFamilyPane)

#include "person_family_pane_test.moc"
