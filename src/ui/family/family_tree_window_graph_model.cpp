/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "family_tree_window_graph_model.h"

#include "family_tree_window_ancestor_model.h"
#include "widgets/formatted_identifier_delegate.h"

#include <QtNodes/StyleCollection>

namespace {
ConnectionId create(NodeId out, NodeId in) {
    return {
        .outNodeId = out,
        .outPortIndex = 0,
        .inNodeId = in,
        .inPortIndex = 0,
    };
}
}

FamilyTreeWindowGraphModel::FamilyTreeWindowGraphModel(IntegerPrimaryKey person) {
    this->sourceModel_ = new FamilyTreeWindowAncestorModel(person, this);

    connect(sourceModel_, &QAbstractItemModel::modelReset, this, [this] {
        Q_EMIT this->modelReset();
        calculateNodePositions();
    });

    calculateNodePositions();
}

QtNodes::NodeFlags FamilyTreeWindowGraphModel::nodeFlags(NodeId nodeId) const {
    Q_UNUSED(nodeId);
    return QtNodes::NoFlags;
}

std::unordered_set<NodeId> FamilyTreeWindowGraphModel::allNodeIds() const {
    std::unordered_set<NodeId> result;
    for (int row = 0; row < sourceModel_->rowCount(); ++row) {
        result.insert(sourceModel_->index(row, FamilyTreeWindowAncestorModel::CHILD_ID).data().toUInt());
    }
    return result;
}

std::unordered_set<ConnectionId> FamilyTreeWindowGraphModel::allConnectionIds(NodeId nodeId) const {
    const std::unordered_set<ConnectionId> result;

    auto inNodes = connections(nodeId, PortType::In, 0);
    auto outNodes = connections(nodeId, PortType::Out, 0);
    inNodes.merge(outNodes);

    return inNodes;
}

std::unordered_set<ConnectionId>
FamilyTreeWindowGraphModel::connections(NodeId nodeId, PortType portType, PortIndex index) const {
    std::unordered_set<ConnectionId> result;
    Q_UNUSED(index);
    if (portType == PortType::In) {
        auto matches = sourceModel_->match(
            sourceModel_->index(0, FamilyTreeWindowAncestorModel::CHILD_ID),
            Qt::DisplayRole,
            nodeId,
            -1
        );
        for (const auto matchedIndex: std::as_const(matches)) {
            const auto fatherData =
                sourceModel_->index(matchedIndex.row(), FamilyTreeWindowAncestorModel::FATHER_ID).data();
            if (!fatherData.isNull()) {
                result.insert(create(fatherData.toUInt(), nodeId));
            }
            const auto motherData =
                sourceModel_->index(matchedIndex.row(), FamilyTreeWindowAncestorModel::MOTHER_ID).data();
            if (!motherData.isNull()) {
                result.insert(create(motherData.toUInt(), nodeId));
            }
        }
    } else if (portType == PortType::Out) {
        auto fatherMatches = sourceModel_->match(
            sourceModel_->index(0, FamilyTreeWindowAncestorModel::FATHER_ID),
            Qt::DisplayRole,
            nodeId,
            -1
        );
        for (const auto matchedIndex: std::as_const(fatherMatches)) {
            const auto childData =
                sourceModel_->index(matchedIndex.row(), FamilyTreeWindowAncestorModel::CHILD_ID).data();
            result.insert(create(nodeId, childData.toUInt()));
        }
        auto motherMatches = sourceModel_->match(
            sourceModel_->index(0, FamilyTreeWindowAncestorModel::MOTHER_ID),
            Qt::DisplayRole,
            nodeId,
            -1
        );
        for (const auto matchedIndex: std::as_const(motherMatches)) {
            const auto childData =
                sourceModel_->index(matchedIndex.row(), FamilyTreeWindowAncestorModel::CHILD_ID).data();
            result.insert(create(nodeId, childData.toUInt()));
        }
    }

    return result;
}

bool FamilyTreeWindowGraphModel::connectionExists(const ConnectionId connectionId) const {
    auto matches = sourceModel_->match(
        sourceModel_->index(0, FamilyTreeWindowAncestorModel::CHILD_ID),
        Qt::DisplayRole,
        connectionId.inNodeId,
        -1
    );

    return std::ranges::any_of(matches, [&](const QModelIndex& matchedIndex) {
        const auto fatherData =
            sourceModel_->index(matchedIndex.row(), FamilyTreeWindowAncestorModel::FATHER_ID).data();
        const auto motherData =
            sourceModel_->index(matchedIndex.row(), FamilyTreeWindowAncestorModel::MOTHER_ID).data();
        return (!fatherData.isNull() && fatherData.toUInt() == connectionId.outNodeId) ||
               (!motherData.isNull() && motherData.toUInt() == connectionId.outNodeId);
    });
}


bool FamilyTreeWindowGraphModel::connectionPossible(const ConnectionId connectionId) const {
    Q_UNUSED(connectionId);
    return false;
}

bool FamilyTreeWindowGraphModel::detachPossible(const ConnectionId connectionId) const {
    Q_UNUSED(connectionId);
    return false;
}

bool FamilyTreeWindowGraphModel::nodeExists(const NodeId nodeId) const {
    const auto matches = findByChildId(nodeId);
    return !matches.isEmpty();
}

