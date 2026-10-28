/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "utils/pending_list.h"

#include "database/schema.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;

namespace {

struct Item {
    std::optional<IntegerPrimaryKey> id;
    QString name;
};

auto rename(const QString& name) {
    return [name](Item& item) { item.name = name; };
}

QStringList names(const QList<Item>& items) {
    QStringList result;
    for (const auto& item: items) {
        result.append(item.name);
    }
    return result;
}

/**
 * Records what commit() does, in order, as "insert A", "update B" or "remove C".
 */
struct CommitLog {
    QStringList calls;
    IntegerPrimaryKey nextId = 100;
    QString failOn;

    bool record(const QString& call) {
        calls.append(call);
        return call != failOn;
    }

    bool commit(PendingList<Item>& list) {
        return list.commit(
            [this](Item& item) {
                item.id = nextId++;
                return record(u"insert "_s + item.name);
            },
            [this](const Item& item) { return record(u"update "_s + item.name); },
            [this](const Item& item) { return record(u"remove "_s + item.name); }
        );
    }
};

}

class TestPendingList : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // ── Construction ──

    void emptyInitialReturnsEmpty() {
        const PendingList<Item> list;
        QVERIFY(list.items().isEmpty());
        QVERIFY(list.keys().isEmpty());
    }

    void initialItemsReturnedUnchanged() {
        const PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}, {3, u"C"_s}});
        QCOMPARE(names(list.items()), (QStringList {u"A"_s, u"B"_s, u"C"_s}));
        QCOMPARE(list.keys().size(), 3);
    }

    void sizeCountsCurrentRecords() {
        PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}});
        QCOMPARE(list.size(), 2);

        list.add({std::nullopt, u"C"_s});
        QCOMPARE(list.size(), 3);

        QVERIFY(list.remove(list.keys().first()));
        QCOMPARE(list.size(), 2);
    }

    void keysAreUnique() {
        PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}});
        list.add({std::nullopt, u"C"_s});
        const auto keys = list.keys();
        QCOMPARE(QSet(keys.begin(), keys.end()).size(), 3);
    }

    // ── add() ──

    void addAppendsAfterInitial() {
        PendingList<Item> list({{1, u"A"_s}});
        const auto key = list.add({std::nullopt, u"B"_s});

        QCOMPARE(names(list.items()), (QStringList {u"A"_s, u"B"_s}));
        QCOMPARE(list.keys().last(), key);
    }

    void addKeepsOrderOfAdding() {
        PendingList<Item> list({{3, u"C"_s}, {1, u"A"_s}});
        list.add({std::nullopt, u"B"_s});
        list.add({std::nullopt, u"D"_s});
        QCOMPARE(names(list.items()), (QStringList {u"C"_s, u"A"_s, u"B"_s, u"D"_s}));
    }

    void addDoesNotCheckForDuplicates() {
        PendingList<Item> list({{1, u"A"_s}});
        list.add({1, u"A"_s});
        QCOMPARE(list.items().size(), 2);
    }

    // ── find() and findKey() ──

    void findReturnsCurrentRecord() {
        PendingList<Item> list({{1, u"A"_s}});
        const auto key = list.keys().first();
        QVERIFY(list.edit(key, rename(u"A2"_s)));

        const auto* item = list.find(key);
        QVERIFY(item != nullptr);
        QCOMPARE(item->name, u"A2"_s);
    }

    void findUnknownKeyReturnsNull() {
        const PendingList<Item> list({{1, u"A"_s}});
        QCOMPARE(list.find(999), nullptr);
    }

    void findKeyMatchesPredicate() {
        PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}});
        const auto key = list.findKey([](const Item& item) { return item.id == 2; });
        QVERIFY(key.has_value());
        QCOMPARE(list.find(*key)->name, u"B"_s);
        QVERIFY(!list.findKey([](const Item& item) { return item.id == 3; }));
    }

    void findSkipsRemovedRows() {
        PendingList<Item> list({{1, u"A"_s}});
        const auto key = list.keys().first();
        QVERIFY(list.remove(key));

        QCOMPARE(list.find(key), nullptr);
        QVERIFY(!list.findKey([](const Item& item) { return item.id == 1; }));
    }

    // ── edit() ──

    void editInitialMarksChanged() {
        PendingList<Item> list({{1, u"A"_s}});
        QVERIFY(list.edit(list.keys().first(), rename(u"A2"_s)));
        QCOMPARE(names(list.items()), QStringList {u"A2"_s});

        CommitLog log;
        QVERIFY(log.commit(list));
        QCOMPARE(log.calls, QStringList {u"update A2"_s});
    }

    void editAddedKeepsItAnInsert() {
        PendingList<Item> list;
        const auto key = list.add({std::nullopt, u"A"_s});
        QVERIFY(list.edit(key, rename(u"A2"_s)));

        CommitLog log;
        QVERIFY(log.commit(list));
        QCOMPARE(log.calls, QStringList {u"insert A2"_s});
    }

    void editUnknownOrRemovedKeyFails() {
        PendingList<Item> list({{1, u"A"_s}});
        QVERIFY(!list.edit(999, rename(u"X"_s)));

        const auto key = list.keys().first();
        QVERIFY(list.remove(key));
        QVERIFY(!list.edit(key, rename(u"A2"_s)));
    }

    // ── remove() ──

    void removeInitialHidesIt() {
        PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}});
        QVERIFY(list.remove(list.keys().first()));
        QCOMPARE(names(list.items()), QStringList {u"B"_s});
        QCOMPARE(list.keys().size(), 1);
    }

    void removeAddedDropsIt() {
        PendingList<Item> list;
        const auto key = list.add({std::nullopt, u"A"_s});
        QVERIFY(list.remove(key));
        QVERIFY(list.items().isEmpty());

        CommitLog log;
        QVERIFY(log.commit(list));
        QVERIFY(log.calls.isEmpty());
    }

    void removeTwiceFails() {
        PendingList<Item> list({{1, u"A"_s}});
        const auto key = list.keys().first();
        QVERIFY(list.remove(key));
        QVERIFY(!list.remove(key));
    }

    void removeUnknownKeyFails() {
        PendingList<Item> list({{1, u"A"_s}});
        QVERIFY(!list.remove(999));
        QCOMPARE(list.items().size(), 1);
    }

    void removeChangedInitialRemovesOriginal() {
        PendingList<Item> list({{1, u"A"_s}});
        const auto key = list.keys().first();
        QVERIFY(list.edit(key, rename(u"A2"_s)));
        QVERIFY(list.remove(key));

        CommitLog log;
        QVERIFY(log.commit(list));
        QCOMPARE(log.calls, QStringList {u"remove A"_s});
    }

    // ── commit() ──

    void commitWithoutChangesCallsNothing() {
        PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}});
        CommitLog log;
        QVERIFY(log.commit(list));
        QVERIFY(log.calls.isEmpty());
    }

    void commitRemovesThenUpdatesThenInserts() {
        PendingList<Item> list({{1, u"A"_s}, {2, u"B"_s}});
        const auto keys = list.keys();
        list.add({std::nullopt, u"C"_s});
        QVERIFY(list.edit(keys[1], rename(u"B2"_s)));
        QVERIFY(list.remove(keys[0]));

        CommitLog log;
        QVERIFY(log.commit(list));
        QCOMPARE(log.calls, (QStringList {u"remove A"_s, u"update B2"_s, u"insert C"_s}));
    }

    void commitRemoveAndAddSameRecordRemovesFirst() {
        // For links with a unique constraint: removing and adding the same link again must not clash.
        PendingList<Item> list({{1, u"A"_s}});
        QVERIFY(list.remove(list.keys().first()));
        list.add({1, u"A"_s});

        CommitLog log;
        QVERIFY(log.commit(list));
        QCOMPARE(log.calls, (QStringList {u"remove A"_s, u"insert A"_s}));
    }

    void commitInsertCanStoreNewId() {
        PendingList<Item> list;
        const auto key = list.add({std::nullopt, u"A"_s});

        CommitLog log;
        QVERIFY(log.commit(list));
        QCOMPARE(list.find(key)->id, std::optional<IntegerPrimaryKey>(100));
    }

    void commitStopsAtFirstFailure() {
        PendingList<Item> list({{1, u"A"_s}});
        QVERIFY(list.remove(list.keys().first()));
        list.add({std::nullopt, u"B"_s});
        list.add({std::nullopt, u"C"_s});

        CommitLog log;
        log.failOn = u"insert B"_s;
        QVERIFY(!log.commit(list));
        QCOMPARE(log.calls, (QStringList {u"remove A"_s, u"insert B"_s}));
    }

    void commitCanBeRetriedAfterFailure() {
        PendingList<Item> list;
        list.add({std::nullopt, u"A"_s});

        CommitLog log;
        log.failOn = u"insert A"_s;
        QVERIFY(!log.commit(list));

        log.failOn.clear();
        log.calls.clear();
        QVERIFY(log.commit(list));
        QCOMPARE(log.calls, QStringList {u"insert A"_s});
    }

    void commitWithoutUpdateFunction() {
        PendingList<Item> list({{1, u"A"_s}});
        QVERIFY(list.remove(list.keys().first()));
        list.add({std::nullopt, u"B"_s});

        QStringList calls;
        QVERIFY(list.commit(
            [&](Item& item) {
                calls.append(u"insert "_s + item.name);
                return true;
            },
            [&](const Item& item) {
                calls.append(u"remove "_s + item.name);
                return true;
            }
        ));
        QCOMPARE(calls, (QStringList {u"remove A"_s, u"insert B"_s}));
    }
};

QTEST_GUILESS_MAIN(TestPendingList)
#include "pending_list_test.moc"
