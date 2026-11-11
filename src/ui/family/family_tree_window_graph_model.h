/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include "database/event/event_roles.h"
#include "database/schema.h"

#include <QPointF>
#include <QSizeF>
#include <QtNodes/AbstractGraphModel>
#include <unordered_map>
#include <unordered_set>

using QtNodes::ConnectionId;
using QtNodes::ConnectionPolicy;
using QtNodes::NodeFlag;
using QtNodes::NodeId;
using QtNodes::NodeRole;
using QtNodes::PortIndex;
using QtNodes::PortRole;
using QtNodes::PortType;

class FamilyTreeWindowAncestorModel;

struct NodeGeometryData {
    QSize size;
    QPointF pos;
};

/**
 * The ancestors of a person as a graph: a node per person, a connection from each parent to their child.
 */
class FamilyTreeWindowGraphModel : public QtNodes::AbstractGraphModel {
    Q_OBJECT

public:
    FamilyTreeWindowGraphModel(IntegerPrimaryKey person, const QList<ParentKinds::Values>& parentKinds);

    [[nodiscard]] QtNodes::NodeFlags nodeFlags(NodeId nodeId) const override;

    std::unordered_set<NodeId> allNodeIds() const override;
    std::unordered_set<ConnectionId> allConnectionIds(NodeId nodeId) const override;

    std::unordered_set<ConnectionId> connections(NodeId nodeId, PortType portType, PortIndex index) const override;

    bool connectionExists(ConnectionId connectionId) const override;
    bool connectionPossible(ConnectionId connectionId) const override;
    bool detachPossible(ConnectionId /*connectionId*/ /*unused*/) const override;
    bool nodeExists(NodeId nodeId) const override;
    QVariant nodeData(NodeId nodeId, NodeRole role) const override;
    bool setNodeData(NodeId nodeId, NodeRole role, QVariant value) override;

    QVariant portData(NodeId nodeId, PortType portType, PortIndex index, PortRole role) const override;
    bool setPortData(NodeId nodeId, PortType portType, PortIndex index, const QVariant& value, PortRole role) override;

    // Unused.
    NodeId newNodeId() override;
    NodeId addNode(QString nodeType) override;
    void addConnection(ConnectionId connectionId) override;
    bool deleteConnection(ConnectionId connectionId) override;
    bool deleteNode(NodeId nodeId) override;

    /**
     * The display name of a person in the graph.
     */
    [[nodiscard]] QString personName(NodeId nodeId) const;

private:
    FamilyTreeWindowAncestorModel* sourceModel_;
    std::unordered_map<NodeId, QString> names_;
    std::unordered_set<ConnectionId> connections_;
    std::unordered_map<NodeId, NodeGeometryData> geometry_;

    /**
     * Rebuilds the nodes, connections and positions from the ancestor model.
     */
    void rebuild();
};
