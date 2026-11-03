/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "object_view_state_saver.h"

#include "base_object_model.h"

#include <QAbstractItemView>
#include <QModelIndex>
#include <QScopedValueRollback>

QString ObjectViewStateSaver::indexToConfigString(const QModelIndex& index) const {
    return index.data(IDENTIFIER_ROLE).toString();
}

QModelIndex ObjectViewStateSaver::indexFromConfigString(const QAbstractItemModel* model, const QString& key) const {
    const auto matches =
        model->match(model->index(0, 0), IDENTIFIER_ROLE, key, 1, Qt::MatchExactly | Qt::MatchRecursive);
    return matches.value(0);
}

ObjectViewStateMaintainer::ObjectViewStateMaintainer(QAbstractItemView* view) :
    // An empty file name with SimpleConfig gives a config that is never written to disk.
    ObjectViewStateMaintainer(std::make_unique<KConfig>(QString(), KConfig::SimpleConfig), view) {
}

ObjectViewStateMaintainer::ObjectViewStateMaintainer(std::unique_ptr<KConfig> config, QAbstractItemView* view) :
    KViewStateMaintainer(config->group(QStringLiteral("View")), view),
    config(std::move(config)) {
    setView(view);
    // The saver gets the selection model from the maintainer, which setView does not set.
    setSelectionModel(view->selectionModel());
}

void ObjectViewStateMaintainer::restoreState() {
    QScopedValueRollback guard(restoring, true);
    KViewStateMaintainer::restoreState();
}

bool ObjectViewStateMaintainer::isRestoring() const {
    return restoring;
}
