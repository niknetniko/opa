/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "dock_style.h"

#include <kddockwidgets/Config.h>
#include <kddockwidgets/qtwidgets/ViewFactory.h>

#include <QIcon>

using namespace Qt::Literals::StringLiterals;

namespace {

/**
 * Use icons from the icon theme instead of the icons bundled with KDDockWidgets.
 */
class ThemeIconViewFactory : public KDDockWidgets::QtWidgets::ViewFactory {
public:
    [[nodiscard]] QIcon iconForButtonType(KDDockWidgets::TitleBarButtonType type, qreal dpr) const override {
        using enum KDDockWidgets::TitleBarButtonType;
        switch (type) {
            case Close:
                return QIcon::fromTheme(u"tab-close"_s);
            case Float:
            case Normal:
                return QIcon::fromTheme(u"tab-detach"_s);
            case Maximize:
                return QIcon::fromTheme(u"window-maximize"_s);
            case Minimize:
                return QIcon::fromTheme(u"window-minimize"_s);
            case AutoHide:
                return QIcon::fromTheme(u"window-pin"_s);
            case UnautoHide:
                return QIcon::fromTheme(u"window-unpin"_s);
            default:
                return ViewFactory::iconForButtonType(type, dpr);
        }
    }
};

}

void configureDockStyle() {
    using KDDockWidgets::Config;
    auto& config = Config::self();
    config.setFlags(
        Config::Flag_HideTitleBarWhenTabsVisible | Config::Flag_AlwaysShowTabs | Config::Flag_TabsHaveCloseButton |
        Config::Flag_AllowReorderTabs | Config::Flag_ShowButtonsOnTabBarIfTitleBarHidden | Config::Flag_NativeTitleBar |
        Config::Flag_DontUseUtilityFloatingWindows
    );
    // KDDockWidgets takes ownership of the factory.
    config.setViewFactory(new ThemeIconViewFactory);
}
