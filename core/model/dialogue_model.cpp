#include "dialogue_model.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSet>

#include <algorithm>

#include <QDebug>

namespace Fallout2 {

DialogueModel::DialogueModel()
{
}

DialogueModel::~DialogueModel()
{
}

const QMap<QString, QVector<QString>>& DialogueModel::outgoingConnections() const
{
    return m_outgoingConnections;
}

//! \brief Add a node to the model; returns the node's ID (may be auto-generated)
/*!
 * If the node already has an ID, it is used as the map key.
 * If the node's ID is empty, a new unique ID is generated and assigned.
 * \return The ID used to store the node in the model.
 */
QString DialogueModel::addNode(QSharedPointer<Node> node)
{
    QString id;

    // Use the node's existing ID if it has one, otherwise generate a new one
    id = node->id();
    if (id.isEmpty()) {
        id = generateNodeId();
        node->setId(id);
    }

    // If the ID is already in use, make it unique
    int counter = 1;
    QString trialId = id;
    while (m_nodes.contains(trialId)) {
        trialId = QString("%1_%2").arg(id).arg(counter++);
    }
    id = trialId;
    node->setId(id);

    m_nodes[id] = node;
    node->setModel(this);
    rebuildConnections();
    return id;
}

bool DialogueModel::removeNode(const QString& nodeId)
{
    if (!m_nodes.contains(nodeId)) {
        return false;
    }

    // Drop every manual link that starts or ends at this node
    QSet<QString> kept;
    for (const QString& edge : m_manualConnections) {
        const int sep = edge.indexOf(QChar(0x1f));
        if (sep <= 0) {
            continue;
        }
        if (edge.left(sep) == nodeId || edge.mid(sep + 1) == nodeId) {
            continue;
        }
        kept.insert(edge);
    }
    m_manualConnections = kept;

    // Player options that pointed at this node now end the dialogue instead
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
        if (it.key() == nodeId || !it.value()) {
            continue;
        }
        QVector<PlayerOption> options = it.value()->playerOptions();
        bool changed = false;
        for (PlayerOption& option : options) {
            if (option.targetType == PlayerOption::TargetType::Node
                && option.targetNodeId == nodeId) {
                option.targetType = PlayerOption::TargetType::EndDialogue;
                option.targetNodeId.clear();
                changed = true;
            }
        }
        if (changed) {
            it.value()->setPlayerOptions(options);
        }
    }

    m_nodes.remove(nodeId);
    rebuildConnections();
    return true;
}

QSharedPointer<Node> DialogueModel::node(const QString& nodeId) const
{
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) {
        return *it;
    }
    return nullptr;
}

QVector<QSharedPointer<Node>> DialogueModel::allNodes() const
{
    QVector<QSharedPointer<Node>> result;
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        result.append(*it);
    }
    return result;
}

bool DialogueModel::connectNodes(const QString& fromId, const QString& toId)
{
    if (!m_nodes.contains(fromId) || !m_nodes.contains(toId)) {
        qWarning() << "Cannot connect nodes:" << fromId << "to" << toId << "- one or both nodes not found";
        return false;
    }
    if (fromId == toId) {
        return false;
    }
    if (m_outgoingConnections.value(fromId).contains(toId)) {
        return false;
    }
    m_manualConnections.insert(edgeKey(fromId, toId));
    rebuildConnections();
    return true;
}

bool DialogueModel::disconnectNodes(const QString& fromId, const QString& toId)
{
    bool changed = m_manualConnections.remove(edgeKey(fromId, toId));

    // An option that used this link no longer has a target: end the dialogue.
    QSharedPointer<Node> from = m_nodes.value(fromId);
    if (from) {
        QVector<PlayerOption> options = from->playerOptions();
        bool optionsChanged = false;
        for (PlayerOption& option : options) {
            if (option.targetType == PlayerOption::TargetType::Node
                && option.targetNodeId == toId) {
                option.targetType = PlayerOption::TargetType::EndDialogue;
                option.targetNodeId.clear();
                optionsChanged = true;
            }
        }
        if (optionsChanged) {
            from->setPlayerOptions(options);
            changed = true;
        }
    }

    rebuildConnections();
    return changed;
}

QVector<PlayerOption> DialogueModel::playerOptions(const QString& nodeId) const
{
    const QSharedPointer<Node> node = this->node(nodeId);
    return node ? node->playerOptions() : QVector<PlayerOption>();
}

bool DialogueModel::addPlayerOption(const QString& nodeId, const PlayerOption& option)
{
    const QSharedPointer<Node> node = this->node(nodeId);
    if (!node) {
        return false;
    }
    node->addPlayerOption(option);
    node->setHasUnsavedChanges(true);
    rebuildConnections();
    return true;
}

bool DialogueModel::removePlayerOption(const QString& nodeId, int index)
{
    const QSharedPointer<Node> node = this->node(nodeId);
    if (!node || !node->removePlayerOption(index)) {
        return false;
    }
    node->setHasUnsavedChanges(true);
    rebuildConnections();
    return true;
}

