/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "family_tree_window_graph_model.h"

#include "database/name/names.h"
#include "family_tree_window_ancestor_model.h"
#include "widgets/formatted_identifier_delegate.h"

#include <QtNodes/StyleCollection>
#include <algorithm>
#include <ranges>

using namespace Qt::StringLiterals;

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

FamilyTreeWindowGraphModel::FamilyTreeWindowGraphModel(
    IntegerPrimaryKey person,
    const QList<ParentKinds::Values>& parentKinds
) {
    this->sourceModel_ = new FamilyTreeWindowAncestorModel(person, parentKinds, this);

    connect(sourceModel_, &QAbstractItemModel::modelReset, this, [this] {
        rebuild();
        Q_EMIT this->modelReset();
    });

    rebuild();
}

QtNodes::NodeFlags FamilyTreeWindowGraphModel::nodeFlags(NodeId nodeId) const {
    Q_UNUSED(nodeId);
    return QtNodes::NoFlags;
}

std::unordered_set<NodeId> FamilyTreeWindowGraphModel::allNodeIds() const {
    std::unordered_set<NodeId> result;
    for (const auto& id: names_ | std::views::keys) {
        result.insert(id);
    }
    return result;
}

std::unordered_set<ConnectionId> FamilyTreeWindowGraphModel::allConnectionIds(NodeId nodeId) const {
    auto result = connections(nodeId, PortType::In, 0);
    result.merge(connections(nodeId, PortType::Out, 0));
    return result;
}

std::unordered_set<ConnectionId>
FamilyTreeWindowGraphModel::connections(NodeId nodeId, PortType portType, PortIndex index) const {
    Q_UNUSED(index);
    std::unordered_set<ConnectionId> result;
    for (const auto& connection: connections_) {
        const auto end = portType == PortType::In ? connection.inNodeId : connection.outNodeId;
        if (end == nodeId) {
            result.insert(connection);
        }
    }
    return result;
}

bool FamilyTreeWindowGraphModel::connectionExists(const ConnectionId connectionId) const {
    return connections_.contains(connectionId);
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
    return names_.contains(nodeId);
}

QVariant FamilyTreeWindowGraphModel::nodeData(NodeId nodeId, NodeRole role) const {
    switch (role) {
        case NodeRole::Type:
            return u"Person"_s;
        case NodeRole::Position: {
            const auto geometry = geometry_.find(nodeId);
            return geometry == geometry_.end() ? QPointF() : geometry->second.pos;
        }
        case NodeRole::Size: {
            const auto geometry = geometry_.find(nodeId);
            return geometry == geometry_.end() ? QSize() : geometry->second.size;
        }
        case NodeRole::CaptionVisible:
            return true;
        case NodeRole::Caption: {
            // TODO: show more data here.
            const auto id = format_id(FormattedIdentifierDelegate::PERSON, nodeId);
            return u"%1 (%2)"_s.arg(personName(nodeId), id);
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
            geometry_[nodeId].pos = value.value<QPointF>();
            Q_EMIT this->nodePositionUpdated(nodeId);
            return true;
        }
        case NodeRole::Size: {
            geometry_[nodeId].size = value.value<QSize>();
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
                return u"Child"_s;
            } else {
                return u"Parents"_s;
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
    return static_cast<NodeId>(names_.size());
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

QString FamilyTreeWindowGraphModel::personName(const NodeId nodeId) const {
    const auto name = names_.find(nodeId);
    return name == names_.end() ? QString() : name->second;
}

void FamilyTreeWindowGraphModel::rebuild() {
    names_.clear();
    connections_.clear();
    geometry_.clear();

    std::optional<NodeId> root;
    std::unordered_map<NodeId, QList<NodeId>> parentsOf;
    for (const auto& ancestor: sourceModel_->getItems()) {
        const auto id = static_cast<NodeId>(ancestor.personId);
        names_.try_emplace(
            id,
            construct_display_name(ancestor.titles, ancestor.givenNames, ancestor.prefix, ancestor.surname)
        );
        if (ancestor.childId) {
            const auto child = static_cast<NodeId>(*ancestor.childId);
            connections_.insert(create(id, child));
            parentsOf[child].append(id);
        } else {
            root = id;
        }
    }
    if (!root) {
        return;
    }

    // The generation of a person is their shortest distance to the root.
    // TODO: use a proper layout algorithm for this.
    QList<QList<NodeId>> generations {{*root}};
    std::unordered_set<NodeId> placed {*root};
    while (true) {
        QList<NodeId> next;
        for (const auto child: std::as_const(generations.last())) {
            for (const auto parent: std::as_const(parentsOf[child])) {
                if (placed.insert(parent).second) {
                    next.append(parent);
                }
            }
        }
        if (next.isEmpty()) {
            break;
        }
        generations.append(next);
    }

    for (qsizetype generation = 0; generation < generations.size(); ++generation) {
        auto nodes = generations[generation];
        std::ranges::sort(nodes);
        const double middle = static_cast<double>(nodes.size() - 1) / 2;
        for (qsizetype index = 0; index < nodes.size(); ++index) {
            geometry_[nodes[index]].pos = QPointF(300 * (static_cast<double>(index) - middle), -150.0 * generation);
        }
    }
}