QVariant FamilyTreeWindowGraphModel::nodeData(NodeId nodeId, NodeRole role) const {
    switch (role) {
        case NodeRole::Type:
            return QStringLiteral("Person");
        case NodeRole::Position:
            return _nodeGeometryData[nodeId].pos;
        case NodeRole::Size:
            return _nodeGeometryData[nodeId].size;
        case NodeRole::CaptionVisible:
            return true;
        case NodeRole::Caption: {
            // TODO: show more data here.
            auto index = findByChildId(nodeId);
            const auto name =
                sourceModel_->index(index.first().row(), FamilyTreeWindowAncestorModel::DISPLAY_NAME).data().toString();
            const auto id = format_id(FormattedIdentifierDelegate::PERSON, nodeId);
            return QStringLiteral("%1 (%2)").arg(name, id);
        }
        case NodeRole::Style:
            return QtNodes::StyleCollection::nodeStyle().toJson().toVariantMap();
        case NodeRole::InPortCount:
        case NodeRole::OutPortCount:
            return 1;
        case NodeRole::InternalData:
        case NodeRole::Widget:
        default:
            return {};
    }
}

bool FamilyTreeWindowGraphModel::setNodeData(NodeId nodeId, NodeRole role, QVariant value) {
    switch (role) {
        case NodeRole::Position: {
            _nodeGeometryData[nodeId].pos = value.value<QPointF>();
            Q_EMIT this->nodePositionUpdated(nodeId);
            return true;
        }
        case NodeRole::Size: {
            _nodeGeometryData[nodeId].size = value.value<QSize>();
            return true;
        }
        case NodeRole::CaptionVisible:
        case NodeRole::Caption:
        case NodeRole::Style:
        case NodeRole::InternalData:
        case NodeRole::InPortCount:
        case NodeRole::OutPortCount:
        case NodeRole::Widget:
        case NodeRole::Type:
        default:
            return false;
    }
}

QVariant FamilyTreeWindowGraphModel::portData(NodeId nodeId, PortType portType, PortIndex index, PortRole role) const {
    Q_UNUSED(index);
    Q_UNUSED(nodeId);
    switch (role) {
        case PortRole::Data:
        case PortRole::DataType:
        default:
            return {};
        case PortRole::ConnectionPolicyRole:
            return QVariant::fromValue(ConnectionPolicy::Many);
        case PortRole::CaptionVisible:
            return true;
        case PortRole::Caption: {
            if (portType == PortType::Out) {
                return QStringLiteral("Child");
            } else {
                return QStringLiteral("Parents");
            }
        }
    }
}

bool FamilyTreeWindowGraphModel::setPortData(
    NodeId nodeId,
    PortType portType,
    PortIndex index,
    const QVariant& value,
    PortRole role
) {
    Q_UNUSED(nodeId);
    Q_UNUSED(portType);
    Q_UNUSED(index);
    Q_UNUSED(value);
    Q_UNUSED(role);

    return false;
}

NodeId FamilyTreeWindowGraphModel::newNodeId() {
    return sourceModel_->rowCount();
}

NodeId FamilyTreeWindowGraphModel::addNode(const QString nodeType) {
    Q_UNUSED(nodeType);
    return newNodeId();
}

void FamilyTreeWindowGraphModel::addConnection(const ConnectionId connectionId) {
    Q_UNUSED(connectionId);
}

bool FamilyTreeWindowGraphModel::deleteConnection(const ConnectionId connectionId) {
    Q_UNUSED(connectionId);
    return false;
}

bool FamilyTreeWindowGraphModel::deleteNode(const NodeId nodeId) {
    Q_UNUSED(nodeId);
    return false;
}

QModelIndexList FamilyTreeWindowGraphModel::findByChildId(NodeId childId) const {
    // TODO: should we support multiple parents somehow?
    const auto start = sourceModel_->index(0, FamilyTreeWindowAncestorModel::CHILD_ID);
    return sourceModel_->match(start, Qt::DisplayRole, childId);
}

void FamilyTreeWindowGraphModel::calculateNodePositions() const {
    // TODO: use a proper algorithm for this.
    // TODO: do not do a double pass.
    QMap<int, QList<NodeId>> levelToNodes;
    for (int row = 0; row < sourceModel_->rowCount(); ++row) {
        const auto nodeId = sourceModel_->index(row, FamilyTreeWindowAncestorModel::CHILD_ID).data().toUInt();
        const auto level = sourceModel_->index(row, FamilyTreeWindowAncestorModel::LEVEL).data().toInt();
        const auto yValue = (level - 1) * 150;
        _nodeGeometryData[nodeId].pos.setY(-yValue);
        levelToNodes[level].append(nodeId);
    }

    for (int level = 1; level <= levelToNodes.count(); ++level) {
        auto nodes = levelToNodes[level];
        std::ranges::sort(nodes);
        for (int nodeIndex = 0; nodeIndex < nodes.count(); ++nodeIndex) {
            const NodeId nodeId = nodes[nodeIndex];
            const double dIndex = nodeIndex;
            const int max = static_cast<int>(nodes.count()) - 1;
            // NOLINTNEXTLINE(bugprone-integer-division)
            const double centeredIndex = dIndex - (max / 2) + (nodes.count() % 2 ? 0 : -0.5);
            const double xValue = 300 * centeredIndex;
            _nodeGeometryData[nodeId].pos.setX(xValue);
        }
    }
}
