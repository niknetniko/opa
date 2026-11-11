/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"
#include "database/schema.h"

#include <QList>
#include <QWidget>

class QGridLayout;
class QHBoxLayout;
class QLabel;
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
 * The families of a person, next to the tabs of the person view. Every family is a card: the couple on top, the
 * children below. The families of the parents come first (the person among the children), then the families where the
 * person is a partner. A family is a couple, or one parent with the children that have no other known parent (see
 * ai/family_model.md). Clicking a relative asks to open them.
 *
 * Built from plain widgets, not a view: it is rebuilt when the data changes.
 */
class PersonFamilyPane : public QWidget {
    Q_OBJECT

public:
    explicit PersonFamilyPane(IntegerPrimaryKey person, QWidget* parent);

    /**
     * Group the rows of FamilyRepository::findFamiliesOfPerson by family, keeping their order.
     */
    [[nodiscard]] static QList<PersonFamily> groupByFamily(const QList<PersonFamilyMemberEntity>& members);

    /**
     * Load the families again and rebuild the cards.
     */
    void reload();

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

    IntegerPrimaryKey person;
    QScrollArea* scrollArea = nullptr;
    bool reloadPending = false;
};
