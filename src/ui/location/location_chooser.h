/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "ui/reference_chooser.h"

class LocationChooser : public ReferenceChooser {
    Q_OBJECT

public:
    static QVariant selectLocation(QWidget* parent);

protected:
    explicit LocationChooser(QWidget* parent);
};
