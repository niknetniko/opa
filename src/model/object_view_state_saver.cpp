/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "object_view_state_saver.h"

#include "base_object_model.h"

#include <QModelIndex>

QString ObjectViewStateSaver::indexToConfigString(const QModelIndex& index) const {
    return index.data(IDENTIFIER_ROLE).toString();
}

QModelIndex ObjectViewStateSaver::indexFromConfigString(const QAbstractItemModel* model, const QString& key) const {
    const auto matches =
        model->match(model->index(0, 0), IDENTIFIER_ROLE, key, 1, Qt::MatchExactly | Qt::MatchRecursive);
    return matches.value(0);
}
