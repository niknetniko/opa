/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <KConfig>
#include <KConfigViewStateSaver>
#include <KViewStateMaintainer>
#include <memory>

class ObjectViewStateSaver : public KConfigViewStateSaver {
protected:
    QString indexToConfigString(const QModelIndex& index) const override;
    QModelIndex indexFromConfigString(const QAbstractItemModel* model, const QString& key) const override;
};

/**
 * Keeps the expansion, selection, current item and scroll position of a view when its model is reset,
 * for example when an ObjectTreeModel or ObjectTableModel reloads.
 *
 * The state is kept in memory, so it is not kept between sessions.
 */
class ObjectViewStateMaintainer : public KViewStateMaintainer<ObjectViewStateSaver> {
public:
    /**
     * Start keeping the state of the view. Call after setting the model of the view.
     */
    explicit ObjectViewStateMaintainer(QAbstractItemView* view);

    void restoreState() override;

    /**
     * True while the state is being restored after a reset.
     * Use it to ignore the selection changes caused by restoring the selection.
     */
    [[nodiscard]] bool isRestoring() const;

private:
    ObjectViewStateMaintainer(std::unique_ptr<KConfig> config, QAbstractItemView* view);

    std::unique_ptr<KConfig> config;
    bool restoring = false;
};
