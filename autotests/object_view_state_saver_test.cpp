/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppUseInternalLinkage
#include "model/object_view_state_saver.h"

#include "model/object_tree_model.h"

#include <KConfig>
#include <KConfigGroup>
#include <QSortFilterProxyModel>
#include <QTest>
#include <QTreeView>

using namespace Qt::Literals::StringLiterals;

namespace {

struct Item {
    IntegerPrimaryKey id = -1;
    QString name;
    QVariant group = {};
    std::optional<IntegerPrimaryKey> parentId = std::nullopt;
};

enum Column { NAME, ID };

/**
 * Items with a parent go under that parent, items with a group under that group, the rest is top-level.
 */
class TestModel : public ObjectTreeModel<Item> {
public:
    explicit TestModel(QObject* parent = nullptr) :
        ObjectTreeModel(
            [](const Item& item) -> std::optional<IntegerPrimaryKey> { return item.id; },
            [](const Item& item) -> Placement {
                if (item.parentId) {
                    return ParentKey {.key = *item.parentId};
                }
                if (item.group.isValid()) {
                    return Group {.name = item.group, .key = item.group};
                }
                return std::monostate {};
            },
            parent
        ) {
        setColumn(NAME, u"Name"_s, &Item::name);
        setColumn(ID, u"Id"_s, &Item::id);
    }
};

/**
 * 1 Partner
 * └── 2 Child
 *     └── 4 Grandchild
 * Loose
 * └── 3 Loose child
 * 5 Other
 */
QList<Item> items() {
    return {
        {.id = 1, .name = u"Partner"_s},
        {.id = 2, .name = u"Child"_s, .parentId = 1},
        {.id = 3, .name = u"Loose child"_s, .group = u"Loose"_s},
        {.id = 4, .name = u"Grandchild"_s, .parentId = 2},
        {.id = 5, .name = u"Other"_s},
    };
}

QModelIndex findByName(const QAbstractItemModel& model, const QString& name, const QModelIndex& parent = {}) {
    for (int row = 0; row < model.rowCount(parent); ++row) {
        const auto index = model.index(row, NAME, parent);
        if (index.data().toString() == name) {
            return index;
        }
        if (const auto found = findByName(model, name, index); found.isValid()) {
            return found;
        }
    }
    return {};
}

class ExposedSaver : public ObjectViewStateSaver {
public:
    using ObjectViewStateSaver::indexFromConfigString;
    using ObjectViewStateSaver::indexToConfigString;
};

/**
 * A tree model behind a proxy, like the views use.
 */
struct ProxiedModel {
    TestModel model;
    QSortFilterProxyModel proxy;

    explicit ProxiedModel(const QList<Item>& data) {
        model.setItems(data);
        proxy.setSourceModel(&model);
    }
};

}

class TestObjectViewStateSaver : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void indexToConfigStringUsesIdentifier() {
        const ProxiedModel models(items());
        const ExposedSaver saver;

