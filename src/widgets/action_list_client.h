/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

/**
 * A KXMLGUIClient with action lists (`<ActionList>` in its .rc file). KXMLGUI forgets the plugged lists when a client
 * is removed, and drops a list plugged before the client is added, so the main window calls plugActionLists() each
 * time it adds the client.
 */
class ActionListClient {
public:
    virtual ~ActionListClient() = default;

    /**
     * Plugs the current action lists. Does nothing while the client is not added.
     */
    virtual void plugActionLists() = 0;
};
