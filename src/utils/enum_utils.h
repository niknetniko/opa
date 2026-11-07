/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <KLazyLocalizedString>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QList>
#include <QMetaEnum>
#include <QString>

/**
 * Check if a string is a valid enum value.
 *
 * @tparam E The enum to use.
 * @param value The value to check.
 * @return True if it is, false otherwise.
 */
template<typename E>
bool isValidEnum(const QString& value) {
    const auto result = QMetaEnum::fromType<E>().keyToValue(value.toLatin1().constData());
    return result >= 0;
}

/**
 * Convert an enum to a string.
 *
 * @tparam E The enum to use.
 * @param value The value of the enum to convert.
 * @return A converted value.
 */
template<typename E>
QString enumToString(const E& value) {
    auto result = QMetaEnum::fromType<E>().valueToKey(static_cast<quint64>(value));
    return QString::fromUtf8(result);
}

/**
 * Convert a string to an enum.
 *
 * @tparam E The enum to use.
 * @param value A valid enum value, see isValidEnum for checking.
 * @return The corresponding enum value.
 */
template<typename E>
E enumFromString(const QString& value) {
    const auto result = QMetaEnum::fromType<E>().keyToValue(value.toLatin1().constData());
    Q_ASSERT(result >= 0);
    return static_cast<E>(result);
}

/**
 * Convert a database value to a display string associated with an enum.
 * If the provided string is not a valid enum, the string is returned as-is.
 *
 * @tparam E The enum to use.
 * @param databaseValue The string to attempt to convert into an enum.
 * @param mapping The mapping of enum values to string values.
 * @return The display string or original value if it was not a valid enum value.
 */
template<typename E>
QString genericToDisplayString(const QString& databaseValue, QHash<E, KLazyLocalizedString> mapping) {
    // Empty values (NULL in the database) and values typed by the user are not one of the known values.
    if (!isValidEnum<E>(databaseValue)) {
        return databaseValue;
    }
    const auto result = enumFromString<E>(databaseValue);
    Q_ASSERT(mapping.contains(result));
    return mapping.value(result).toString();
}

template<typename E>
QString enumsToJsonString(const QList<E>& enums) {
    QJsonArray types;
    for (const auto value: enums) {
        types.append(enumToString(value));
    }

    return QString::fromUtf8(QJsonDocument(types).toJson(QJsonDocument::Compact));
}
