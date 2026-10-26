/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "hint_label.h"

#include <KColorScheme>
#include <QEvent>
#include <QFontDatabase>

HintLabel::HintLabel(QWidget* parent) : QLabel(parent) {
    setWordWrap(true);
    // Take the width of the field above instead of the narrow width a wrapped label asks for.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setTextFormat(Qt::PlainText);
    setFont(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
    updateColour();
}

void HintLabel::setHint(const QString& text, Kind kind) {
    this->kind = kind;
    setText(text);
    updateColour();
}

void HintLabel::changeEvent(QEvent* event) {
    QLabel::changeEvent(event);
    // A new colour scheme replaces the palette. Setting the same palette again does nothing, so this does not loop.
    if (event->type() == QEvent::PaletteChange) {
        updateColour();
    }
}

void HintLabel::updateColour() {
    const auto role = [this] {
        switch (kind) {
            case Kind::Warning:
                return KColorScheme::NeutralText;
            case Kind::Error:
                return KColorScheme::NegativeText;
            case Kind::Information:
                break;
        }
        return KColorScheme::InactiveText;
    }();
    // Sets the colour for every colour group, so a disabled hint looks disabled too.
    auto palette = this->palette();
    KColorScheme::adjustForeground(palette, role, QPalette::WindowText, KColorScheme::Window);
    setPalette(palette);
}
