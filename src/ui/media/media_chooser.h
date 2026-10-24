/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "ui/reference_chooser.h"

class MediaChooser : public ReferenceChooser {
    Q_OBJECT

public:
    static QVariant selectMedia(QWidget* parent);

protected:
    explicit MediaChooser(QWidget* parent);
};
