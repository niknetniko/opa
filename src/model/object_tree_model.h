/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include "database/schema.h"
#include "object_table_model.h"
#include "utils/overloaded.h"

#include <QVariant>
#include <functional>
#include <ranges>
#include <variant>


/**
 * A virtual row in the table, used as a parent.
 *
 * Note that virtual items are always parents, but cannot
 * be a child. The depth of the virtual items is thus limited to 1.
 */
struct Group {
    /**
     * Display name of the group.
     */
    QVariant name;
    /**
     * Unique identifier for the group.
     */
    QVariant key;

    bool operator==(const Group& other) const {
        return this->key == other.key;
    }
};

/**
 * Reference to the "real" parent of an item.
 */
struct ParentKey {
    IntegerPrimaryKey key;
};

struct TreeNode {
    /**
     * Index of the parent in the tree, or -1 if top-level node.
     */
    qsizetype parentIndex;
    /**
     * Indices of the children in the tree.
     */
    QList<qsizetype> children;
    /**
     * The position in the parent's children array (or in the top level).
     */
    qsizetype rowPosition;
    /**
     * Either:
     * - The index of the item in `items`
     * - The virtual group
     */
    std::variant<qsizetype, Group> content;
};

template<typename T>
class ObjectTreeModel : public BaseObjectModel<T, QAbstractItemModel> {

public:
    /**
     * If the item can be a parent, return the "key" its children should use
     * to refer to it.
     */
    using GetKeyOf = std::function<std::optional<IntegerPrimaryKey>(const T&)>;

    /**
     * Where an item goes in the tree:
     * - No parent: monostate, so root item.
     * - Child of another real item: ParentKey.
     * - Child of a virtual item: Group.
     */
    using Placement = std::variant<std::monostate, ParentKey, Group>;

    /**
     * Get for an item where it should be placed in the tree.
     */
    using GetPlacementOf = std::function<Placement(const T&)>;

    explicit ObjectTreeModel(GetKeyOf keyProvider, GetPlacementOf placementProvider, QObject* parent = nullptr) :
        BaseObjectModel<T, QAbstractItemModel>(parent),
        keyProvider(std::move(keyProvider)),
        placementProvider(std::move(placementProvider)) {
    }

    /**
     * Handles the simple case of every item having a virtual parent.
     * For example, a tree view based on the type of the items.
     *
     * @param grouper Returns the group under which each item resides.
     * @param parent
     */
    explicit ObjectTreeModel(std::function<QVariant(const T&)> grouper, QObject* parent = nullptr) :
        ObjectTreeModel(
            [](const T&) { return std::nullopt; },
            [grouper = std::move(grouper)](const T& t) -> Placement {
                auto group = grouper(t);
                if (!group.isValid()) {
                    return std::monostate {};
                }
                return Group {.name = group, .key = std::move(group)};
            },
            parent
        ) {
    }

    /**
     * Handles the simple case where items can have parents that are other items.
     * In other words, a tree structure.
     *
     * @param parentProvider Provides the ID of the parent for the item.
     * @param parent
     */
    explicit ObjectTreeModel(
        std::function<std::optional<IntegerPrimaryKey>(const T&)> parentProvider,
        QObject* parent = nullptr
    ) :
        ObjectTreeModel(
            [](const T& t) { return t.id; },
            [parentProvider = std::move(parentProvider)](const T& t) -> Placement {
                if (const auto parentId = parentProvider(t)) {
                    return ParentKey {.key = *parentId};
                }

                return std::monostate {};
            },
            parent
        ) {
    }

    [[nodiscard]] QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override {
        if (!this->hasIndex(row, column, parent)) {
            return {};
        }

        if (!parent.isValid()) {
            return this->createIndex(row, column, this->topLevel[row]);
        }

        const auto* parentNode = this->nodeAt(parent);
        if (!parentNode) {
            return {};
        }

        return this->createIndex(row, column, parentNode->children[row]);
    }

