#include "validation/validator.h"

#include <QDebug>
#include <QSet>

namespace Fallout2 {

//! \brief Validation diagnostics for dialogue graphs and resources
/*!
 * Checks for common dialogue graph issues including duplicate IDs,
 * missing references, unreachable nodes, invalid conditions, and
 * other problems that mod developers should fix before exporting.
 */
Validator::Validator(QObject* parent)
    : QObject(parent)
{
}

Validator::~Validator()
{
}

//! \brief Validate a dialogue model for common issues
/*!
 * \param model The dialogue model to validate
 * \return ValidationMessages containing errors, warnings, and info organized by category
 */
ValidationMessages Validator::validateModel(DialogueModel* model)
{
    ValidationMessages messages;

    if (!model) {
        messages.errors << "Validator: No model provided";
        return messages;
    }

    const QVector<QSharedPointer<Node>> nodes = model->allNodes();
    const QMap<QString, QVector<QString>>& connections = model->outgoingConnections();

    // 1. Check for duplicate node IDs
    const QVector<QString> duplicateIds = model->findDuplicateIds();
    for (const auto& id : duplicateIds) {
        messages.errors << QString("Duplicate node ID: %1").arg(id);
    }

    // 2-4. Check for empty IDs, empty speaker, and empty dialogue text
    for (const auto& node : nodes) {
        if (node->id().isEmpty()) {
            messages.errors << "Node has empty ID";
        }
        if (node->speaker().isEmpty()) {
            messages.warnings << QString("Node %1 has empty speaker").arg(node->id());
        }
        if (node->dialogueText().isEmpty()) {
            messages.errors << QString("Node %1 has empty dialogue text").arg(node->id());
        }
    }

    // 4b. Check player options: text and target node must be valid
    for (const auto& node : nodes) {
        const QVector<PlayerOption> options = node->playerOptions();
        for (int i = 0; i < options.size(); ++i) {
            const PlayerOption& option = options.at(i);
            const QString where = QString("Node %1 option %2").arg(node->id()).arg(i + 1);

            if (option.text.trimmed().isEmpty()) {
                messages.warnings << QString("%1 has empty text").arg(where);
            }

            if (option.targetType == PlayerOption::TargetType::Node) {
                if (option.targetNodeId.isEmpty()) {
                    messages.errors << QString("%1 has no target node").arg(where);
                } else if (!model->hasNode(option.targetNodeId)) {
                    messages.errors << QString("%1 points to missing node %2")
                        .arg(where, option.targetNodeId);
                }
            }
        }
    }

    // 5. Check for missing destination connections
    for (const auto& node : nodes) {
        const QString dest = model->destination(node->id());
        if (!dest.isEmpty() && !model->hasNode(dest)) {
            messages.errors << QString("Connection from %1 leads to missing node %2")
                .arg(node->id(), dest);
        }
    }

    // 6. Check for unreachable nodes
    const QVector<QString> unreachable = model->findUnreachableNodes();
    for (const auto& id : unreachable) {
        messages.warnings << QString("Unreachable node: %1").arg(id);
    }

    // Collect every node ID that is used as a connection target
    QSet<QString> destIds;
    for (auto it = connections.constBegin(); it != connections.constEnd(); ++it) {
        for (const auto& connId : it.value()) {
            destIds.insert(connId);
        }
    }

    // 7. Check for missing dialogue entry points: nodes that are never a
    //    destination and have no outgoing connections
    for (const auto& node : nodes) {
        const QString& id = node->id();
        if (!destIds.contains(id) && connections.value(id).isEmpty()) {
            messages.info << QString("Potential entry point (no incoming/outgoing): %1").arg(id);
        }
    }

    // 8. Check for dead-end branches (destination has no further outgoing connections)
    for (auto it = connections.constBegin(); it != connections.constEnd(); ++it) {
        const auto& conns = it.value();
        if (conns.isEmpty()) {
            continue;
        }
        const QString& toId = conns.first();
        if (connections.value(toId).isEmpty()) {
            messages.warnings << QString("Dead-end branch: from %1 to %2 (no further path)")
                .arg(it.key(), toId);
        }
    }

    // 9. Check for nodes with no connections at all (completely isolated)
    for (const auto& node : nodes) {
        const QString& id = node->id();
        if (connections.value(id).isEmpty() && !destIds.contains(id)) {
            messages.info << QString("Isolated node (no connections): %1").arg(id);
        }
    }

    return messages;
}

//! \brief Validate Fallout 2 specific format data
/*!
 * \param msgData Parsed .msg data (or nullptr if not applicable)
 * \param sslData Parsed .ssl data (or nullptr if not applicable)
 * \return Fallout 2 specific validation messages
 */
ValidationMessages Validator::validateFallout2Data(
    const QSharedPointer<MsgData>& msgData,
    const QSharedPointer<SslData>& sslData)
{
    ValidationMessages messages;

    if (msgData) {
        Fallout2Compat compat;
        const QStringList msgIssues = compat.validateMsgData(msgData);
        for (const auto& issue : msgIssues) {
            messages.errors << QString("Fallout 2 .msg: %1").arg(issue);
        }
    }

    if (sslData) {
        if (sslData->scriptCalls.isEmpty()) {
            messages.warnings << "Fallout 2 .ssl: No script calls detected (file may be empty or format changed)";
        } else {
            messages.info << QString("Fallout 2 .ssl: %1 script call(s) detected").arg(sslData->scriptCalls.size());
        }
    }

    return messages;
}

} // namespace Fallout2
