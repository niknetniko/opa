/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "genealogical_date.h"

#include <QString>
#include <QVariant>


template<typename T>
auto localizedDate(QString T::* field) {
    return [field](const T& item) -> QVariant {
        const auto text = GenealogicalDate::fromDatabaseRepresentation(item.*field).toLocalizedText();
        return text.isNull() ? QVariant() : QVariant(text);
    };
}

template<typename T>
auto localizedDate() {
    return localizedDate<T>(&T::date);
}
