#pragma once

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QSharedPointer>
#include <QVector>
#include "node.h"

namespace Fallout2 {

//! The central model holding all dialogue nodes and their connections.
//! GUI observes this model; it is independent of Qt's QGraphicsView framework
//! so it can be tested headlessly.
class DialogueModel
{
public:
    DialogueModel();
    ~DialogueModel();

    //! Add a node to the model; returns the node's ID (may be auto-generated)
    QString addNode(QSharedPointer<Node> node);

    //! Remove a node by ID; returns true if found and removed
    bool removeNode(const QString& nodeId);

    //! Get a node by ID; returns nullptr if not found
    QSharedPointer<Node> node(const QString& nodeId) const;

    //! Get all nodes
    QVector<QSharedPointer<Node>> allNodes() const;

    //! Connect two nodes: this node's output goes to target's input
    bool connectNodes(const QString& fromId, const QString& toId);

    //! Disconnect two nodes (also clears player options that used this link)
    bool disconnectNodes(const QString& fromId, const QString& toId);

    //! Player options of a node, or an empty list when the node is missing
    QVector<PlayerOption> playerOptions(const QString& nodeId) const;

    //! Append a player option to a node and refresh the connection map
    bool addPlayerOption(const QString& nodeId, const PlayerOption& option);

    //! Remove the option at \p index from a node
    bool removePlayerOption(const QString& nodeId, int index);

    //! Replace the option at \p index on a node
    bool setPlayerOption(const QString& nodeId, int index, const PlayerOption& option);

    //! Get destination of an outgoing connection from a node
    QString destination(const QString& fromId) const;

    //! Check if a node ID exists
    bool hasNode(const QString& nodeId) const;

    //! Auto-generate a unique node ID
    QString generateNodeId();

    //! Node count
    int nodeCount() const;

    //! Remove all nodes and connections
    void clear();

    //! Read-only access to the connection map (fromId -> list of target IDs)
    const QMap<QString, QVector<QString>>& outgoingConnections() const;

    //! Serialization: export all nodes and connections to JSON
    QJsonObject toJson() const;

    //! Deserialization: populate from JSON
    bool fromJson(const QJsonObject& json);

    //! Validation: check model integrity, returns list of messages
    QStringList validate() const;

    //! Find unreachable nodes from the start node(s)
    QVector<QString> findUnreachableNodes() const;

    //! Find duplicate node IDs
    QVector<QString> findDuplicateIds() const;

private:
    //! Rebuild m_outgoingConnections from manual links and player options
    void rebuildConnections();

    //! Link key "from\x1f to" for the manual-connection set
    static QString edgeKey(const QString& fromId, const QString& toId);

    QMap<QString, QSharedPointer<Node>> m_nodes;
    // Derived: fromId -> [toId1, toId2, ...]
    QMap<QString, QVector<QString>> m_outgoingConnections;
    // Links created by hand (Connect Selected, drag, legacy project files)
    QSet<QString> m_manualConnections;
};

} // namespace Fallout2