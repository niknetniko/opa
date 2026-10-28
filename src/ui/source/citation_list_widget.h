/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"
#include "database/source/source_entities.h"
#include "model/object_table_model.h"
#include "utils/pending_list.h"

#include <QWidget>
#include <functional>

class QTableView;
class QPushButton;

class CitationListWidget : public QWidget {
    Q_OBJECT

public:
    using LoadFn = std::function<QList<SourceEntity>()>;
    using AddFn = std::function<void(IntegerPrimaryKey sourceId)>;
    using RemoveFn = std::function<void(IntegerPrimaryKey sourceId)>;

    explicit CitationListWidget(LoadFn load, AddFn add, RemoveFn remove, QWidget* parent = nullptr);

    void reload();

    [[nodiscard]] qsizetype count() const;

Q_SIGNALS:
    void reloaded();

private:
    LoadFn loadFn;
    AddFn addFn;
    RemoveFn removeFn;

    QTableView* tableView;
    ObjectTableModel<SourceEntity>* model;
    QPushButton* citeButton;
    QPushButton* newButton;
    QPushButton* openButton;
    QPushButton* removeButton;

    void onCite();
    void onNew();
    void onOpen();
    void onRemove();
    void updateButtons() const;
    [[nodiscard]] const SourceEntity* selectedSource() const;
};

/**
 * Adds a source to pending citations, unless it is already cited.
 */
void addPendingCitation(PendingList<SourceEntity>& citations, IntegerPrimaryKey sourceId);

void removePendingCitation(PendingList<SourceEntity>& citations, IntegerPrimaryKey sourceId);