    [[nodiscard]] QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid()) {
            return {};
        }

        const auto* childNode = this->nodeAt(child);
        if (!childNode) {
            return {};
        }
        const auto parentIndex = childNode->parentIndex;
        if (parentIndex < 0) {
            return {};
        }

        const auto parentPosition = this->tree[parentIndex].rowPosition;

        return this->createIndex(parentPosition, 0, parentIndex);
    }

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override {
        if (!parent.isValid()) {
            return this->topLevel.size();
        }

        if (parent.column() > 0) {
            // Only column 0 has children.
            return 0;
        }

        const auto* parentNode = this->nodeAt(parent);
        if (!parentNode) {
            return 0;
        }

        return parentNode->children.size();
    }

    [[nodiscard]] int columnCount(const QModelIndex& parent = QModelIndex()) const override {
        Q_UNUSED(parent);
        return this->columns.size();
    }

    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid()) {
            return {};
        }

        const auto* node = this->nodeAt(index);
        if (!node) {
            return {};
        }

        using namespace Qt::StringLiterals;

        // Prefix the keys, so groups and items cannot collide.
        if (const auto* group = std::get_if<Group>(&node->content)) {
            if (role == Qt::DisplayRole && index.column() == 0) {
                return group->name;
            }

            if (role == IDENTIFIER_ROLE && index.column() == 0) {
                return QString(u"g:"_s + group->key.toString());
            }

            return {};
        }

        if (role == IDENTIFIER_ROLE) {
            const auto key = BaseObjectModel<T, QAbstractItemModel>::data(index, role);
            return key.isValid() ? QVariant(u"i:"_s + key.toString()) : QVariant {};
        }

        return BaseObjectModel<T, QAbstractItemModel>::data(index, role);
    }

    [[nodiscard]] const Group* groupAt(const QModelIndex& index) const {
        const auto* node = this->nodeAt(index);
        if (!node) {
            return nullptr;
        }

        return std::get_if<Group>(&node->content);
    }

protected:
    void rebuild() override {
        // Yeet the existing tree.
        this->tree.clear();
        this->topLevel.clear();

        QList<Group> groups;
        // Maps for each parent key the position it has in the items.
        // Thus maps every row that can be a parent.
        QHash<IntegerPrimaryKey, qsizetype> keysToPosition;

        for (const auto& [itemIndex, item]: std::views::enumerate(std::as_const(this->items))) {
            // TODO: decide what to do with duplicate keys.
            const auto parentKey = this->keyProvider(item);
            if (parentKey) {
                keysToPosition[*parentKey] = itemIndex;
            }
        }

        const auto handler = overloaded {
            // Root node.
            [](const std::monostate&) -> qsizetype { return -1; },
            // Row with real parent.
            [&keysToPosition](const ParentKey& parentKey) -> qsizetype {
                return keysToPosition.value(parentKey.key, -1);
            },
            // Row with virtual parent.
            [this, &groups](const Group& group) -> qsizetype {
                auto existing = groups.indexOf(group);
                if (existing == -1) {
                    groups.push_back(group);
                    return this->items.size() + groups.size() - 1;
                }

                return this->items.size() + existing;
            },
        };

        for (const auto& [itemIndex, item]: std::views::enumerate(std::as_const(this->items))) {
            const auto placement = this->placementProvider(item);

            auto parentIndex = std::visit(handler, placement);

            // Missing parent stays -1; an item that is its own parent becomes a root.
            if (parentIndex == itemIndex) {
                parentIndex = -1;
            }

            Q_ASSERT(this->tree.size() == itemIndex);
            this->tree.push_back({
                .parentIndex = parentIndex,
                .children = {},
                .rowPosition = -1,
                .content = itemIndex,
            });
        }

        // Add the virtual groups.
        for (const auto& group: std::as_const(groups)) {
            this->tree.push_back({
                .parentIndex = -1,
                .children = {},
                .rowPosition = -1,
                .content = group,
            });
        }

        // Add the children.
        for (auto [i, node]: std::views::enumerate(this->tree)) {
            if (node.parentIndex != -1) {
                auto& parentChildren = this->tree[node.parentIndex].children;
                node.rowPosition = parentChildren.size();
                parentChildren.push_back(i);
            } else {
                node.rowPosition = this->topLevel.size();
                this->topLevel.push_back(i);
            }
        }
    }

    [[nodiscard]] std::optional<qsizetype> itemIndex(const QModelIndex& index) const override {
        if (!index.isValid()) {
            return std::nullopt;
        }

        const auto* node = this->nodeAt(index);
        if (!node) {
            return std::nullopt;
        }

        if (const auto* result = std::get_if<qsizetype>(&node->content)) {
            return *result;
        }

        return std::nullopt;
    }

private:
    GetKeyOf keyProvider;
    GetPlacementOf placementProvider;

    QList<TreeNode> tree;
    QList<qsizetype> topLevel;

    [[nodiscard]] const TreeNode* nodeAt(const QModelIndex& index) const {
        if (!index.isValid() || static_cast<qsizetype>(index.internalId()) >= this->tree.size()) {
            return nullptr;
        }

        return &this->tree[index.internalId()];
    }
};
