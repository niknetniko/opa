/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/data_event_broker.h"

#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <functional>
#include <optional>

enum ObjectModelRoles {
    /**
     * Role for a unique identifier for the row, within this model.
     */
    IdentifierRole = Qt::UserRole + 1,
    /**
     * Get the value (as a string or other sortable value) to sort the row on.
     */
    SortRole,
};

/**
 * Base class for shared logic between Qt models that work on a "dataclass", meaning T.
 *
 * @tparam T The dataclass type this model works on.
 * @tparam QtModel The actual model type this class is derived from.
 */
template<typename T, typename QtModel>
class BaseObjectModel : public QtModel {
public:
    using Extractor = std::function<QVariant(const T&)>;
    using KeyExtractor = std::function<QVariant(const T&)>;
    using Setter = std::function<bool(T&, const QVariant&)>;

    struct ColumnDef {
        QString header;
        QMap<int, Extractor> extractors;
        Setter setter;
    };

    explicit BaseObjectModel(QObject* parent = nullptr) : QtModel(parent) {
        if constexpr (requires(const T& item) { item.id; }) {
            keyExtractor = [](const T& item) { return QVariant::fromValue(item.id); };
        }
    }

    /**
     * Set the extractor for the unique key of an item, returned for IdentifierRole.
     * By default, the `id` field is used if T has one.
     */
    void setKeyExtractor(KeyExtractor extractor) {
        keyExtractor = std::move(extractor);
    }

    void addColumn(const QString& header, Extractor extractor) {
        Q_ASSERT(items.isEmpty());
        columns.append({header, {{Qt::DisplayRole, std::move(extractor)}}, nullptr});
    }

    template<typename FieldType>
    void addColumn(const QString& header, FieldType T::* field) {
        this->addColumn(header, [field](const T& item) { return toVariant(item.*field); });
    }

    void setColumn(int index, const QString& header, Extractor extractor) {
        this->setColumn(index, header, std::move(extractor), nullptr);
    }

    template<typename FieldType>
    void setColumn(int index, const QString& header, FieldType T::* field) {
        this->setColumn(index, header, field, nullptr);
    }

    void setColumn(const int index, const QString& header, Extractor extractor, Setter setter) {
        this->putColumn(
            index,
            {.header = header, .extractors = {{Qt::DisplayRole, std::move(extractor)}}, .setter = std::move(setter)}
        );
    }

    template<typename FieldType>
    void setColumn(int index, const QString& header, FieldType T::* field, Setter setter) {
        this->setColumn(index, header, [field](const T& item) { return toVariant(item.*field); }, std::move(setter));
    }

    void setExtractorFor(int index, int role, Extractor extractor) {
        Q_ASSERT(items.isEmpty());
        Q_ASSERT(index >= 0 && index < columns.size());

        columns[index].extractors[role] = std::move(extractor);
    }

    template<typename FieldType>
    void setExtractorFor(int index, int role, FieldType T::* field) {
        this->setExtractorFor(index, role, [field](const T& item) { return toVariant(item.*field); });
    }

    [[nodiscard]] const QList<T>& getItems() const {
        return items;
    }

    void setItems(const QList<T>& itemsParam) {
        this->beginResetModel();
        items = itemsParam;
        this->rebuild();
        this->endResetModel();
    }

    [[nodiscard]] QVariant
    headerData(int section, const Qt::Orientation orientation, const int role = Qt::DisplayRole) const override {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal || section < 0 || section >= columns.size()) {
            return {};
        }

        return columns[section].header;
    }

    [[nodiscard]] virtual QVariant data(const QModelIndex& index, const int role = Qt::DisplayRole) const override {
        const auto itemIndex = this->itemIndex(index);
        if (!itemIndex) {
            return {};
        }

        if (role == IdentifierRole) {
            if (index.column() == 0 && keyExtractor) {
                return keyExtractor(this->items[*itemIndex]);
            }

            return {};
        }

        if (index.column() >= this->columns.size()) {
            return {};
        }

        const auto& extractors = this->columns[index.column()].extractors;
        auto extractor = extractors.value(role);

        if (!extractor && (role == Qt::EditRole || role == SortRole)) {
            extractor = extractors.value(Qt::DisplayRole);
        }

        if (!extractor) {
            return {};
        }

        return extractor(this->items[*itemIndex]);
    }

    bool setData(const QModelIndex& index, const QVariant& value, const int role = Qt::EditRole) override {
        if (role != Qt::EditRole) {
            return false;
        }

        const auto itemIndex = this->itemIndex(index);
        if (!itemIndex) {
            return false;
        }

        const auto& setter = columns[index.column()].setter;
        if (!setter) {
            return false;
        }

        if (T& item = items[*itemIndex]; setter(item, value)) {
            Q_EMIT this->dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole});
            return true;
        }

        return false;
    }


    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override {
        Qt::ItemFlags defaultFlags = QtModel::flags(index);

        if (const auto itemIndex = this->itemIndex(index);
            itemIndex && index.column() < columns.size() && columns[index.column()].setter != nullptr) {
            return defaultFlags | Qt::ItemIsEditable;
        }

        return defaultFlags;
    }

    [[nodiscard]] const T* itemAt(const QModelIndex& index) const {
        if (!index.isValid()) {
            return nullptr;
        }

        const auto itemIndex = this->itemIndex(index);
        if (!itemIndex) {
            return nullptr;
        }

        return &items[*itemIndex];
    }

    void reload() {
        if (loader) {
            this->setItems(loader());
        }
    }

    /**
     * Hooks the model up to the repository.
     * It sets up the listeners to the tables, and immediately loads the data.
     *
     * Call at most once, after you define the columns.
     */
    template<typename... Tables>
    void loadAndWatch(std::function<QList<T>()> loader) {
        Q_ASSERT(!this->loader);
        this->loader = std::move(loader);
        static_assert(sizeof...(Tables) > 0, "You must watch at least one table");
        (connectToTable<Tables>(this, [this] { reload(); }), ...);
        reload();
    }

    /**
     * Allow passing the method to call directly.
     * See the other setLoader for more details.
     *
     *  setLoader<Schema::Events>(&EventRepository::findAllEvents);
     */
    template<typename... Tables, typename Repository>
    void loadAndWatch(QList<T> (Repository::*method)() const) {
        loadAndWatch<Tables...>([method] { return (Repository().*method)(); });
    }

protected:
    QList<T> items;
    QList<ColumnDef> columns;
    KeyExtractor keyExtractor;

    [[nodiscard]] virtual std::optional<qsizetype> itemIndex(const QModelIndex& index) const = 0;

    virtual void rebuild() {
    }

private:
    std::function<QList<T>()> loader;

    void putColumn(int index, ColumnDef def) {
        Q_ASSERT(items.isEmpty());

        if (columns.size() <= index) {
            columns.resize(index + 1);
        }

        columns[index] = std::move(def);
    }

    template<typename V>
    static QVariant toVariant(const V& value) {
        // std::optional
        if constexpr (requires {
                          value.has_value();
                          *value;
                      }) {
            return value ? QVariant::fromValue(*value) : QVariant {};
        } else {
            return QVariant::fromValue(value);
        }
    }
};
