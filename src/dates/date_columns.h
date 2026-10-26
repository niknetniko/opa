/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "date_formatter.h"
#include "genealogical_date.h"

#include <QString>
#include <QVariant>


template<typename T>
auto localizedDate(QString T::* field) {
    return [field](const T& item) -> QVariant {
        const auto text = formatDate(GenealogicalDate::fromDatabase(item.*field));
        return text.isEmpty() ? QVariant() : QVariant(text);
    };
}

template<typename T>
auto localizedDate() {
    return localizedDate<T>(&T::date);
}
