/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once
#include "database/event/event_entities.h"
#include "database/family/family_entities.h"
#include "database/schema.h"

#include <QDialog>
#include <optional>

class QAction;
class QLineEdit;

namespace Ui {
class NewFamilyEditorForm;
}

/**
 * Adds parents to a person: they get a parent role on the birth of the person. Nothing else is needed to put the
 * person in the family of the couple, since families follow from the events (see ai/family_model.md). Optionally a
 * relationship event between the parents is added.
 *
 * Nothing is written until the dialog is accepted. People created with "New…" are saved by their own dialog.
 */
class FamilyCreateDialog : public QDialog {
    Q_OBJECT

public:
    explicit FamilyCreateDialog(IntegerPrimaryKey personId, QWidget* parent);
    ~FamilyCreateDialog() override;

public Q_SLOTS:
    void accept() override;

private:
    Ui::NewFamilyEditorForm* form;

    IntegerPrimaryKey childId;
    QString childName;
    /**
     * The birth of the child: loaded from the database, or default-built (with id -1) if the child has none yet.
     */
    EventEntity birth;

    std::optional<IntegerPrimaryKey> fatherId;
    std::optional<IntegerPrimaryKey> motherId;

    /**
     * The choices in the relationship combo box, in the same order: the type of a new relationship event between the
     * parents, or empty for none.
     */
    QStringList relationshipChoices;
    /**
     * The family the child joins: that of the chosen couple, or the single-parent family of the one chosen parent.
     * Its other children, and its relationship events.
     */
    QList<PersonFamilyMemberEntity> siblings;
    QList<FamilyEventEntity> familyEvents;
    /**
     * The person the partner message suggests, and whether as father (or else as mother).
     */
    std::optional<IntegerPrimaryKey> suggestedPartner;
    bool suggestAsFather = false;

    void setupParentRow(QLineEdit* edit, std::optional<IntegerPrimaryKey>& parent);
    void setParent(std::optional<IntegerPrimaryKey>& parent, QLineEdit* edit, IntegerPrimaryKey personId);
    /**
     * Warns when the birth already has parents: the chosen people are added next to them.
     */
    void showExistingParents();
    void updateBirthDetails();

    /**
     * Updates everything that depends on the chosen parents: the family they form, the relationship choices, the
     * siblings, the partner suggestion and the OK button.
     */
    void updateCouple();
    void updatePartnerMessage();
    void updateRelationshipDetails();

    /**
     * The writes of accept(), run inside a database transaction.
     */
    [[nodiscard]] bool saveParents() const;
};
