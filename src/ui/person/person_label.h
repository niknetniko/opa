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

/**
 * The name of a person as stored, for a person known only by their ID; empty if they have no name.
 */
QString personName(IntegerPrimaryKey personId);

/**
 * A person as shown where people with the same name must be told apart, such as in a field of a dialog: "Pieter
 * Peeters [P0007] · 1820–1849 · Gent".
 */
QString personSummary(IntegerPrimaryKey personId);
