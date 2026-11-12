/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"
#include "database/schema.h"

#include <QDialog>
#include <QList>

class GenealogicalDateEdit;
class KComboBox;
class LocationField;
class PersonField;
class QCheckBox;
class QDialogButtonBox;
class QLabel;

/**
 * Adds a partner to a person: a relationship event between them, such as a Marriage, with its date and place. The
 * partner can also become the other parent of the children of the person who have none yet, so these children join
 * the family of the couple.
 *
 * Nothing is written until the dialog is accepted.
 */
class PartnerAddDialog : public QDialog {
    Q_OBJECT

public:
    /**
     * @param checkedChildren Children without another parent to check from the start, such as when the dialog is
     * opened to fill in the unknown parent of a family. Otherwise, the children born after the date are checked.
     */
    PartnerAddDialog(IntegerPrimaryKey personId, const QList<IntegerPrimaryKey>& checkedChildren, QWidget* parent);

public Q_SLOTS:
    void accept() override;

private:
    struct ChildChoice {
        PersonFamilyMemberEntity child;
        QCheckBox* checkBox = nullptr;
    };

    void updateState() const;
    /**
     * Checks the children born after the date of the relationship event, until the user checks one themselves.
     */
    void checkChildrenAfterDate();
    [[nodiscard]] QString chosenType() const;
    [[nodiscard]] bool save() const;

    IntegerPrimaryKey personId;
    QString personName;

    PersonField* partnerField;
    KComboBox* typeComboBox;
    GenealogicalDateEdit* dateEdit;
    LocationField* locationField;
    /**
     * Only when the person has children without another parent.
     */
    QLabel* childrenIntro = nullptr;
    QList<ChildChoice> children;
    bool childrenChangedByUser = false;
    QDialogButtonBox* buttonBox;
};
