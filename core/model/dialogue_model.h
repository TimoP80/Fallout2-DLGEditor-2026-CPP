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

//! \brief One float message node of an FMF file
/*!
 * A float node is not part of a conversation. The NPC says one of its
 * lines at random, so the export writes `floater_rand(first,last)`.
 */
struct FloatNode
{
    QString name;         //!< Node name, e.g. "Wstr4_generic"
    QString notes;        //!< Developer notes
    QStringList messages; //!< The float lines
};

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

    //! All float message nodes of the project
    const QVector<FloatNode>& floatNodes() const;

    //! Replace all float message nodes
    void setFloatNodes(const QVector<FloatNode>& floatNodes);

    //! Append one float message node
    void addFloatNode(const FloatNode& floatNode);

    //! True when a skill check with this name is on any node
    bool hasSkillCheck(const QString& name) const;

    //! Remove all nodes and connections
    void clear();

    //! Project title, or an empty string
    QString title() const;

    //! Set the project title
    void setTitle(const QString& title);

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
    // Float message nodes; they have no connections
    QVector<FloatNode> m_floatNodes;
    // Optional project title
    QString m_title;
};

} // namespace Fallout2