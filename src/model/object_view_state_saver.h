/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <KConfigViewStateSaver>

class ObjectViewStateSaver : public KConfigViewStateSaver {
protected:
    QString indexToConfigString(const QModelIndex& index) const override;
    QModelIndex indexFromConfigString(const QAbstractItemModel* model, const QString& key) const override;
};
