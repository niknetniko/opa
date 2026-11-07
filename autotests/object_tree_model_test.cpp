/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppUseInternalLinkage
#include "model/object_tree_model.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

namespace {

struct Item {
    IntegerPrimaryKey id = -1;
    QString name;
    QVariant group = {};
    std::optional<IntegerPrimaryKey> parentId = std::nullopt;
    int age = 0;
};

enum Column { NAME, ID, AGE };

using Model = ObjectTreeModel<Item>;
// A lambda returning an integer converts to both, so name the type when passing a lambda directly.
using Grouper = std::function<QVariant(const Item&)>;
using ParentLink = std::function<std::optional<IntegerPrimaryKey>(const Item&)>;

Grouper byGroup() {
    return [](const Item& item) { return item.group; };
}

ParentLink byParent() {
    return [](const Item& item) { return item.parentId; };
}

/**
 * Model with the columns most tests need: NAME and ID read-only, AGE editable.
 */
class TestModel : public Model {
public:
    explicit TestModel(Grouper grouper, QObject* parent = nullptr) : Model(std::move(grouper), parent) {
        addTestColumns();
    }

    explicit TestModel(ParentLink link, QObject* parent = nullptr) : Model(std::move(link), parent) {
        addTestColumns();
    }

    TestModel(GetKeyOf keyOf, GetPlacementOf placementOf, QObject* parent = nullptr) :
        Model(std::move(keyOf), std::move(placementOf), parent) {
        addTestColumns();
    }

private:
    void addTestColumns() {
        setColumn(NAME, u"Name"_s, &Item::name);
        setColumn(ID, u"Id"_s, &Item::id);
        setColumn(AGE, u"Age"_s, &Item::age, [](Item& item, const QVariant& value) {
            bool ok = false;
            const int age = value.toInt(&ok);
            if (!ok || age < 0) {
                return false;
            }
            item.age = age;
            return true;
        });
    }
};

/**
 * Items grouped with keys A, B, A.
 */
QList<Item> groupedABA() {
    return {
        {.id = 1, .name = u"Alice"_s, .group = u"A"_s, .age = 30},
        {.id = 2, .name = u"Bob"_s, .group = u"B"_s, .age = 40},
        {.id = 3, .name = u"Carol"_s, .group = u"A"_s, .age = 50},
    };
}

/**
 * 1 Root
 * ├── 2 Child
 * │   └── 4 Grandchild
 * └── 3 Child
 * 5 Other root
 */
QList<Item> family() {
    return {
        {.id = 1, .name = u"Root"_s, .parentId = std::nullopt, .age = 80},
        {.id = 2, .name = u"Child A"_s, .parentId = 1, .age = 50},
        {.id = 3, .name = u"Child B"_s, .parentId = 1, .age = 45},
        {.id = 4, .name = u"Grandchild"_s, .parentId = 2, .age = 20},
        {.id = 5, .name = u"Other root"_s, .parentId = std::nullopt, .age = 70},
    };
}

Model::GetKeyOf noKeys() {
    return [](const Item&) -> std::optional<IntegerPrimaryKey> { return std::nullopt; };
}

Model::GetKeyOf byId() {
    return [](const Item& item) -> std::optional<IntegerPrimaryKey> { return item.id; };
}

/**
 * Groups by `Item::group`, but every group has the same name, like two families with the same surnames.
 */
Model::GetPlacementOf bySameNamedGroup() {
    return [](const Item& item) -> Model::Placement { return Group {.name = u"Same name"_s, .key = item.group}; };
}

/**
 * Groups by `Item::group`, named after the item.
 */
Model::GetPlacementOf byGroupNamedAfterItem() {
    return [](const Item& item) -> Model::Placement { return Group {.name = item.name, .key = item.group}; };
}

/**
 * Items with a parent go under that parent, items with a group under that group, the rest is top-level.
 */
Model::GetPlacementOf byParentOrGroup() {
    return [](const Item& item) -> Model::Placement {
        if (item.parentId) {
            return ParentKey {.key = *item.parentId};
        }
        if (item.group.isValid()) {
            return Group {.name = item.group, .key = item.group};
        }
        return std::monostate {};
    };
}

/**
 * 1 Partner
 * └── 2 Child
 * 4 Orphan (its parent does not exist)
 * Loose
 * └── 3 Loose child
 */
QList<Item> parentsAndGroups() {
    return {
        {.id = 1, .name = u"Partner"_s},
        {.id = 2, .name = u"Child"_s, .parentId = 1},
        {.id = 3, .name = u"Loose child"_s, .group = u"Loose"_s},
        {.id = 4, .name = u"Orphan"_s, .parentId = 99},
    };
}

QStringList childNames(const QAbstractItemModel& model, const QModelIndex& parent = {}) {
    QStringList result;
    for (int row = 0; row < model.rowCount(parent); ++row) {
        result.append(model.index(row, NAME, parent).data().toString());
    }
    return result;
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

/**
 * Collects the items reachable from the parent, depth first.
 */
void collectItems(const Model& model, const QModelIndex& parent, QList<const Item*>& out) {
    for (int row = 0; row < model.rowCount(parent); ++row) {
        const auto index = model.index(row, 0, parent);
        if (const auto* item = model.itemAt(index)) {
            out.append(item);
        }
        collectItems(model, index, out);
    }
}

/**
 * Checks that every index can be found back from its parent, for every column.
 */
void checkRoundTrip(const QAbstractItemModel& model, const QModelIndex& parent = {}) {
    for (int row = 0; row < model.rowCount(parent); ++row) {
        for (int column = 0; column < model.columnCount(parent); ++column) {
            const auto index = model.index(row, column, parent);
            QVERIFY(index.isValid());
            QCOMPARE(index.row(), row);
            QCOMPARE(index.column(), column);
            QCOMPARE(index.model(), &model);
            QCOMPARE(model.parent(index), parent.isValid() ? parent.siblingAtColumn(0) : QModelIndex());
        }
        checkRoundTrip(model, model.index(row, 0, parent));
    }
}

}

class TestObjectTreeModel : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // ── Empty model ──

