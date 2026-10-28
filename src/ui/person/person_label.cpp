/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_label.h"

#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>

QString personLabel(IntegerPrimaryKey personId, const QString& name) {
    const auto id = format_id(FormattedIdentifierDelegate::PERSON, personId);
    if (name.isEmpty()) {
        return id;
    }
    return i18nc("@item %1 is the name of a person, %2 their ID", "%1 [%2]", name, id);
}
