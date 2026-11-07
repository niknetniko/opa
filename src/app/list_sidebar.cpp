/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "list_sidebar.h"

#include <kddockwidgets/DockWidget.h>

#include <QAction>

ListSidebar::ListSidebar(QWidget* parent) : KMultiTabBar(Left, parent) {
    setStyle(KDEV3ICON);
}

void ListSidebar::addList(QAction* action, DockFactory createDock) {
    const auto index = lists.size();
    lists.push_back({.action = action, .createDock = std::move(createDock), .dock = nullptr});

    const auto id = static_cast<int>(index);
    appendTab(action->icon(), id, action->text());
    connect(action, &QAction::triggered, this, [this, index] { show(index); });
    connect(tab(id), &KMultiTabBarButton::clicked, this, [this, index, id] {
        // The tabs of a KMultiTabBar are checkable, but these buttons open something; they don't stay down.
        setTab(id, false);
        show(index);
    });
}

void ListSidebar::showList(const QAction* action) {
    if (const auto index = indexOf(action)) {
        show(*index);
    }
}

std::optional<std::size_t> ListSidebar::indexOf(const QAction* action) const {
    for (std::size_t index = 0; index < lists.size(); ++index) {
        if (lists[index].action == action) {
            return index;
        }
    }
    return std::nullopt;
}

void ListSidebar::show(const std::size_t index) {
    auto& list = lists[index];
    if (list.dock && list.dock->isOpen()) {
        if (list.dock->isFloating()) {
            list.dock->raise();
            list.dock->activateWindow();
        }
        list.dock->setAsCurrentTab();
        return;
    }

    // A closed dock is only deleted later. Delete it now: the new dock has the same name, and names must be unique.
    delete list.dock.data();
    list.dock = list.createDock();
}
