/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include "database/schema.h"

#include <KLazyLocalizedString>
#include <QAbstractProxyModel>
#include <QMetaEnum>
#include <QStandardItem>
#include <QStandardItemModel>


/**
 * Find the first source model of a specific type.
 * This function supports nested proxy models.
 *
 * @tparam T The type to search for.
 * @param model The proxy model to find the source for.
 * @return The model pointer or nullptr if there is none.
 */
template<class T>
const T* findSourceModelOfType(const QAbstractItemModel* model) {
    // A special case: if this is the model we search, just return it.
    const T* secondCast = qobject_cast<const T*>(model);
    if (secondCast != nullptr) {
        return secondCast;
    }

    // Else, start going down the path.
    const QAbstractItemModel* potentialModel = model;
    const QAbstractProxyModel* proxyModel = nullptr;
    while ((proxyModel = qobject_cast<const QAbstractProxyModel*>(potentialModel)) != nullptr) {
        potentialModel = proxyModel->sourceModel();
        // If this is the type we search, stop now.
        secondCast = qobject_cast<const T*>(potentialModel);
        if (secondCast != nullptr) {
            return secondCast;
        }
    }

    // We have not found anything.
    return nullptr;
}

/**
 * Convert indices to source models until there are no more proxy models.
 *
 * This will use the model attached to the given index.
 *
 * @param index The index to convert to a source.
 *
 * @return The converted model index.
 */
inline QModelIndex mapToSourceModel(const QModelIndex& index) {
    const auto* model = qobject_cast<const QAbstractProxyModel*>(index.model());
    if (model == nullptr) {
        // There is no proxy model in the index.
        return index;
    }

    QModelIndex converted = model->mapToSource(index);
    while ((model = qobject_cast<const QAbstractProxyModel*>(model->sourceModel())) != nullptr) {
        converted = model->mapToSource(converted);
    }

    // We have not found anything.
    return converted;
}

template<typename E>
QAbstractItemModel* getEnumModel(QObject* parent, const std::function<QString(QString)>& toDisplayText) {
    auto* model = new QStandardItemModel(parent);
    const auto metaEnum = QMetaEnum::fromType<E>();
    for (auto i = 0; i < metaEnum.keyCount(); ++i) {
        const auto value = metaEnum.value(i);
        const auto displayText = toDisplayText(QString::fromLatin1(metaEnum.key(i)));

        auto* item = new QStandardItem(displayText);
        item->setData(value, Qt::UserRole);
        model->appendRow(item);
    }
    return model;
}

/**
 * Get the database ID of a built-in type value.
 *
 * @tparam E The type.
 * @param model The model for the types.
 * @param eventType The actual type.
 * @param enumMapping Mapping of the enum to database strings.
 * @param typeColumn The column containing the type.
 * @param idColumn The column containing the ID.
 * @return
 */
template<typename E>
IntegerPrimaryKey getTypeId(
    QAbstractItemModel* model,
    E eventType,
    QHash<E, KLazyLocalizedString> enumMapping,
    int typeColumn,
    int idColumn
) {
    auto databaseValue = QString::fromLatin1(enumMapping[eventType].untranslatedText());
    auto defaultEventRoleIndex = model->match(model->index(0, typeColumn), Qt::DisplayRole, databaseValue).constFirst();
    Q_ASSERT(defaultEventRoleIndex.isValid());

    auto idVariant = model->index(defaultEventRoleIndex.row(), idColumn).data();
    Q_ASSERT(idVariant.isValid());
    return idVariant.toLongLong();
}

void debugPrintModel(const QAbstractItemModel* model, const QModelIndex& parent = QModelIndex(), int level = 0);

/**
 * Return true if a variant is "practically" invalid, meaning it is null, invalid or the empty string.
 */
bool isInvalid(const QVariant& variant);

/**
 * Get the item from an index. This will go through the proxy models to get
 * the object of the original. So it only works with object models.
 */
template<typename Model>
auto itemFromIndex(const QModelIndex& index) -> decltype(std::declval<const Model&>().itemAt(index)) {
    const auto source = mapToSourceModel(index);

    if (const auto* model = qobject_cast<const Model*>(source.model())) {
        return model->itemAt(source);
    }

    return nullptr;
}
