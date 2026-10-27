/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "form_spacing.h"

#include <QApplication>
#include <QFormLayout>
#include <QFrame>
#include <QStyle>

void applyFormSpacing(QFormLayout* layout) {
    const auto* widget = layout->parentWidget();
    const auto* style = widget ? widget->style() : QApplication::style();

    const auto spacing = style->pixelMetric(QStyle::PM_LayoutVerticalSpacing, nullptr, widget);
    const auto rowSpacing = qRound(spacing * 1.5);
    layout->setVerticalSpacing(rowSpacing);

    // The line is drawn in the middle of the separator, so the extra height is split evenly above and below it.
    const auto extra = 2 * (2 * spacing - rowSpacing);
    for (int row = 0; row < layout->rowCount(); ++row) {
        const auto* item = layout->itemAt(row, QFormLayout::SpanningRole);
        if (auto* line = item ? qobject_cast<QFrame*>(item->widget()) : nullptr;
            line && line->frameShape() == QFrame::HLine) {
            line->setFixedHeight(line->sizeHint().height() + extra);
        }
    }
}
