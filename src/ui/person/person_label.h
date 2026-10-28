/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

#include <QString>

/**
 * A person as shown in titles and lists: "Jan Peeters [P0012]", or only the ID for a person without a name.
 */
QString personLabel(IntegerPrimaryKey personId, const QString& name);