bool DialogueModel::setPlayerOption(const QString& nodeId, int index, const PlayerOption& option)
{
    const QSharedPointer<Node> node = this->node(nodeId);
    if (!node || !node->setPlayerOption(index, option)) {
        return false;
    }
    node->setHasUnsavedChanges(true);
    rebuildConnections();
    return true;
}

QString DialogueModel::edgeKey(const QString& fromId, const QString& toId)
{
    return fromId + QChar(0x1f) + toId;
}

void DialogueModel::rebuildConnections()
{
    m_outgoingConnections.clear();

    // Manual links stay in the connection map, even when no option uses them.
    for (const QString& edge : m_manualConnections) {
        const int sep = edge.indexOf(QChar(0x1f));
        if (sep <= 0) {
            continue;
        }
        const QString fromId = edge.left(sep);
        const QString toId = edge.mid(sep + 1);
        if (fromId == toId || !m_nodes.contains(fromId) || !m_nodes.contains(toId)) {
            continue;
        }
        QVector<QString>& targets = m_outgoingConnections[fromId];
        if (!targets.contains(toId)) {
            targets.append(toId);
        }
    }

    // Every option that points at a node creates an edge in the graph.
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        const QString& id = it.key();
        for (const PlayerOption& option : it.value()->playerOptions()) {
            if (option.targetType != PlayerOption::TargetType::Node) {
                continue;
            }
            if (option.targetNodeId == id || !m_nodes.contains(option.targetNodeId)) {
                continue;
            }
            QVector<QString>& targets = m_outgoingConnections[id];
            if (!targets.contains(option.targetNodeId)) {
                targets.append(option.targetNodeId);
            }
        }
    }
}

QString DialogueModel::destination(const QString& fromId) const
{
    if (!m_outgoingConnections.contains(fromId) || m_outgoingConnections[fromId].isEmpty()) {
        return {};
    }
    return m_outgoingConnections[fromId].first();
}

bool DialogueModel::hasNode(const QString& nodeId) const
{
    return m_nodes.contains(nodeId);
}

QString DialogueModel::generateNodeId()
{
    // Find the first free "node_N" name, so a loaded project can never
    // collide with a newly created node.
    for (int i = 0;; ++i) {
        const QString id = "node_" + QString::number(i);
        if (!m_nodes.contains(id)) {
            return id;
        }
    }
}

int DialogueModel::nodeCount() const
{
    return m_nodes.size();
}

const QVector<FloatNode>& DialogueModel::floatNodes() const
{
    return m_floatNodes;
}

void DialogueModel::setFloatNodes(const QVector<FloatNode>& floatNodes)
{
    m_floatNodes = floatNodes;
}

void DialogueModel::addFloatNode(const FloatNode& floatNode)
{
    m_floatNodes.append(floatNode);
}

bool DialogueModel::hasSkillCheck(const QString& name) const
{
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        if (it.value()->hasSkillCheck(name)) {
            return true;
        }
    }
    return false;
}

QString DialogueModel::title() const
{
    return m_title;
}

void DialogueModel::setTitle(const QString& title)
{
    m_title = title;
}

QJsonObject DialogueModel::toJson() const
{
    QJsonObject obj;
    if (!m_title.isEmpty()) {
        obj["title"] = m_title;
    }
    QJsonArray nodesArray;
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        nodesArray.append(it.value()->toJson());
    }
    obj["nodes"] = nodesArray;

    // Serialize manual connections only: option links are stored with the
    // options themselves, so they survive a save/load round trip.
    QMap<QString, QVector<QString>> manualByFrom;
    for (const QString& edge : m_manualConnections) {
        const int sep = edge.indexOf(QChar(0x1f));
        if (sep <= 0) {
            continue;
        }
        manualByFrom[edge.left(sep)].append(edge.mid(sep + 1));
    }

    QJsonArray connArray;
    for (auto it = manualByFrom.constBegin(); it != manualByFrom.constEnd(); ++it) {
        QJsonObject connObj;
        connObj["from"] = it.key();
        QJsonArray toArray;
        for (const QString& toId : it.value()) {
            toArray.append(toId);
        }
        connObj["to"] = toArray;
        connArray.append(connObj);
    }
    obj["connections"] = connArray;

    if (!m_floatNodes.isEmpty()) {
        QJsonArray floatArray;
        for (const FloatNode& floatNode : m_floatNodes) {
            QJsonObject floatObj;
            floatObj["name"] = floatNode.name;
            if (!floatNode.notes.isEmpty()) {
                floatObj["notes"] = floatNode.notes;
            }
            QJsonArray messageArray;
            for (const QString& message : floatNode.messages) {
                messageArray.append(message);
            }
            floatObj["messages"] = messageArray;
            floatArray.append(floatObj);
        }
        obj["floatNodes"] = floatArray;
    }
    return obj;
}