        QCOMPARE(saver.indexToConfigString(findByName(models.proxy, u"Grandchild"_s)), u"i:4"_s);
        QCOMPARE(saver.indexToConfigString(findByName(models.proxy, u"Loose"_s)), u"g:Loose"_s);
    }

    void indexFromConfigStringFindsNestedItemsAndGroups() {
        const ProxiedModel models(items());
        const ExposedSaver saver;

        for (const auto& name: {u"Partner"_s, u"Grandchild"_s, u"Loose"_s, u"Loose child"_s, u"Other"_s}) {
            const auto index = findByName(models.proxy, name);
            const auto found = saver.indexFromConfigString(&models.proxy, saver.indexToConfigString(index));
            QCOMPARE(found, index);
        }
    }

    void indexFromConfigStringUnknownKey() {
        const ProxiedModel models(items());
        const ExposedSaver saver;

        QVERIFY(!saver.indexFromConfigString(&models.proxy, u"i:99"_s).isValid());
        QVERIFY(!saver.indexFromConfigString(&models.proxy, u"g:Unknown"_s).isValid());
        // An item and a group with the same key are different.
        QVERIFY(!saver.indexFromConfigString(&models.proxy, u"g:1"_s).isValid());
    }

    void indexFromConfigStringEmptyModel() {
        const ProxiedModel models({});
        const ExposedSaver saver;
        QVERIFY(!saver.indexFromConfigString(&models.proxy, u"i:1"_s).isValid());
    }

    /**
     * Save the state of one view, and restore it in another view with the rows in a different order.
     */
    void saveAndRestoreState() {
        KConfig config(QString(), KConfig::SimpleConfig);
        auto group = config.group(u"View"_s);

        {
            ProxiedModel models(items());
            QTreeView view;
            view.setModel(&models.proxy);
            view.expand(findByName(models.proxy, u"Partner"_s));
            view.expand(findByName(models.proxy, u"Child"_s));
            view.expand(findByName(models.proxy, u"Loose"_s));
            view.setCurrentIndex(findByName(models.proxy, u"Grandchild"_s));

            ExposedSaver saver;
            saver.setView(&view);
            saver.saveState(group);
        }

        QCOMPARE(group.readEntry("Current", QString()), u"i:4"_s);
        QCOMPARE(group.readEntry("Expansion", QStringList()), (QStringList {u"i:1"_s, u"i:2"_s, u"g:Loose"_s}));

        auto reversed = items();
        std::ranges::reverse(reversed);
        ProxiedModel models(reversed);
        QTreeView view;
        view.setModel(&models.proxy);

        // The saver deletes itself, but only once it gives up waiting for more rows, so let the view own it.
        auto* saver = new ExposedSaver;
        saver->setParent(&view);
        saver->setView(&view);
        saver->restoreState(group);

        QTRY_VERIFY(view.isExpanded(findByName(models.proxy, u"Partner"_s)));
        QVERIFY(view.isExpanded(findByName(models.proxy, u"Child"_s)));
        QVERIFY(view.isExpanded(findByName(models.proxy, u"Loose"_s)));
        QVERIFY(!view.isExpanded(findByName(models.proxy, u"Grandchild"_s)));
        QCOMPARE(view.currentIndex().siblingAtColumn(NAME), findByName(models.proxy, u"Grandchild"_s));
    }

    // ── Maintainer ──

    /**
     * The state is restored right after the reset, not later, so views can rely on it.
     */
    void maintainerKeepsStateOverReload() {
        ProxiedModel models(items());
        QTreeView view;
        view.setModel(&models.proxy);
        const ObjectViewStateMaintainer maintainer(&view);
        view.expand(findByName(models.proxy, u"Partner"_s));
        view.expand(findByName(models.proxy, u"Child"_s));
        view.expand(findByName(models.proxy, u"Loose"_s));
        view.setCurrentIndex(findByName(models.proxy, u"Grandchild"_s));

        auto reversed = items();
        std::ranges::reverse(reversed);
        models.model.setItems(reversed);

        QVERIFY(view.isExpanded(findByName(models.proxy, u"Partner"_s)));
        QVERIFY(view.isExpanded(findByName(models.proxy, u"Child"_s)));
        QVERIFY(view.isExpanded(findByName(models.proxy, u"Loose"_s)));
        QVERIFY(!view.isExpanded(findByName(models.proxy, u"Other"_s)));
        QCOMPARE(view.currentIndex().siblingAtColumn(NAME), findByName(models.proxy, u"Grandchild"_s));
        const auto selected = view.selectionModel()->selectedRows();
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.first(), findByName(models.proxy, u"Grandchild"_s));
    }

    void maintainerKeepsStateOverSeveralReloads() {
        ProxiedModel models(items());
        QTreeView view;
        view.setModel(&models.proxy);
        const ObjectViewStateMaintainer maintainer(&view);
        view.expand(findByName(models.proxy, u"Loose"_s));

        models.model.setItems(items());
        models.model.setItems(items());
        QVERIFY(view.isExpanded(findByName(models.proxy, u"Loose"_s)));

        view.collapse(findByName(models.proxy, u"Loose"_s));
        models.model.setItems(items());
        QVERIFY(!view.isExpanded(findByName(models.proxy, u"Loose"_s)));
    }

    void maintainerDropsRemovedItems() {
        ProxiedModel models(items());
        QTreeView view;
        view.setModel(&models.proxy);
        const ObjectViewStateMaintainer maintainer(&view);
        view.setCurrentIndex(findByName(models.proxy, u"Other"_s));

        auto withoutOther = items();
        withoutOther.removeLast();
        models.model.setItems(withoutOther);
        QVERIFY(view.selectionModel()->selectedRows().isEmpty());
    }

    void maintainerIsRestoringOnlyDuringRestore() {
        ProxiedModel models(items());
        QTreeView view;
        view.setModel(&models.proxy);
        const ObjectViewStateMaintainer maintainer(&view);
        view.setCurrentIndex(findByName(models.proxy, u"Child"_s));

        QList<bool> restoringOnChange;
        connect(view.selectionModel(), &QItemSelectionModel::selectionChanged, this, [&] {
            restoringOnChange.append(maintainer.isRestoring());
        });

        // Restoring the selection and the current item can both change the selection.
        models.model.setItems(items());
        QVERIFY(!restoringOnChange.isEmpty());
        QVERIFY(!restoringOnChange.contains(false));
        QVERIFY(!maintainer.isRestoring());

        restoringOnChange.clear();
        view.setCurrentIndex(findByName(models.proxy, u"Other"_s));
        QCOMPARE(restoringOnChange, QList {false});
    }

    /**
     * Two views each keep their own state.
     */
    void maintainersDoNotShareState() {
        ProxiedModel firstModels(items());
        QTreeView first;
        first.setModel(&firstModels.proxy);
        const ObjectViewStateMaintainer firstMaintainer(&first);

        ProxiedModel secondModels(items());
        QTreeView second;
        second.setModel(&secondModels.proxy);
        const ObjectViewStateMaintainer secondMaintainer(&second);

        first.expand(findByName(firstModels.proxy, u"Loose"_s));

        // Like a reload of a table both models watch.
        firstModels.model.setItems(items());
        secondModels.model.setItems(items());

        QVERIFY(first.isExpanded(findByName(firstModels.proxy, u"Loose"_s)));
        QVERIFY(!second.isExpanded(findByName(secondModels.proxy, u"Loose"_s)));
    }
};

QTEST_MAIN(TestObjectViewStateSaver)
#include "object_view_state_saver_test.moc"
