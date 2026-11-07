/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <KMultiTabBar>
#include <QPointer>
#include <functional>
#include <optional>
#include <vector>

class QAction;

namespace KDDockWidgets::QtWidgets {
class DockWidget;
}

/**
 * The strip of buttons at the left of the main window, one per list (people, families, sources).
 *
 * A button opens its list as a new tab, or brings the tab to the front if the list is already open. Each button has an
 * action (in the Go menu) that does the same.
 */
class ListSidebar : public KMultiTabBar {
    Q_OBJECT

public:
    using Dock = KDDockWidgets::QtWidgets::DockWidget;
    using DockFactory = std::function<Dock*()>;

    explicit ListSidebar(QWidget* parent);

    /**
     * Add a button with the icon and text of the action.
     *
     * @param createDock Creates the dock of the list and adds it to the window.
     */
    void addList(QAction* action, DockFactory createDock);

    /**
     * Open the list of the action, or bring it to the front if it is already open.
     */
    void showList(const QAction* action);

private:
    struct List {
        const QAction* action;
        DockFactory createDock;
        QPointer<Dock> dock;
    };

    [[nodiscard]] std::optional<std::size_t> indexOf(const QAction* action) const;

    void show(std::size_t index);

    /**
     * The lists, in the order of the buttons. The ID of a button is its index.
     */
    std::vector<List> lists;
};