    void emptyGrouperModel() {
        const Model model(byGroup());
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.columnCount(), 0);
        QVERIFY(model.getItems().isEmpty());
        QVERIFY(!model.index(0, 0).isValid());
        QVERIFY(!model.hasChildren());
    }

    void emptyParentLinkModel() {
        const Model model(byParent());
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.columnCount(), 0);
        QVERIFY(!model.index(0, 0).isValid());
        QVERIFY(!model.hasChildren());
    }

    void columnsWithoutItems() {
        const TestModel model(byGroup());
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.columnCount(), 3);
        QVERIFY(!model.index(0, 0).isValid());
    }

    void setItemsEmpty() {
        TestModel model(byParent());
        model.setItems(family());
        model.setItems({});
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!model.hasChildren());
        QVERIFY(model.getItems().isEmpty());
    }

    // ── Header data ──

    void headerData() {
        const TestModel model(byGroup());
        QCOMPARE(model.headerData(NAME, Qt::Horizontal).toString(), u"Name"_s);
        QCOMPARE(model.headerData(ID, Qt::Horizontal).toString(), u"Id"_s);
        QCOMPARE(model.headerData(AGE, Qt::Horizontal).toString(), u"Age"_s);
        QVERIFY(!model.headerData(3, Qt::Horizontal).isValid());
        QVERIFY(!model.headerData(-1, Qt::Horizontal).isValid());
        QVERIFY(!model.headerData(NAME, Qt::Vertical).isValid());
        QVERIFY(!model.headerData(NAME, Qt::Horizontal, Qt::EditRole).isValid());
    }

    // ── Grouper: structure ──

    void groupByKeysABA() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        QCOMPARE(model.rowCount(), 2);
        const auto groupA = model.index(0, 0);
        const auto groupB = model.index(1, 0);
        QCOMPARE(groupA.data().toString(), u"A"_s);
        QCOMPARE(groupB.data().toString(), u"B"_s);

        QCOMPARE(childNames(model, groupA), (QStringList {u"Alice"_s, u"Carol"_s}));
        QCOMPARE(childNames(model, groupB), (QStringList {u"Bob"_s}));
    }

    void groupOrderIsFirstAppearance() {
        TestModel model(byGroup());
        model.setItems({
            {.id = 1, .name = u"One"_s, .group = u"Z"_s},
            {.id = 2, .name = u"Two"_s, .group = u"M"_s},
            {.id = 3, .name = u"Three"_s, .group = u"A"_s},
            {.id = 4, .name = u"Four"_s, .group = u"M"_s},
        });

        QCOMPARE(childNames(model), (QStringList {u"Z"_s, u"M"_s, u"A"_s}));
        QCOMPARE(childNames(model, model.index(1, 0)), (QStringList {u"Two"_s, u"Four"_s}));
    }

    void ungroupedItemsAreTopLevelBeforeGroups() {
        TestModel model(byGroup());
        model.setItems({
            {.id = 1, .name = u"Grouped"_s, .group = u"A"_s},
            {.id = 2, .name = u"Loose 1"_s, .group = {}},
            {.id = 3, .name = u"Loose 2"_s, .group = {}},
        });

        QCOMPARE(childNames(model), (QStringList {u"Loose 1"_s, u"Loose 2"_s, u"A"_s}));
        QVERIFY(model.itemAt(model.index(0, 0)) != nullptr);
        QVERIFY(model.itemAt(model.index(1, 0)) != nullptr);
        QCOMPARE(model.itemAt(model.index(2, 0)), nullptr);
        QCOMPARE(childNames(model, model.index(2, 0)), (QStringList {u"Grouped"_s}));
    }

    void allUngroupedIsFlat() {
        TestModel model(byGroup());
        auto items = groupedABA();
        for (auto& item: items) {
            item.group = QVariant();
        }
        model.setItems(items);

        QCOMPARE(childNames(model), (QStringList {u"Alice"_s, u"Bob"_s, u"Carol"_s}));
        for (int row = 0; row < 3; ++row) {
            QCOMPARE(model.rowCount(model.index(row, 0)), 0);
            QVERIFY(!model.hasChildren(model.index(row, 0)));
        }
    }

    void everyItemOwnGroup() {
        TestModel model(byGroup());
        model.setItems({
            {.id = 1, .name = u"One"_s, .group = 1},
            {.id = 2, .name = u"Two"_s, .group = 2},
            {.id = 3, .name = u"Three"_s, .group = 3},
        });

        QCOMPARE(model.rowCount(), 3);
        for (int row = 0; row < 3; ++row) {
            const auto group = model.index(row, 0);
            QCOMPARE(group.data().toInt(), row + 1);
            QCOMPARE(model.rowCount(group), 1);
        }
    }

    void groupKeyIsKeptAsVariant() {
        TestModel model(byGroup());
        model.setItems({{.id = 1, .name = u"One"_s, .group = 1984}});

        const auto group = model.index(0, 0).data();
        QCOMPARE(group.typeId(), QMetaType::Int);
        QCOMPARE(group.toInt(), 1984);
    }

    /**
     * Keys are compared with QVariant::operator==, which converts between types: 1, 1LL and "1" are one group, shown
     * with the first key.
     */
    void groupKeysOfMixedTypes() {
        TestModel model(byGroup());
        model.setItems({
            {.id = 1, .name = u"Int"_s, .group = 1},
            {.id = 2, .name = u"String"_s, .group = u"1"_s},
            {.id = 3, .name = u"Long"_s, .group = 1LL},
        });

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.index(0, 0).data().typeId(), QMetaType::Int);
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Int"_s, u"String"_s, u"Long"_s}));
    }

    /**
     * An empty string is a valid QVariant, so it becomes a group, unlike an invalid QVariant.
     */
    void emptyStringIsAGroup() {
        TestModel model(byGroup());
        model.setItems({
            {.id = 1, .name = u"Empty"_s, .group = QString()},
            {.id = 2, .name = u"None"_s, .group = QVariant()},
        });

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(0, 0).data().toString(), u"None"_s);
        QCOMPARE(model.itemAt(model.index(1, 0)), nullptr);
        QCOMPARE(childNames(model, model.index(1, 0)), (QStringList {u"Empty"_s}));
    }

    void groupedItemsHaveNoChildren() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        const auto alice = model.index(0, 0, model.index(0, 0));
        QCOMPARE(model.rowCount(alice), 0);
        QVERIFY(!model.hasChildren(alice));
        QVERIFY(!model.index(0, 0, alice).isValid());
    }

    void grouperCalledOncePerItem() {
        int calls = 0;
        TestModel model([&calls](const Item& item) {
            ++calls;
            return item.group;
        });
        model.setItems(groupedABA());
        QCOMPARE(calls, 3);
    }

    // ── Grouper: group rows ──

    void groupRowData() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto group = model.index(0, 0);

        QCOMPARE(group.data(Qt::DisplayRole).toString(), u"A"_s);
        QVERIFY(!group.data(Qt::EditRole).isValid());
        QVERIFY(!group.data(Qt::ToolTipRole).isValid());
        QVERIFY(!group.data(Qt::DecorationRole).isValid());
        QVERIFY(!group.data(Qt::UserRole).isValid());
        QVERIFY(!model.index(0, ID).data().isValid());
        QVERIFY(!model.index(0, AGE).data().isValid());
    }

    void groupRowIsNotAnItem() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        for (int column: {NAME, ID, AGE}) {
            QCOMPARE(model.itemAt(model.index(0, column)), nullptr);
        }
    }

    void groupRowFlags() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        for (int column: {NAME, ID, AGE}) {
            const auto flags = model.flags(model.index(0, column));
            QVERIFY(flags.testFlag(Qt::ItemIsEnabled));
            QVERIFY(flags.testFlag(Qt::ItemIsSelectable));
            QVERIFY(!flags.testFlag(Qt::ItemIsEditable));
        }
    }

    void groupRowSetDataIsRejected() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);

        QVERIFY(!model.setData(model.index(0, AGE), 99));
        QVERIFY(!model.setData(model.index(0, NAME), u"X"_s));
        QCOMPARE(model.index(0, NAME).data().toString(), u"A"_s);
        QCOMPARE(changed.count(), 0);
        for (const auto& item: model.getItems()) {
            QVERIFY(item.age != 99);
        }
    }

    // ── Grouper: items ──

    void groupedItemData() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto groupA = model.index(0, 0);

        QCOMPARE(model.index(1, NAME, groupA).data().toString(), u"Carol"_s);
        QCOMPARE(model.index(1, ID, groupA).data().toLongLong(), 3LL);
        QCOMPARE(model.index(1, AGE, groupA).data().toInt(), 50);
        QCOMPARE(model.index(1, AGE, groupA).data(Qt::EditRole).toInt(), 50);
        QVERIFY(!model.index(1, AGE, groupA).data(Qt::ToolTipRole).isValid());
    }

    void groupedItemRoleExtractors() {
        TestModel model(byGroup());
        model.setExtractorFor(NAME, SortRole, &Item::age);
        model.setExtractorFor(NAME, Qt::ToolTipRole, &Item::id);
        model.setItems(groupedABA());
        const auto carol = model.index(1, NAME, model.index(0, 0));

        QCOMPARE(carol.data().toString(), u"Carol"_s);
        QCOMPARE(carol.data(SortRole).toInt(), 50);
        QCOMPARE(carol.data(Qt::ToolTipRole).toLongLong(), 3LL);
        QCOMPARE(carol.siblingAtColumn(ID).data(SortRole).toLongLong(), 3LL);
    }

    void groupedItemAt() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto groupA = model.index(0, 0);
        const auto groupB = model.index(1, 0);

        for (int column: {NAME, ID, AGE}) {
            QCOMPARE(model.itemAt(model.index(0, column, groupA)), &model.getItems()[0]);
            QCOMPARE(model.itemAt(model.index(1, column, groupA)), &model.getItems()[2]);
            QCOMPARE(model.itemAt(model.index(0, column, groupB)), &model.getItems()[1]);
        }
    }

    void groupedItemParent() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto groupB = model.index(1, 0);

        for (int column: {NAME, ID, AGE}) {
            const auto bob = model.index(0, column, groupB);
            const auto parent = model.parent(bob);
            QCOMPARE(parent, groupB);
            QCOMPARE(parent.row(), 1);
            QCOMPARE(parent.column(), 0);
        }
        QVERIFY(!model.parent(groupB).isValid());
    }

    void groupedItemSetData() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);

        const auto carol = model.index(1, AGE, model.index(0, 0));
        QVERIFY(model.setData(carol, 51));

        QCOMPARE(model.getItems()[2].age, 51);
        QCOMPARE(carol.data().toInt(), 51);
        QCOMPARE(model.getItems()[0].age, 30);
        QCOMPARE(model.getItems()[1].age, 40);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first()[0].toModelIndex(), carol);
        QCOMPARE(changed.first()[1].toModelIndex(), carol);
        QCOMPARE(changed.first()[2].value<QList<int>>(), (QList<int> {Qt::DisplayRole, Qt::EditRole}));
    }

    void groupedItemSetDataRejected() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);

        const auto groupA = model.index(0, 0);
        QVERIFY(!model.setData(model.index(0, AGE, groupA), -1));
        QVERIFY(!model.setData(model.index(0, NAME, groupA), u"X"_s));
        QVERIFY(!model.setData(model.index(0, AGE, groupA), 31, Qt::DisplayRole));
        QCOMPARE(model.getItems()[0].age, 30);
        QCOMPARE(model.getItems()[0].name, u"Alice"_s);
        QCOMPARE(changed.count(), 0);
    }

    void groupedItemFlags() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto groupA = model.index(0, 0);

        QVERIFY(!model.flags(model.index(0, NAME, groupA)).testFlag(Qt::ItemIsEditable));
        QVERIFY(!model.flags(model.index(0, ID, groupA)).testFlag(Qt::ItemIsEditable));
        QVERIFY(model.flags(model.index(0, AGE, groupA)).testFlag(Qt::ItemIsEditable));
        QVERIFY(model.flags(model.index(0, AGE, groupA)).testFlag(Qt::ItemIsSelectable));
    }

    /**
     * Changing the group of an item through setData does not move it: the tree is only built in setItems.
     */
    void setDataDoesNotRegroup() {
        TestModel model(byGroup());
        model.setColumn(3, u"Group"_s, &Item::group, [](Item& item, const QVariant& value) {
            item.group = value;
            return true;
        });
        model.setItems(groupedABA());

        QVERIFY(model.setData(model.index(0, 3, model.index(1, 0)), u"A"_s));
        QCOMPARE(model.getItems()[1].group.toString(), u"A"_s);
        QCOMPARE(childNames(model, model.index(1, 0)), (QStringList {u"Bob"_s}));

        model.setItems(model.getItems());
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Alice"_s, u"Bob"_s, u"Carol"_s}));
    }

    // ── ParentLink: structure ──

    void parentLinkTree() {
        TestModel model(byParent());
        model.setItems(family());

        QCOMPARE(childNames(model), (QStringList {u"Root"_s, u"Other root"_s}));
        const auto root = model.index(0, 0);
        QCOMPARE(childNames(model, root), (QStringList {u"Child A"_s, u"Child B"_s}));
        const auto childA = model.index(0, 0, root);
        QCOMPARE(childNames(model, childA), (QStringList {u"Grandchild"_s}));
        QCOMPARE(model.rowCount(model.index(1, 0, root)), 0);
        QCOMPARE(model.rowCount(model.index(0, 0, childA)), 0);
        QCOMPARE(model.rowCount(model.index(1, 0)), 0);
    }

    void parentLinkEveryRowIsAnItem() {
        TestModel model(byParent());
        model.setItems(family());

        QList<const Item*> reached;
        collectItems(model, {}, reached);
        QCOMPARE(reached.size(), 5);
        for (const auto& item: model.getItems()) {
            QCOMPARE(reached.count(&item), 1);
        }
    }

    void parentListedAfterChild() {
        TestModel model(byParent());
        model.setItems({
            {.id = 3, .name = u"Grandchild"_s, .parentId = 2},
            {.id = 2, .name = u"Child"_s, .parentId = 1},
            {.id = 1, .name = u"Root"_s, .parentId = std::nullopt},
        });

        QCOMPARE(childNames(model), (QStringList {u"Root"_s}));
        const auto root = model.index(0, 0);
        QCOMPARE(childNames(model, root), (QStringList {u"Child"_s}));
        QCOMPARE(childNames(model, model.index(0, 0, root)), (QStringList {u"Grandchild"_s}));
        QCOMPARE(model.itemAt(root), &model.getItems()[2]);
    }

    void missingParentIsTopLevel() {
        TestModel model(byParent());
        model.setItems({
            {.id = 1, .name = u"Root"_s, .parentId = std::nullopt},
            {.id = 2, .name = u"Orphan"_s, .parentId = 99},
            {.id = 3, .name = u"Child"_s, .parentId = 1},
            {.id = 4, .name = u"Zero"_s, .parentId = 0},
        });

        QCOMPARE(childNames(model), (QStringList {u"Root"_s, u"Orphan"_s, u"Zero"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Child"_s}));
    }

    void childOfOrphanStaysUnderOrphan() {
        TestModel model(byParent());
        model.setItems({
            {.id = 2, .name = u"Orphan"_s, .parentId = 99},
            {.id = 3, .name = u"Child"_s, .parentId = 2},
        });

        QCOMPARE(childNames(model), (QStringList {u"Orphan"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Child"_s}));
    }

    void allTopLevelIsFlat() {
        TestModel model(byParent());
        model.setItems({
            {.id = 1, .name = u"One"_s},
            {.id = 2, .name = u"Two"_s},
            {.id = 3, .name = u"Three"_s},
        });

        QCOMPARE(childNames(model), (QStringList {u"One"_s, u"Two"_s, u"Three"_s}));
        for (int row = 0; row < 3; ++row) {
            QVERIFY(!model.hasChildren(model.index(row, 0)));
        }
    }

    void siblingOrderFollowsItemOrder() {
        TestModel model(byParent());
        model.setItems({
            {.id = 10, .name = u"C"_s, .parentId = 1},
            {.id = 1, .name = u"Root"_s},
            {.id = 11, .name = u"A"_s, .parentId = 1},
            {.id = 12, .name = u"B"_s, .parentId = 1},
        });

        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"C"_s, u"A"_s, u"B"_s}));
    }

    void deepChain() {
        constexpr int depth = 200;
        QList<Item> items;
        // Listed deepest first, so every parent comes after its child.
        for (int i = depth; i >= 1; --i) {
            items.append(
                {.id = i,
                 .name = QString::number(i),
                 .parentId = i == 1 ? std::nullopt : std::optional<IntegerPrimaryKey>(i - 1)}
            );
        }

        TestModel model(byParent());
        model.setItems(items);

        QModelIndex current;
        for (int i = 1; i <= depth; ++i) {
            QCOMPARE(model.rowCount(current), 1);
            const auto next = model.index(0, NAME, current);
            QCOMPARE(next.data().toString(), QString::number(i));
            QCOMPARE(model.parent(next), current);
            current = next;
        }
        QCOMPARE(model.rowCount(current), 0);
    }

    void parentLinkCalledOncePerItem() {
        int calls = 0;
        // A lambda returning IntegerPrimaryKey also converts to Grouper, so name the type.
        TestModel model(ParentLink([&calls](const Item& item) {
            ++calls;
            return item.parentId;
        }));
        model.setItems(family());
        QCOMPARE(calls, 5);
    }

    void roundTripGrouper() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        checkRoundTrip(model);
    }

    void roundTripParentLink() {
        TestModel model(byParent());
        model.setItems(family());
        checkRoundTrip(model);
    }

    // ── ParentLink: items ──

    void nestedItemData() {
        TestModel model(byParent());
        model.setItems(family());

        const auto grandchild = findByName(model, u"Grandchild"_s);
        QVERIFY(grandchild.isValid());
        QCOMPARE(grandchild.siblingAtColumn(ID).data().toLongLong(), 4LL);
        QCOMPARE(grandchild.siblingAtColumn(AGE).data().toInt(), 20);
        QCOMPARE(model.itemAt(grandchild), &model.getItems()[3]);
        QCOMPARE(model.itemAt(grandchild.siblingAtColumn(AGE)), &model.getItems()[3]);
    }

    void nestedItemParent() {
        TestModel model(byParent());
        model.setItems(family());

        const auto grandchild = findByName(model, u"Grandchild"_s).siblingAtColumn(AGE);
        const auto childA = model.parent(grandchild);
        QCOMPARE(childA.row(), 0);
        QCOMPARE(childA.column(), 0);
        QCOMPARE(childA.data().toString(), u"Child A"_s);
        const auto root = model.parent(childA);
        QCOMPARE(root.row(), 0);
        QCOMPARE(root.data().toString(), u"Root"_s);
        QVERIFY(!model.parent(root).isValid());

        const auto childB = findByName(model, u"Child B"_s);
        QCOMPARE(childB.row(), 1);
        QCOMPARE(model.parent(childB), root);

        const auto otherRoot = findByName(model, u"Other root"_s);
        QCOMPARE(otherRoot.row(), 1);
        QVERIFY(!model.parent(otherRoot).isValid());
    }

    void nestedItemSetData() {
        TestModel model(byParent());
        model.setItems(family());
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);

        const auto grandchild = findByName(model, u"Grandchild"_s).siblingAtColumn(AGE);
        QVERIFY(model.setData(grandchild, 21));
        QCOMPARE(model.getItems()[3].age, 21);
        QCOMPARE(grandchild.data().toInt(), 21);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first()[0].toModelIndex(), grandchild);

        QVERIFY(!model.setData(grandchild.siblingAtColumn(NAME), u"X"_s));
        QCOMPARE(changed.count(), 1);
    }

    void nestedItemFlags() {
        TestModel model(byParent());
        model.setItems(family());

        const auto root = model.index(0, 0);
        QVERIFY(!model.flags(root).testFlag(Qt::ItemIsEditable));
        QVERIFY(model.flags(root.siblingAtColumn(AGE)).testFlag(Qt::ItemIsEditable));
        const auto grandchild = findByName(model, u"Grandchild"_s);
        QVERIFY(model.flags(grandchild.siblingAtColumn(AGE)).testFlag(Qt::ItemIsEditable));
        QVERIFY(model.flags(grandchild).testFlag(Qt::ItemIsSelectable));
        QVERIFY(model.flags(grandchild).testFlag(Qt::ItemIsEnabled));
    }

    /**
     * Changing the parent through setData does not move it: the tree is only built in setItems.
     */
    void setDataDoesNotReparent() {
        TestModel model(byParent());
        model.setColumn(3, u"Parent"_s, &Item::parentId, [](Item& item, const QVariant& value) {
            item.parentId = value.toLongLong();
            return true;
        });
        model.setItems(family());

        QVERIFY(model.setData(findByName(model, u"Grandchild"_s).siblingAtColumn(3), 5));
        QCOMPARE(childNames(model, findByName(model, u"Child A"_s)), (QStringList {u"Grandchild"_s}));

        model.setItems(model.getItems());
        QCOMPARE(model.rowCount(findByName(model, u"Child A"_s)), 0);
        QCOMPARE(childNames(model, findByName(model, u"Other root"_s)), (QStringList {u"Grandchild"_s}));
    }

    // ── ParentLink: unusual input ──

    /**
     * Unsaved items have id -1 and no parent (-1). They must not be seen as their own parent.
     */
    void unsavedItemsWithoutParent() {
        TestModel model(byParent());
        model.setItems({
            {.id = -1, .name = u"New 1"_s, .parentId = std::nullopt},
            {.id = -1, .name = u"New 2"_s, .parentId = std::nullopt},
            {.id = 1, .name = u"Saved"_s, .parentId = std::nullopt},
        });

        QCOMPARE(childNames(model), (QStringList {u"New 1"_s, u"New 2"_s, u"Saved"_s}));
    }

    /**
     * An item that is its own parent is shown as a root instead of disappearing.
     */
    void selfParentBecomesRoot() {
        TestModel model(byParent());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setItems({
            {.id = 1, .name = u"Root"_s, .parentId = std::nullopt},
            {.id = 2, .name = u"Self"_s, .parentId = 2},
            {.id = 3, .name = u"Child"_s, .parentId = 1},
        });

        QCOMPARE(childNames(model), (QStringList {u"Root"_s, u"Self"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Child"_s}));
        QVERIFY(!model.hasChildren(model.index(1, 0)));
    }

    /**
     * A loop is the caller's responsibility; it must not hang or crash. The items in the loop are unreachable.
     */
    void loopIsUnreachable() {
        TestModel model(byParent());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setItems({
            {.id = 1, .name = u"Root"_s, .parentId = std::nullopt},
            {.id = 2, .name = u"Loop A"_s, .parentId = 3},
            {.id = 3, .name = u"Loop B"_s, .parentId = 2},
        });

        QCOMPARE(childNames(model), (QStringList {u"Root"_s}));
        QVERIFY(!model.hasChildren(model.index(0, 0)));
    }

    /**
     * With duplicate ids, children attach to one of the duplicates and every item is shown once.
     */
    void duplicateIds() {
        TestModel model(byParent());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setItems({
            {.id = 1, .name = u"First"_s, .parentId = std::nullopt},
            {.id = 1, .name = u"Second"_s, .parentId = std::nullopt},
            {.id = 2, .name = u"Child"_s, .parentId = 1},
        });

        QCOMPARE(model.rowCount(), 2);
        QList<const Item*> reached;
        collectItems(model, {}, reached);
        QCOMPARE(reached.size(), 3);
        QCOMPARE(model.rowCount(model.index(0, 0)) + model.rowCount(model.index(1, 0)), 1);
    }

    // ── Groups with a key ──

    void groupsWithSameNameButDifferentKeysStaySeparate() {
        TestModel model(noKeys(), bySameNamedGroup());
        model.setItems(groupedABA());

        QCOMPARE(childNames(model), (QStringList {u"Same name"_s, u"Same name"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Alice"_s, u"Carol"_s}));
        QCOMPARE(childNames(model, model.index(1, 0)), (QStringList {u"Bob"_s}));
    }

    void groupNameComesFromFirstItemWithKey() {
        TestModel model(noKeys(), byGroupNamedAfterItem());
        model.setItems(groupedABA());

        QCOMPARE(childNames(model), (QStringList {u"Alice"_s, u"Bob"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Alice"_s, u"Carol"_s}));
    }

    void grouperUsesValueAsNameAndKey() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        const auto* group = model.groupAt(model.index(1, 0));
        QVERIFY(group != nullptr);
        QCOMPARE(group->name, QVariant(u"B"_s));
        QCOMPARE(group->key, QVariant(u"B"_s));
    }

    void groupAtReturnsKeyOfGroupRow() {
        TestModel model(noKeys(), bySameNamedGroup());
        model.setItems(groupedABA());

        const auto* first = model.groupAt(model.index(0, 0));
        const auto* second = model.groupAt(model.index(1, 0));
        QVERIFY(first != nullptr);
        QVERIFY(second != nullptr);
        QCOMPARE(first->key, QVariant(u"A"_s));
        QCOMPARE(second->key, QVariant(u"B"_s));
        QCOMPARE(model.groupAt(model.index(0, AGE)), first);
    }

    void groupAtIsNullForItems() {
        TestModel grouped(byGroup());
        grouped.setItems(groupedABA());
        QCOMPARE(grouped.groupAt(grouped.index(0, 0, grouped.index(0, 0))), nullptr);

        TestModel nested(byParent());
        nested.setItems(family());
        QCOMPARE(nested.groupAt(findByName(nested, u"Root"_s)), nullptr);
        QCOMPARE(nested.groupAt(findByName(nested, u"Grandchild"_s)), nullptr);
    }

    void groupAtIsNullForInvalidIndex() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        QCOMPARE(model.groupAt({}), nullptr);
    }

    void everyRowIsEitherAnItemOrAGroup() {
        TestModel model(byId(), byParentOrGroup());
        model.setItems(parentsAndGroups());

        const std::function<void(const QModelIndex&)> check = [&](const QModelIndex& parent) {
            for (int row = 0; row < model.rowCount(parent); ++row) {
                const auto index = model.index(row, 0, parent);
                QVERIFY((model.itemAt(index) == nullptr) != (model.groupAt(index) == nullptr));
                check(index);
            }
        };
        check({});
    }

    // ── Real parents and groups together ──

    void parentsAndGroupsInOneModel() {
        TestModel model(byId(), byParentOrGroup());
        model.setItems(parentsAndGroups());

        // Items first, groups after them.
        QCOMPARE(childNames(model), (QStringList {u"Partner"_s, u"Orphan"_s, u"Loose"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Child"_s}));
        QCOMPARE(childNames(model, model.index(2, 0)), (QStringList {u"Loose child"_s}));
        QVERIFY(!model.hasChildren(model.index(1, 0)));
    }

    void onlyItemsWithAKeyCanBeParents() {
        // Item 1 has no key, so the child pointing to it cannot find it and becomes top-level.
        TestModel model(
            [](const Item& item) -> std::optional<IntegerPrimaryKey> {
                return item.id == 1 ? std::nullopt : std::optional(item.id);
            },
            byParentOrGroup()
        );
        model.setItems(parentsAndGroups());

        QCOMPARE(childNames(model), (QStringList {u"Partner"_s, u"Child"_s, u"Orphan"_s, u"Loose"_s}));
    }

    void parentsAndGroupsPassModelTester() {
        TestModel model(byId(), byParentOrGroup());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setItems(parentsAndGroups());
        model.setItems({});
        model.setItems(parentsAndGroups());
        checkRoundTrip(model);
    }

    // ── Indexes ──

    void indexOutOfRangeIsInvalid() {
        TestModel model(byParent());
        model.setItems(family());
        const auto root = model.index(0, 0);

        QVERIFY(!model.index(2, 0).isValid());
        QVERIFY(!model.index(-1, 0).isValid());
        QVERIFY(!model.index(0, 3).isValid());
        QVERIFY(!model.index(0, -1).isValid());
        QVERIFY(!model.index(2, 0, root).isValid());
        QVERIFY(!model.index(-1, 0, root).isValid());
        QVERIFY(!model.index(0, 3, root).isValid());
        QVERIFY(!model.index(0, -1, root).isValid());
    }

    void onlyFirstColumnHasChildren() {
        TestModel model(byParent());
        model.setItems(family());
        const auto root = model.index(0, 0);

        QCOMPARE(model.rowCount(root), 2);
        QVERIFY(model.hasChildren(root));
        for (int column: {ID, AGE}) {
            const auto other = root.siblingAtColumn(column);
            QCOMPARE(model.rowCount(other), 0);
            QVERIFY(!model.hasChildren(other));
            QVERIFY(!model.index(0, 0, other).isValid());
        }
    }

    void onlyFirstColumnOfGroupHasChildren() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto group = model.index(0, 0);

        QCOMPARE(model.rowCount(group), 2);
        QCOMPARE(model.rowCount(group.siblingAtColumn(AGE)), 0);
        QVERIFY(!model.index(0, 0, group.siblingAtColumn(AGE)).isValid());
    }

    void columnCountIsTheSameEverywhere() {
        TestModel model(byParent());
        model.setItems(family());
        QCOMPARE(model.columnCount(), 3);
        QCOMPARE(model.columnCount(model.index(0, 0)), 3);
        QCOMPARE(model.columnCount(findByName(model, u"Grandchild"_s)), 3);
    }

    void parentOfInvalidIsInvalid() {
        TestModel model(byParent());
        model.setItems(family());
        QVERIFY(!model.parent(QModelIndex()).isValid());
    }

    void invalidIndex() {
        TestModel model(byParent());
        model.setItems(family());
        QVERIFY(!model.data(QModelIndex()).isValid());
        QCOMPARE(model.itemAt(QModelIndex()), nullptr);
        QVERIFY(!model.setData(QModelIndex(), 1));
        QVERIFY(!model.flags(QModelIndex()).testFlag(Qt::ItemIsEditable));
    }

    // Stale indexes that still point to an existing node cannot be detected; these point past the end of the tree.

    void staleNestedIndexAfterShrink() {
        TestModel model(byParent());
        model.setItems(family());
        const auto stale = findByName(model, u"Grandchild"_s);
        QVERIFY(stale.isValid());
        const auto staleAge = stale.siblingAtColumn(AGE);

        model.setItems({family().first()});

        QVERIFY(!model.data(stale).isValid());
        QVERIFY(!model.data(staleAge).isValid());
        QCOMPARE(model.itemAt(stale), nullptr);
        QVERIFY(!model.setData(staleAge, 99));
        QCOMPARE(model.getItems()[0].age, 80);
        QVERIFY(!model.flags(staleAge).testFlag(Qt::ItemIsEditable));
        QVERIFY(!model.parent(stale).isValid());
        QCOMPARE(model.rowCount(stale), 0);
        QVERIFY(!model.hasChildren(stale));
        QVERIFY(!model.index(0, 0, stale).isValid());
    }

    void staleParentIndexAfterShrink() {
        TestModel model(byParent());
        model.setItems(family());
        const auto staleParent = findByName(model, u"Child A"_s);
        QVERIFY(staleParent.isValid());
        QCOMPARE(model.rowCount(staleParent), 1);

        model.setItems({family().first()});

        QCOMPARE(model.rowCount(staleParent), 0);
        QVERIFY(!model.index(0, 0, staleParent).isValid());
    }

    void staleGroupIndexAfterShrink() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto staleGroup = model.index(1, 0);
        QCOMPARE(staleGroup.data().toString(), u"B"_s);

        model.setItems({groupedABA().first()});

        QVERIFY(!model.data(staleGroup).isValid());
        QCOMPARE(model.itemAt(staleGroup), nullptr);
        QVERIFY(!model.setData(staleGroup, 1));
        QVERIFY(!model.flags(staleGroup).testFlag(Qt::ItemIsEditable));
        QVERIFY(!model.parent(staleGroup).isValid());
        QCOMPARE(model.rowCount(staleGroup), 0);
        QVERIFY(!model.index(0, 0, staleGroup).isValid());
    }

    void staleIndexAfterSetItemsEmpty() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        const auto staleItem = model.index(0, AGE, model.index(0, 0));
        const auto staleGroup = model.index(0, 0);

        model.setItems({});

        for (const auto& stale: {staleItem, staleGroup}) {
            QVERIFY(!model.data(stale).isValid());
            QCOMPARE(model.itemAt(stale), nullptr);
            QVERIFY(!model.setData(stale, 1));
            QVERIFY(!model.parent(stale).isValid());
            QCOMPARE(model.rowCount(stale), 0);
        }
    }

    void siblingInNestedLevel() {
        TestModel model(byParent());
        model.setItems(family());
        const auto childA = findByName(model, u"Child A"_s);

        QCOMPARE(childA.sibling(1, NAME).data().toString(), u"Child B"_s);
        QCOMPARE(childA.sibling(1, AGE).data().toInt(), 45);
        QCOMPARE(model.parent(childA.sibling(1, AGE)), model.index(0, 0));
    }

    void sparseColumnsAreEmpty() {
        Model model(byParent());
        model.setColumn(2, u"Name"_s, &Item::name);
        model.setItems(family());

        QCOMPARE(model.columnCount(), 3);
        const auto root = model.index(0, 0);
        QVERIFY(!root.data().isValid());
        QCOMPARE(root.siblingAtColumn(2).data().toString(), u"Root"_s);
        QCOMPARE(model.rowCount(root), 2);
        QVERIFY(!model.setData(root, 1));
    }

    /**
     * The group label is shown in column 0, even when column 0 has no extractor.
     */
    void groupLabelWithSparseColumns() {
        Model model(byGroup());
        model.setColumn(1, u"Name"_s, &Item::name);
        model.setItems(groupedABA());

        const auto group = model.index(0, 0);
        QCOMPARE(group.data().toString(), u"A"_s);
        QVERIFY(!model.index(0, 0, group).data().isValid());
        QCOMPARE(model.index(0, 1, group).data().toString(), u"Alice"_s);
    }

    // ── Identifier role ──

    void identifierRoleOfGroupsAndItems() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        const auto groupA = model.index(0, 0);
        const auto groupB = model.index(1, 0);
        QCOMPARE(groupA.data(IdentifierRole).toString(), u"g:A"_s);
        QCOMPARE(groupB.data(IdentifierRole).toString(), u"g:B"_s);
        QCOMPARE(model.index(0, 0, groupA).data(IdentifierRole).toString(), u"i:1"_s);
        QCOMPARE(model.index(1, 0, groupA).data(IdentifierRole).toString(), u"i:3"_s);
        QCOMPARE(model.index(0, 0, groupB).data(IdentifierRole).toString(), u"i:2"_s);
    }

    void identifierRoleOnlyInFirstColumn() {
        TestModel model(byGroup());
        model.setItems(groupedABA());

        const auto group = model.index(0, 0);
        QVERIFY(!group.siblingAtColumn(ID).data(IdentifierRole).isValid());
        QVERIFY(!model.index(0, ID, group).data(IdentifierRole).isValid());
    }

    void identifierRoleOfNestedItems() {
        TestModel model(byParent());
        model.setItems(family());

        QCOMPARE(findByName(model, u"Root"_s).siblingAtColumn(0).data(IdentifierRole).toString(), u"i:1"_s);
        QCOMPARE(findByName(model, u"Grandchild"_s).siblingAtColumn(0).data(IdentifierRole).toString(), u"i:4"_s);
    }

    /**
     * A group and an item with the same key get different identifiers.
     */
    void identifierRoleOfGroupAndItemDoNotCollide() {
        TestModel model(byId(), byParentOrGroup());
        model.setItems({
            {.id = 1, .name = u"Item"_s},
            {.id = 2, .name = u"Grouped"_s, .group = u"1"_s},
        });

        QSet<QString> identifiers;
        for (int row = 0; row < model.rowCount(); ++row) {
            identifiers.insert(model.index(row, 0).data(IdentifierRole).toString());
        }
        QCOMPARE(identifiers, (QSet<QString> {u"i:1"_s, u"g:1"_s}));
    }

    void identifierRoleWithKeyExtractor() {
        TestModel model(byGroup());
        model.setKeyExtractor([](const Item& item) { return item.name; });
        model.setItems(groupedABA());
        QCOMPARE(model.index(0, 0, model.index(0, 0)).data(IdentifierRole).toString(), u"i:Alice"_s);
    }

    void identifierRoleIsEmptyWithoutKey() {
        TestModel model(byGroup());
        model.setKeyExtractor(nullptr);
        model.setItems(groupedABA());

        const auto group = model.index(0, 0);
        QCOMPARE(group.data(IdentifierRole).toString(), u"g:A"_s);
        QVERIFY(!model.index(0, 0, group).data(IdentifierRole).isValid());
    }

    // ── setItems ──

    void setItemsReplacesTree() {
        TestModel model(byParent());
        model.setItems(family());
        model.setItems({
            {.id = 9, .name = u"Zed"_s, .parentId = std::nullopt},
            {.id = 8, .name = u"Yan"_s, .parentId = 9},
        });

        QCOMPARE(model.getItems().size(), 2);
        QCOMPARE(childNames(model), (QStringList {u"Zed"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Yan"_s}));
        QList<const Item*> reached;
        collectItems(model, {}, reached);
        QCOMPARE(reached.size(), 2);
    }

    void setItemsReplacesGroups() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        model.setItems({
            {.id = 4, .name = u"Dave"_s, .group = u"C"_s},
        });

        QCOMPARE(childNames(model), (QStringList {u"C"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Dave"_s}));
    }

    void setItemsSameItemsTwice() {
        TestModel model(byGroup());
        model.setItems(groupedABA());
        model.setItems(groupedABA());

        QCOMPARE(childNames(model), (QStringList {u"A"_s, u"B"_s}));
        QCOMPARE(childNames(model, model.index(0, 0)), (QStringList {u"Alice"_s, u"Carol"_s}));
    }

    void setItemsEmitsOneReset() {
        TestModel model(byParent());
        QSignalSpy aboutToReset(&model, &QAbstractItemModel::modelAboutToBeReset);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy layout(&model, &QAbstractItemModel::layoutChanged);

        model.setItems(family());
        model.setItems({});

        QCOMPARE(aboutToReset.count(), 2);
        QCOMPARE(reset.count(), 2);
        QCOMPARE(inserted.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(layout.count(), 0);
    }

    void treeIsReadyWhenResetIsEmitted() {
        TestModel model(byParent());
        QStringList seen;
        connect(&model, &QAbstractItemModel::modelReset, this, [&] { seen = childNames(model, model.index(0, 0)); });

        model.setItems(family());
        QCOMPARE(seen, (QStringList {u"Child A"_s, u"Child B"_s}));
    }

    void persistentIndexesAreInvalidatedByReset() {
        TestModel model(byParent());
        model.setItems(family());
        const QPersistentModelIndex grandchild(findByName(model, u"Grandchild"_s));
        QVERIFY(grandchild.isValid());

        model.setItems(family());
        QVERIFY(!grandchild.isValid());
    }

    void persistentIndexFollowsSetData() {
        TestModel model(byParent());
        model.setItems(family());
        const QPersistentModelIndex age(findByName(model, u"Grandchild"_s).siblingAtColumn(AGE));

        QVERIFY(model.setData(age, 22));
        QVERIFY(age.isValid());
        QCOMPARE(age.data().toInt(), 22);
    }

    // Columns must be defined before items are set; this is enforced with a Q_ASSERT, which QTest cannot check.

    // ── Qt model contract ──

    void modelTesterGrouperLifecycle() {
        TestModel model(byGroup());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        model.setItems(groupedABA());
        QVERIFY(model.setData(model.index(0, AGE, model.index(0, 0)), 31));
        QVERIFY(!model.setData(model.index(0, AGE), 31));
        model.setItems({groupedABA().first()});
        model.setItems({});
        model.setItems({
            {.id = 1, .name = u"Loose"_s, .group = {}},
            {.id = 2, .name = u"Grouped"_s, .group = u"X"_s},
        });
        model.setItems(groupedABA());
    }

    void modelTesterParentLinkLifecycle() {
        TestModel model(byParent());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        model.setItems(family());
        QVERIFY(model.setData(findByName(model, u"Grandchild"_s).siblingAtColumn(AGE), 21));
        auto reversed = family();
        std::ranges::reverse(reversed);
        model.setItems(reversed);
        model.setItems({family().first()});
        model.setItems({});
        model.setItems({
            {.id = 2, .name = u"Orphan"_s, .parentId = 99},
            {.id = 3, .name = u"Child"_s, .parentId = 2},
        });
    }

    void modelTesterEmptyColumns() {
        Model model(byParent());
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setItems(family());
    }

    void modelTesterAllShapes_data() {
        QTest::addColumn<bool>("grouped");
        QTest::addColumn<QList<Item>>("items");

        auto ungrouped = groupedABA();
        for (auto& item: ungrouped) {
            item.group = QVariant();
        }
        auto reversedFamily = family();
        std::ranges::reverse(reversedFamily);
        QList<Item> chain;
        for (int i = 50; i >= 1; --i) {
            chain.append(
                {.id = i,
                 .name = QString::number(i),
                 .parentId = i == 1 ? std::nullopt : std::optional<IntegerPrimaryKey>(i - 1)}
            );
        }

        QTest::newRow("group: empty") << true << QList<Item> {};
        QTest::newRow("group: one item") << true << QList<Item> {groupedABA().first()};
        QTest::newRow("group: A, B, A") << true << groupedABA();
        QTest::newRow("group: all ungrouped") << true << ungrouped;
        QTest::newRow("group: loose and grouped") << true
                                                  << QList<Item> {
                                                         {.id = 1, .name = u"Grouped"_s, .group = u"A"_s},
                                                         {.id = 2, .name = u"Loose"_s, .group = {}},
                                                         {.id = 3, .name = u"Grouped too"_s, .group = u"A"_s},
                                                     };
        QTest::newRow("group: own group each") << true
                                               << QList<Item> {
                                                      {.id = 1, .name = u"One"_s, .group = 1},
                                                      {.id = 2, .name = u"Two"_s, .group = 2},
                                                      {.id = 3, .name = u"Three"_s, .group = 3},
                                                  };
        QTest::newRow("group: empty string key") << true
                                                 << QList<Item> {
                                                        {.id = 1, .name = u"Empty"_s, .group = QString()},
                                                        {.id = 2, .name = u"None"_s, .group = {}},
                                                    };
        QTest::newRow("group: mixed key types") << true
                                                << QList<Item> {
                                                       {.id = 1, .name = u"Int"_s, .group = 1},
                                                       {.id = 2, .name = u"String"_s, .group = u"1"_s},
                                                       {.id = 3, .name = u"Long"_s, .group = 1LL},
                                                   };

        QTest::newRow("parent: empty") << false << QList<Item> {};
        QTest::newRow("parent: family") << false << family();
        QTest::newRow("parent: reversed family") << false << reversedFamily;
        QTest::newRow("parent: deep chain") << false << chain;
        QTest::newRow("parent: orphans") << false
                                         << QList<Item> {
                                                {.id = 2, .name = u"Orphan"_s, .parentId = 99},
                                                {.id = 3, .name = u"Child"_s, .parentId = 2},
                                                {.id = 4, .name = u"Zero"_s, .parentId = 0},
                                            };
        QTest::newRow("parent: unsaved") << false
                                         << QList<Item> {
                                                {.id = -1, .name = u"New 1"_s, .parentId = std::nullopt},
                                                {.id = -1, .name = u"New 2"_s, .parentId = std::nullopt},
                                            };
        QTest::newRow("parent: self") << false
                                      << QList<Item> {
                                             {.id = 1, .name = u"Root"_s, .parentId = std::nullopt},
                                             {.id = 2, .name = u"Self"_s, .parentId = 2},
                                         };
        QTest::newRow("parent: loop") << false
                                      << QList<Item> {
                                             {.id = 1, .name = u"Root"_s, .parentId = std::nullopt},
                                             {.id = 2, .name = u"Loop A"_s, .parentId = 3},
                                             {.id = 3, .name = u"Loop B"_s, .parentId = 2},
                                         };
        QTest::newRow("parent: duplicate ids") << false
                                               << QList<Item> {
                                                      {.id = 1, .name = u"First"_s, .parentId = std::nullopt},
                                                      {.id = 1, .name = u"Second"_s, .parentId = std::nullopt},
                                                      {.id = 2, .name = u"Child"_s, .parentId = 1},
                                                  };
    }

    /**
     * Runs Qt's model checks on every shape: on reset, on dataChanged for every row, and when going back to empty.
     */
    void modelTesterAllShapes() {
        QFETCH(bool, grouped);
        QFETCH(QList<Item>, items);

        auto model = grouped ? std::make_unique<TestModel>(byGroup()) : std::make_unique<TestModel>(byParent());
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);

        model->setItems(items);
        checkRoundTrip(*model);

        QList<QPersistentModelIndex> ages;
        const std::function<void(const QModelIndex&)> collect = [&](const QModelIndex& parent) {
            for (int row = 0; row < model->rowCount(parent); ++row) {
                const auto index = model->index(row, 0, parent);
                if (model->itemAt(index) != nullptr) {
                    ages.append(index.siblingAtColumn(AGE));
                }
                collect(index);
            }
        };
        collect({});
        for (const auto& age: std::as_const(ages)) {
            QVERIFY(model->setData(age, 7));
        }

        model->setItems({});
        model->setItems(items);
    }
};

QTEST_GUILESS_MAIN(TestObjectTreeModel)
#include "object_tree_model_test.moc"
