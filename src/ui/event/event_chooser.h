/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include "ui/reference_chooser.h"

class QComboBox;

struct ExistingEventSelection {
    QVariant eventId;
    QString role;

    [[nodiscard]] bool isValid() const;
};

QDebug operator<<(QDebug dbg, const ExistingEventSelection& selection);

class EventChooser : public ReferenceChooser {
    Q_OBJECT

public:
    static ExistingEventSelection selectEventAndRole(QWidget* parent);

public Q_SLOTS:
    void accept() override;

protected:
    explicit EventChooser(QWidget* parent);

private:
    QVariant selectedRole;
    QComboBox* eventRoleComboBox = nullptr;
};
