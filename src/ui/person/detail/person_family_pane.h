/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"
#include "database/schema.h"
#include "widgets/action_list_client.h"

#include <KXMLGUIClient>
#include <QList>
#include <QPointer>
#include <QWidget>
#include <optional>

class QAction;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QMenu;
class QScrollArea;

/**
 * One family of a person, as shown in the family pane: the couple and their children.
 */
struct PersonFamily {
    FamilyKey key;
    /**
     * The place of the person in this family: a child (the family of their parents) or a partner (their own family).
     */
    FamilyPosition personPosition = FamilyPosition::Child;
    QList<PersonFamilyMemberEntity> partners;
    QList<PersonFamilyMemberEntity> children;
    /**
     * The relationship events of the family (marriage, divorce), by date.
     */
    QList<FamilyEventEntity> events;
    /**
     * Only for the family of the parents: the children of the other families of the parents.
     */
    QList<HalfSiblingEntity> halfSiblings;
};

/**
 * A row in a card of the family pane that can be selected: a relative, or a relationship event of the family.
 */
struct PersonFamilyPaneItem {
    enum class Kind { Partner, Child, HalfSibling, RelationshipEvent };

    Kind kind = Kind::Partner;
    /**
     * The family of the card the row is in.
     */
    PersonFamily family;
    /**
     * The relative, for every kind but a relationship event.
     */
    std::optional<PersonFamilyMemberEntity> member;
    /**
     * The event, for a relationship event.
     */
    std::optional<FamilyEventEntity> event;

    /**
     * Whether two items are the same row, also after the pane was rebuilt.
     */
    [[nodiscard]] bool isSameRow(const PersonFamilyPaneItem& other) const;
};

/**
 * The families of a person, next to the tabs of the person view. Every family is a card: the couple on top, the
 * children below. The families of the parents come first (the person among the children), then the families where the
 * person is a partner. A family is a couple, or one parent with the children that have no other known parent (see
 * ai/family_model.md). Clicking a relative asks to open them.
 *
 * A click selects a relative or a relationship event; a right click opens a menu with what can be done with it. While
 * the person is active, the main window merges the actions of the pane into the Edit menu after those of the current
 * tab (see person_family_pane.rc): the actions of the pane, of the family of the selected row, and of the selected row
 * itself.
 *
 * Built from plain widgets, not a view: it is rebuilt when the data changes.
 */
class PersonFamilyPane : public QWidget, public KXMLGUIClient, public ActionListClient {
    Q_OBJECT

public:
    explicit PersonFamilyPane(IntegerPrimaryKey person, QWidget* parent);

    ~PersonFamilyPane() override;

    /**
     * Group the rows of FamilyRepository::findFamiliesOfPerson by family, keeping their order.
     */
    [[nodiscard]] static QList<PersonFamily> groupByFamily(const QList<PersonFamilyMemberEntity>& members);

    /**
     * Load the families again and rebuild the cards.
     */
    void reload();

    /**
     * The selected row, if any.
     */
    [[nodiscard]] std::optional<PersonFamilyPaneItem> selectedItem() const;

    /**
     * Selects a row, as a click does.
     */
    void selectItem(std::optional<PersonFamilyPaneItem> item);

    /**
     * The actions for the family of the selected row, such as adding a child to it.
     */
    [[nodiscard]] QList<QAction*> familyActions() const;

    /**
     * The actions for the selected row, as in its menu.
     */
    [[nodiscard]] QList<QAction*> selectionActions() const;

    void plugActionLists() override;

protected:
    void changeEvent(QEvent* event) override;

Q_SIGNALS:
    /**
     * A relative was clicked, to be opened.
     */
    void personActivated(IntegerPrimaryKey personId);

private:
    /**
     * Reload once after the current event, so a burst of changes rebuilds the cards only once.
     */
    void scheduleReload();

    [[nodiscard]] QWidget* createFamilyCard(const PersonFamily& family, QWidget* parent);

    /**
     * The button in the heading of a card: Change… for the parents, Add Child for an own family.
     */
    [[nodiscard]] QWidget* createHeadingButton(const PersonFamily& family, QWidget* parent);

    /**
     * The columns of the grid in a card.
     */
    enum Column { NameColumn = 0, YearsColumn, LastColumn };

    /**
     * A row for a member in the grid of a card: the name line (with a ⚭ before a second partner), then the years.
     *
     * @param note Shown after the name, such as "adopted" for a child; may be empty.
     */
    void addPersonRow(
        QGridLayout* grid,
        int row,
        const PersonFamilyMemberEntity& member,
        bool partner,
        const QString& note,
        QWidget* parent
    );

    [[nodiscard]] static QLabel* createMarriageSymbol(QWidget* parent);

    /**
     * A relationship event of a family as a sentence: "Married 14 May 1880, Gent".
     */
    [[nodiscard]] static QString relationshipText(const FamilyEventEntity& event);

    /**
     * The name, ID and sex of a member, as in the header of the person view: "Jan Peeters [P0012] ♂".
     */
    [[nodiscard]] QHBoxLayout* createNameLine(const PersonFamilyMemberEntity& member, QWidget* parent);

    /**
     * The name of a member: a link to them, or bold text for the person themselves.
     */
    [[nodiscard]] QLabel* createNameLabel(const PersonFamilyMemberEntity& member, QWidget* parent);

    /**
     * Builds the actions of the selected row and of its family again, and plugs them into the Edit menu.
     */
    void updateSelectionActions();

    /**
     * Shows the selected row in the cards.
     */
    void updateCards() const;

    [[nodiscard]] QAction* createAction(const QString& text, const QString& icon, QObject* owner) const;

    void addParents();
    void addPartner(const QList<IntegerPrimaryKey>& checkedChildren);
    /**
     * Fills the menu of Add Child: a new person, an existing person or an adopted child. Each opens the event editor on
     * the birth or adoption of the child, with the parents of the family added.
     */
    void addChildMenu(QMenu* menu, const FamilyKey& family);
    void addChildOnBirth(IntegerPrimaryKey childId, const FamilyKey& family);
    void addRelationshipEvent(const FamilyKey& couple, const QString& type);
    void editRelationshipEvent(const FamilyEventEntity& event, bool sources);
    void deleteRelationshipEvent(const FamilyEventEntity& event);
    void removeChildFromFamily(const PersonFamilyMemberEntity& child, const FamilyKey& family);
    void unlinkPartner(const PersonFamilyMemberEntity& partner, const FamilyKey& couple);

    IntegerPrimaryKey person;
    QScrollArea* scrollArea = nullptr;
    bool reloadPending = false;

    QAction* addParentsAction = nullptr;
    QAction* addPartnerAction = nullptr;

    QList<PersonFamilyPaneItem> items;
    QList<QPointer<QWidget>> cards;
    std::optional<qsizetype> selected;
    /**
     * Owns the actions of the selected row and its family; replaced when the selection changes.
     */
    QPointer<QObject> selectionOwner;
    QList<QAction*> currentFamilyActions;
    QList<QAction*> currentSelectionActions;
};
