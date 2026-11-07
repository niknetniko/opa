/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <KActionCollection>
#include <KXMLGUIFactory>
#include <KXmlGuiWindow>
#include <QMenu>
#include <memory>

using namespace Qt::Literals::StringLiterals;

/**
 * A window with the menus of opaui.rc, to merge tabs into.
 *
 * KXMLGUI drops a menu without actions, so the window gets the actions of opaui.rc that the tabs merge next to.
 */
inline std::unique_ptr<KXmlGuiWindow> createAppWindow() {
    auto window = std::make_unique<KXmlGuiWindow>();
    for (const auto& name: {u"show_sidebar"_s, u"person_add_new"_s}) {
        window->actionCollection()->addAction(name)->setText(name);
    }
    window->createGUI(u":/kxmlgui5/opa/opaui.rc"_s);
    return window;
}

/**
 * The menu of the window with the name from the .rc file, e.g. "edit".
 */
inline QMenu* windowMenu(KXmlGuiWindow& window, const QString& name) {
    return qobject_cast<QMenu*>(window.guiFactory()->container(name, &window));
}

/**
 * The names of the actions in the menu, in order, with "-" for a separator. Action collections use the name of an
 * action as its object name.
 */
inline QStringList actionNamesIn(const QMenu* menu) {
    QStringList names;
    for (const auto* action: menu->actions()) {
        names.append(action->isSeparator() ? u"-"_s : action->objectName());
    }
    return names;
}