bool DialogueModel::fromJson(const QJsonObject& json)
{
    clear();
    m_title = json.value("title").toString();

    if (json.contains("nodes") && json["nodes"].isArray()) {
        const QJsonArray nodesArr = json["nodes"].toArray();
        for (const auto& nodeObj : nodesArr) {
            if (nodeObj.isObject()) {
                const QJsonObject no = nodeObj.toObject();
                auto node = QSharedPointer<Node>(new Node(no.value("id").toString()));
                node->fromJson(no);
                addNode(node);
            }
        }
    }

    if (json.contains("floatNodes") && json["floatNodes"].isArray()) {
        for (const QJsonValue& floatValue : json["floatNodes"].toArray()) {
            if (!floatValue.isObject()) {
                continue;
            }
            const QJsonObject floatObj = floatValue.toObject();
            FloatNode floatNode;
            floatNode.name = floatObj.value("name").toString();
            floatNode.notes = floatObj.value("notes").toString();
            for (const QJsonValue& message : floatObj.value("messages").toArray()) {
                floatNode.messages << message.toString();
            }
            m_floatNodes.append(floatNode);
        }
    }

    if (json.contains("connections") && json["connections"].isArray()) {
        const QJsonArray connArr = json["connections"].toArray();
        for (const auto& connObj : connArr) {
            if (connObj.isObject()) {
                QJsonObject co = connObj.toObject();
                QString fromId = co.value("from").toString();
                if (co.contains("to") && co["to"].isArray()) {
                    const QJsonArray toArr = co["to"].toArray();
                    for (const auto& toObj : toArr) {
                        if (toObj.isString()) {
                            connectNodes(fromId, toObj.toString());
                        }
                    }
                }
            }
        }
    }

    return true;
}

QStringList DialogueModel::validate() const
{
    QStringList issues;

    // Check for duplicate IDs
    QSet<QString> seenIds;
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        if (seenIds.contains(it.key())) {
            issues << QString("Duplicate node ID: %1").arg(it.key());
        } else {
            seenIds.insert(it.key());
        }
    }

    // Check for nodes with empty IDs
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        if (it.key().isEmpty()) {
            issues << "Node has empty ID";
        }
    }

    // Check for nodes with empty speaker
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        if (it.value()->speaker().isEmpty()) {
            issues << QString("Node %1 has empty speaker").arg(it.key());
        }
    }

    // Check for nodes with empty dialogue text
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        if (it.value()->dialogueText().isEmpty()) {
            issues << QString("Node %1 has empty dialogue text").arg(it.key());
        }
    }

    // Check player options
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        int index = 0;
        for (const PlayerOption& option : it.value()->playerOptions()) {
            const QString where = QString("Option %1 of node %2").arg(index + 1).arg(it.key());
            if (option.text.trimmed().isEmpty()) {
                issues << where + " has empty text";
            }
            if (option.targetType == PlayerOption::TargetType::Node) {
                if (option.targetNodeId.isEmpty()) {
                    issues << where + " has no target node";
                } else if (!m_nodes.contains(option.targetNodeId)
                           && !hasSkillCheck(option.targetNodeId)) {
                    issues << where + " points to missing node " + option.targetNodeId;
                }
            }
            ++index;
        }
    }

    // Check for missing destination connections
    for (auto it = m_outgoingConnections.constBegin(); it != m_outgoingConnections.constEnd(); ++it) {
        const auto& conns = it.value();
        for (const auto& connId : conns) {
            if (!m_nodes.contains(connId)) {
                issues << QString("Connection from %1 leads to missing node %2").arg(it.key()).arg(connId);
            }
        }
    }

    // Check for unreachable nodes (simplified)
    auto unreachable = findUnreachableNodes();
    for (const auto& id : unreachable) {
        issues << QString("Unreachable node: %1").arg(id);
    }

    return issues;
}

QVector<QString> DialogueModel::findUnreachableNodes() const
{
    QVector<QString> result;

    // Collect all destination IDs from connections
    QSet<QString> destIds;
    for (auto it = m_outgoingConnections.constBegin(); it != m_outgoingConnections.constEnd(); ++it) {
        for (const auto& connId : it.value()) {
            destIds.insert(connId);
        }
    }

    // All node IDs
    QSet<QString> allNodeIds;
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        allNodeIds.insert(it.key());
    }

    // Nodes that are destinations are reachable; nodes that are not destinations
    // but have outgoing connections could be entry points
    // Simplified: nodes with no incoming connections AND no outgoing connections are "unreachable"
    // (they're isolated)
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        const QString& id = it.key();
        // If this node is never a destination and has no outgoing connections, it's unreachable
        if (!destIds.contains(id) && m_outgoingConnections.value(id).isEmpty()) {
            result.append(id);
        }
    }

    return result;
}

QVector<QString> DialogueModel::findDuplicateIds() const
{
    QVector<QString> duplicates;
    QSet<QString> seen;
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it) {
        if (seen.contains(it.key())) {
            duplicates.append(it.key());
        } else {
            seen.insert(it.key());
        }
    }
    return duplicates;
}

void DialogueModel::clear()
{
    m_nodes.clear();
    m_outgoingConnections.clear();
    m_manualConnections.clear();
    m_floatNodes.clear();
    m_title.clear();
}

} // namespace Fallout2