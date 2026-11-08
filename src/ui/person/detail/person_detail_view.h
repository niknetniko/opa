/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/person/person_entities.h"
#include "database/schema.h"

#include <QFrame>
#include <functional>
#include <memory>
#include <optional>

class KXMLGUIClient;
class QAbstractItemModel;

namespace Ui {
class PersonDetailView;
}

class PersonDetailView : public QFrame {
    Q_OBJECT

public:
    explicit PersonDetailView(IntegerPrimaryKey id, QWidget* parent);

    [[nodiscard]] bool hasId(IntegerPrimaryKey id) const;

    [[nodiscard]] QString getDisplayName() const;

    [[nodiscard]] IntegerPrimaryKey getId() const;

    /**
     * The client with the actions of the current tab, to merge into the menus of the main window.
     * Nullptr if the current tab has no actions for the main window.
     */
    [[nodiscard]] KXMLGUIClient* activeGuiClient() const;

    ~PersonDetailView() override;

public Q_SLOTS:
    /**
     * Populate the UI with the data from the field.
     */
    void populateName();
    void populateDates() const;

Q_SIGNALS:
    /**
     * Emitted when the UI has been re-populated.
     */
    void nameChanged(IntegerPrimaryKey id);

    /**
     * Emitted when another tab becomes current, so activeGuiClient() may have changed.
     */
    void activeGuiClientChanged(KXMLGUIClient* client);

    /**
     * A relative of the person was activated in the family pane, to be opened.
     */
    void personActivated(IntegerPrimaryKey personId);

private:
    /**
     * Keep the title of a tab up to date when the rows in its model change.
     */
    void
    showCountInTabTitle(QWidget* tab, const QAbstractItemModel* model, const std::function<QString()>& title) const;

    /**
     * Load the name again and show it.
     */
    void reloadName();

    std::unique_ptr<Ui::PersonDetailView> ui;
    std::optional<PersonDisplayEntity> personData;
    IntegerPrimaryKey id;
};
