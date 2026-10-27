/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QList>
#include <QtAssert>
#include <algorithm>
#include <functional>
#include <optional>

/**
 * A list of records that is edited in a dialog and only saved when the dialog is accepted.
 *
 * Starts from the records loaded from the database. Rows can be added, changed and removed; commit() then saves the
 * difference with what was loaded. Rows are identified by a key that is local to this list, since new rows do not have
 * a database ID yet.
 *
 * The list does not check for duplicates.
 */
template<typename T>
class PendingList {
public:
    using Key = qsizetype;

    explicit PendingList(QList<T> initial = {}) {
        for (auto& item: initial) {
            rows.append({.key = nextKey++, .current = item, .original = std::move(item)});
        }
    }

    /**
     * The current records: the loaded ones in their order, then the added ones. Removed records are left out.
     */
    [[nodiscard]] QList<T> items() const {
        QList<T> result;
        for (const auto& row: rows) {
            if (!row.removed) {
                result.append(row.current);
            }
        }
        return result;
    }

    /**
     * The keys of items(), in the same order.
     */
    [[nodiscard]] QList<Key> keys() const {
        QList<Key> result;
        for (const auto& row: rows) {
            if (!row.removed) {
                result.append(row.key);
            }
        }
        return result;
    }

    /**
     * The key of the first current record that matches the predicate.
     */
    template<typename Predicate>
    [[nodiscard]] std::optional<Key> findKey(Predicate predicate) const {
        for (const auto& row: rows) {
            if (!row.removed && predicate(row.current)) {
                return row.key;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] const T* find(const Key key) const {
        const auto* row = findRow(key);
        return row ? &row->current : nullptr;
    }

    Key add(T item) {
        rows.append({.key = nextKey, .current = std::move(item), .original = std::nullopt});
        return nextKey++;
    }

    /**
     * Replaces the record of a row. Returns false if there is no such row.
     */
    bool update(const Key key, T item) {
        auto* row = findRow(key);
        if (!row) {
            return false;
        }
        row->current = std::move(item);
        row->changed = row->original.has_value();
        return true;
    }

    /**
     * Removes a row. An added row is dropped, a loaded row is removed from the database on commit.
     * Returns false if there is no such row.
     */
    bool remove(Key key) {
        auto* row = findRow(key);
        if (!row) {
            return false;
        }
        if (row->original) {
            row->removed = true;
        } else {
            rows.removeIf([key](const Row& r) { return r.key == key; });
        }
        return true;
    }

    /**
     * Whether commit() has anything to save.
     */
    [[nodiscard]] bool hasChanges() const {
        return std::ranges::any_of(rows, [](const Row& row) {
            return row.removed || row.changed || !row.original;
        });
    }

    /**
     * Saves the changes: first the removals (with the loaded record), then the changed records, then the added ones.
     * Removing first means a removed record can be added again without violating a unique constraint.
     *
     * The insert function gets the record by reference, so it can store the new ID in it.
     *
     * Stops at the first function that returns false and returns false, so the caller can roll back. The list itself
     * is not reset: after a rollback, commit() can be called again.
     */
    [[nodiscard]] bool commit(
        const std::function<bool(T&)>& insert,
        const std::function<bool(const T&)>& update,
        const std::function<bool(const T&)>& remove
    ) {
        for (const auto& row: rows) {
            if (row.removed && !remove(*row.original)) {
                return false;
            }
        }
        for (const auto& row: rows) {
            if (!row.removed && row.changed && !update(row.current)) {
                return false;
            }
        }
        for (auto& row: rows) {
            if (!row.original && !insert(row.current)) {
                return false;
            }
        }
        return true;
    }

    /**
     * Saves the changes of a list whose records are never changed, only added and removed, such as links.
     */
    [[nodiscard]] bool commit(const std::function<bool(T&)>& insert, const std::function<bool(const T&)>& remove) {
        return commit(
            insert,
            [](const T&) {
                Q_ASSERT_X(false, "PendingList::commit", "a record was changed, but there is no update function");
                return false;
            },
            remove
        );
    }

private:
    struct Row {
        Key key;
        T current;
        std::optional<T> original;
        bool changed = false;
        bool removed = false;
    };

    [[nodiscard]] Row* findRow(Key key) {
        auto it = std::ranges::find_if(rows, [key](const Row& row) { return row.key == key && !row.removed; });
        return it == rows.end() ? nullptr : &*it;
    }

    [[nodiscard]] const Row* findRow(Key key) const {
        auto it = std::ranges::find_if(rows, [key](const Row& row) { return row.key == key && !row.removed; });
        return it == rows.end() ? nullptr : &*it;
    }

    QList<Row> rows;
    Key nextKey = 0;
};
