/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

/**
 * Configure KDDockWidgets to look like a KDE application: tabs with close buttons instead of a title bar per dock,
 * and icons from the current style instead of the icons bundled with KDDockWidgets.
 *
 * Call after initFrontend() and before creating any dock widgets.
 */
void configureDockStyle();
