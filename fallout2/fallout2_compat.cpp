#include "fallout2/fallout2_compat.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSet>

namespace Fallout2 {

namespace {

//! One player option in an export plan
struct ExportOption
{
    QString text;
    int msgId{0};
    PlayerOption::TargetType target{PlayerOption::TargetType::EndDialogue};
    QString targetNodeId;
};

//! One dialogue node in an export plan
struct ExportNode
{
    QString nodeId;
    QString speaker;
    QString replyText;
    QString procName;
    int replyId{0};
    QVector<ExportOption> options;
};

//! Everything the .msg and .ssl exports need, built the same way for both
struct ExportPlan
{
    QVector<ExportNode> nodes;
    QString entryProc;
    QStringList warnings;
};

QString sanitizeIdentifier(const QString& value)
{
    QString result;
    for (const QChar& c : value) {
        result.append(c.isLetterOrNumber() || c == QChar('_') ? c : QChar('_'));
    }
    if (result.isEmpty()) {
        result = QStringLiteral("Node");
    }
    if (result.at(0).isDigit()) {
        result.prepend(QChar('N'));
    }
    return result;
}

ExportPlan buildExportPlan(DialogueModel* model)
{
    ExportPlan plan;

    QSet<QString> usedProcs;
    const QStringList reserved = {
        "start", "talk_p_proc", "Node998", "Node999", "combat",
        "critter_p_proc", "destroy_p_proc", "look_at_p_proc",
        "description_p_proc", "use_skill_on_p_proc", "damage_p_proc",
        "map_enter_p_proc", "timed_event_p_proc"
    };
    for (const QString& name : reserved) {
        usedProcs.insert(name.toLower());
    }

    int nextId = 100;
    for (const QSharedPointer<Node>& node : model->allNodes()) {
        ExportNode exportNode;
        exportNode.nodeId = node->id();
        exportNode.speaker = node->speaker();

        const QString base = QStringLiteral("Node") + sanitizeIdentifier(node->id());
        QString procName = base;
        int suffix = 2;
        while (usedProcs.contains(procName.toLower())) {
            procName = base + QChar('_') + QString::number(suffix++);
        }
        usedProcs.insert(procName.toLower());
        exportNode.procName = procName;

        if (!node->dialogueText().trimmed().isEmpty()) {
            exportNode.replyText = node->dialogueText();
            exportNode.replyId = nextId++;
        } else {
            plan.warnings << QString("Node %1 has no text; its reply is skipped.").arg(node->id());
        }

        int optionIndex = 0;
        for (const PlayerOption& option : node->playerOptions()) {
            ++optionIndex;
            if (option.text.trimmed().isEmpty()) {
                plan.warnings << QString("Node %1 option %2 has no text; it is skipped.")
                    .arg(node->id()).arg(optionIndex);
                continue;
            }
            ExportOption exportOption;
            exportOption.text = option.text;
            exportOption.msgId = nextId++;
            exportOption.target = option.targetType;
            exportOption.targetNodeId = option.targetNodeId;
            exportNode.options.append(exportOption);
        }

        if (exportNode.replyId > 0 && exportNode.options.isEmpty()) {
            plan.warnings << QString("Node %1 has no player options; the dialogue ends after the line.")
                .arg(node->id());
        }

        plan.nodes.append(exportNode);
    }

    // The entry node is the first node that no option points at
    QSet<QString> targets;
    for (const ExportNode& node : plan.nodes) {
        for (const ExportOption& option : node.options) {
            if (option.target == PlayerOption::TargetType::Node && !option.targetNodeId.isEmpty()) {
                targets.insert(option.targetNodeId);
            }
        }
    }
    for (const ExportNode& node : plan.nodes) {
        if (!targets.contains(node.nodeId)) {
            plan.entryProc = node.procName;
            break;
        }
    }
    if (plan.entryProc.isEmpty() && !plan.nodes.isEmpty()) {
        plan.entryProc = plan.nodes.first().procName;
        plan.warnings << "Every node is a target, so the first node is used as the start.";
    }

    return plan;
}

QString procedureForNode(const ExportPlan& plan, const QString& nodeId)
{
    for (const ExportNode& node : plan.nodes) {
        if (node.nodeId == nodeId) {
            return node.procName;
        }
    }
    return QString();
}

bool writeExportFile(const QString& filePath, const QString& content, QString& error)
{
    QFile file(filePath);
    if (!file.open(QFile::WriteOnly | QFile::Text | QFile::Truncate)) {
        error = QString("Cannot write %1: %2").arg(filePath, file.errorString());
        return false;
    }

    QTextStream stream(&file);
    stream << content;
    stream.flush();
    file.close();

    if (file.error() != QFile::NoError) {
        error = QString("Cannot write %1: %2").arg(filePath, file.errorString());
        return false;
    }
    return true;
}

} // namespace

//! \brief Fallout 2 dialogue format compatibility layer
/*!
 * Handles importing/exporting Fallout 2 native dialogue resources.
 * Currently supports the .msg message format and .ssl script files
 * where specifications are verified.
 */
Fallout2Compat::Fallout2Compat(QObject* parent)
    : QObject(parent)
{
}

Fallout2Compat::~Fallout2Compat()
{
}

//! \brief Parse a Fallout 2 .msg message file
/*!
 * \param filePath Path to the .msg file
 * \return Parsed dialogue data, or empty if the format is not supported
 * \note The .msg format is a binary resource format used by Fallout 2
 *       for storing NPC dialogue and audio. Full parsing requires
 *       reverse-engineering the binary structure.
 */
QSharedPointer<MsgData> Fallout2Compat::parseMsgFile(const QString& filePath)
{
    QSharedPointer<MsgData> data = QSharedPointer<MsgData>(new MsgData());

    QFile file(filePath);
    if (!file.open(QFile::ReadOnly)) {
        qWarning() << "Cannot open .msg file:" << filePath;
        return nullptr;
    }

    // Read the entire file
    QByteArray fileData = file.readAll();
    file.close();

    // TODO: Implement actual .msg binary format parsing
    // The .msg format is proprietary and binary. Without documented
    // specification, we can only provide a basic skeleton.

    // For now, just store the raw data and warn
    data->rawData = fileData;
    data->filePath = filePath;
    data->parseSuccessful = false;
    data->warning = " .msg format parsing not yet implemented; raw binary stored";

    qWarning() << data->warning;
    return data;
}

//! \brief Write dialogue data to a Fallout 2 .msg message file
/*!
 * \param data The dialogue data to write
 * \param filePath Path where the .msg file will be written
 * \return true if the write was initiated (file saved), false on error
 * \note Writing to .msg requires proper binary format knowledge.
 *       Currently not implemented for safety.
 */
bool Fallout2Compat::writeMsgFile(const QSharedPointer<MsgData>& data, const QString& filePath)
{
    Q_UNUSED(data);
    Q_UNUSED(filePath);

    // TODO: Implement .msg binary format writing
    // Without verified binary format specification, writing could
    // corrupt original game resources.

    QMessageBox::warning(nullptr, "Not Implemented",
        "Writing .msg files is not yet implemented. "
        "Use the native .f2dialogue JSON format instead.");

    return false;
}

//! \brief Parse a Fallout 2 .ssl script source file
/*!
 * \param filePath Path to the .ssl file
 * \return Parsed script data, or empty if not supported
 * \note .ssl files contain Fallout 2 script source code. The format
 *       has been partially documented through modding community effort.
 */
QSharedPointer<SslData> Fallout2Compat::parseSslFile(const QString& filePath)
{
    QSharedPointer<SslData> data = QSharedPointer<SslData>(new SslData());

    QFile file(filePath);
    if (!file.open(QFile::ReadOnly)) {
        qWarning() << "Cannot open .ssl file:" << filePath;
        return nullptr;
    }

    QByteArray content = file.readAll();
    file.close();

    data->sourcePath = filePath;
    data->sourceText = QString::fromUtf8(content);

    // Try to extract basic script references
    // .ssl files use a C-like syntax with function calls
    // Look for common patterns
    QString text = QString::fromUtf8(content);

    // Extract script function calls (e.g., Talk(), Attack(), etc.)
    // Simple regex-like scanning for now
    int pos = 0;
    while ((pos = text.indexOf("Call:", pos)) != -1) {
        int end = text.indexOf("\n", pos);
        if (end == -1) end = text.length();
        QString callLine = text.mid(pos, end - pos).trimmed();
        data->scriptCalls.append(callLine);
        pos = end + 1;
    }

    // Warn about unsupported content
    if (!data->scriptCalls.isEmpty()) {
        qWarning() << "Parsed" << data->scriptCalls.count()
                   << "script calls from .ssl file";
    }

    data->parseSuccessful = !data->scriptCalls.isEmpty();
    return data;
}

//! \brief Get Fallout 2 resource references used by dialogue
/*!
 * \param dialogueNode The dialogue node to analyze
 * \return List of resource references (scripts, items, quests, etc.)
 */
QVector<QString> Fallout2Compat::getResourceReferences(const QSharedPointer<Node>& dialogueNode)
{
    QVector<QString> references;

    // Check comments for resource references
    QString comments = dialogueNode->comments();
    if (!comments.isEmpty()) {
        // Look for patterns like "REF: script_name" or "ITEM: item_id"
        QStringList lines = comments.split("\n", Qt::SkipEmptyParts);
        for (const auto& line : lines) {
            QString trimmed = line.trimmed();
            if (trimmed.startsWith("REF:")) {
                references.append(trimmed.mid(4).trimmed());
            } else if (trimmed.startsWith("ITEM:")) {
                references.append(trimmed.mid(5).trimmed());
            } else if (trimmed.startsWith("QUEST:")) {
                references.append(trimmed.mid(6).trimmed());
            }
        }
    }

    // Check dialogue text for message ID references (e.g., "msg_123")
    QString dialogue = dialogueNode->dialogueText();
    // Simple pattern: look for msg_ followed by numbers
    const QRegularExpression msgPattern("msg_\\d+");
    QRegularExpressionMatchIterator matchIt = msgPattern.globalMatch(dialogue);
    while (matchIt.hasNext()) {
        references.append(matchIt.next().captured(0));
    }

    return references;
}

//! \brief Validate Fallout 2 dialogue data against known constraints
/*!
 * \param data The dialogue data to validate
 * \return List of validation messages (errors, warnings, info)
 */
QStringList Fallout2Compat::validateMsgData(const QSharedPointer<MsgData>& data)
{
    QStringList issues;

    if (!data) {
        issues << "No data to validate";
        return issues;
    }

    if (data->parseSuccessful) {
        issues << "Parsing was marked successful (but may be incomplete)";
    } else {
        issues << data->warning;
    }

    // Check for raw data presence
    if (data->rawData.isEmpty()) {
        issues << "No raw .msg data found";
    }

    return issues;
}

//! \brief Convert Fallout 2 native data to the editor's JSON project format
/*!
 * \param msgData The parsed .msg data
 * \param sslData The parsed .ssl script data
 * \return JSON object compatible with the editor's .f2dialogue format,
 *         or empty JSON if conversion is not possible
 */
QJsonObject Fallout2Compat::convertToEditorFormat(
    const QSharedPointer<MsgData>& msgData,
    const QSharedPointer<SslData>& sslData)
{
    QJsonObject result;

    if (!msgData || !msgData->parseSuccessful) {
        result["conversionWarning"] = "Could not convert: .msg data not fully parsed";
        return result;
    }

    // Build a basic JSON structure from available data
    result["format"] = "fallout2-msg-conversion";
    result["conversionSuccessful"] = false;

    // If we have some data, at least mark the source
    if (msgData->rawData.size() > 0) {
        result["sourceFile"] = QFileInfo(msgData->filePath).fileName();
        result["rawDataSize"] = msgData->rawData.size();
    }

    // Add script references if available
    if (sslData && !sslData->scriptCalls.isEmpty()) {
        QJsonArray callsArray;
        for (const auto& call : sslData->scriptCalls) {
            callsArray.append(call);
        }
        result["scriptCalls"] = callsArray;
    }

    return result;
}

//! \brief Export the model text to a Fallout 2 .msg file
ExportResult Fallout2Compat::exportMsg(DialogueModel* model, const QString& filePath) const
{
    ExportResult result;

    if (!model) {
        result.error = "No dialogue model to export.";
        return result;
    }
    if (model->nodeCount() == 0) {
        result.error = "The project has no nodes to export.";
        return result;
    }
    if (filePath.isEmpty()) {
        result.error = "No file path was given.";
        return result;
    }

    const ExportPlan plan = buildExportPlan(model);
    result.warnings = plan.warnings;

    QString content;
    content += "# Fallout 2 dialogue text. Generated by the Fallout 2 Dialogue Editor.\n";
    content += "# Format: {message id}{audio file}{text}\n\n";

    auto addEntry = [&](int msgId, const QString& text, const QString& source) {
        QString line = text.simplified();
        if (line.contains(QChar('{')) || line.contains(QChar('}'))) {
            result.warnings << QString("%1: braces replaced in message %2.").arg(source).arg(msgId);
            line.replace(QChar('{'), QChar('('));
            line.replace(QChar('}'), QChar(')'));
        }
        content += QString("{%1}{}{%2}\n").arg(msgId).arg(line);
        ++result.entriesWritten;
    };

    for (const ExportNode& node : plan.nodes) {
        if (node.replyId > 0) {
            addEntry(node.replyId, node.replyText, "Node " + node.nodeId);
        }
        for (const ExportOption& option : node.options) {
            addEntry(option.msgId, option.text,
                     QString("Node %1 option").arg(node.nodeId));
        }
    }

    QString error;
    if (!writeExportFile(filePath, content, error)) {
        result.error = error;
        return result;
    }

    result.success = true;
    return result;
}

//! \brief Export the model as a Fallout 2 dialogue .ssl script
ExportResult Fallout2Compat::exportSsl(DialogueModel* model, const QString& filePath) const
{
    ExportResult result;

    if (!model) {
        result.error = "No dialogue model to export.";
        return result;
    }
    if (model->nodeCount() == 0) {
        result.error = "The project has no nodes to export.";
        return result;
    }
    if (filePath.isEmpty()) {
        result.error = "No file path was given.";
        return result;
    }

    const ExportPlan plan = buildExportPlan(model);
    result.warnings = plan.warnings;

    const QString baseName = QFileInfo(filePath).completeBaseName();
    QString scriptName = sanitizeIdentifier(baseName).toUpper();
    if (scriptName.isEmpty()) {
        scriptName = QStringLiteral("DIALOG");
    }
    const QString defineName = "SCRIPT_" + scriptName;

    QString content;
    content += "/*\n";
    content += " * Fallout 2 dialogue script. Generated by the Fallout 2 Dialogue Editor.\n";
    content += QString(" * Text file: %1.msg (both files must have the same name).\n").arg(baseName);
    content += " * Compile this file with the Fallout 2 script compiler.\n";
    content += " */\n\n";
    content += "#include \"..\\headers\\define.h\"\n";
    content += QString("#define NAME %1\n").arg(defineName);
    content += "#include \"..\\headers\\command.h\"\n\n";

    content += "procedure start;\n";
    content += "procedure talk_p_proc;\n";
    for (const ExportNode& node : plan.nodes) {
        content += QString("procedure %1;\n").arg(node.procName);
    }
    content += "procedure Node998; /* combat */\n";
    content += "procedure Node999; /* end dialogue */\n\n";

    content += "procedure start begin\nend\n\n";

    content += "procedure talk_p_proc begin\n";
    content += "    start_gdialog(NAME, self_obj, 4, -1, -1);\n";
    content += "    gsay_start;\n";
    if (!plan.entryProc.isEmpty()) {
        content += QString("    call %1;\n").arg(plan.entryProc);
    }
    content += "    gsay_end;\n";
    content += "    end_dialogue;\n";
    content += "end\n\n";

    for (const ExportNode& node : plan.nodes) {
        const QString comment = node.speaker.isEmpty()
            ? QString("Node %1").arg(node.nodeId)
            : QString("Node %1 - %2").arg(node.nodeId, node.speaker);
        content += QString("/* %1 */\n").arg(comment);
        content += QString("procedure %1 begin\n").arg(node.procName);

        if (node.replyId > 0) {
            content += QString("    gsay_reply(NAME, %1);\n").arg(node.replyId);
        }

        for (const ExportOption& option : node.options) {
            QString target;
            switch (option.target) {
            case PlayerOption::TargetType::Node: {
                target = procedureForNode(plan, option.targetNodeId);
                if (target.isEmpty()) {
                    target = QStringLiteral("Node999");
                    result.warnings << QString("Node %1 option %2 points to missing node %3; Node999 is used.")
                        .arg(node.nodeId, option.text, option.targetNodeId);
                }
                break;
            }
            case PlayerOption::TargetType::Combat:
                target = QStringLiteral("Node998");
                break;
            case PlayerOption::TargetType::EndDialogue:
                target = QStringLiteral("Node999");
                break;
            }
            content += QString("    gsay_option(NAME, %1, %2, NEUTRAL_REACTION);\n")
                .arg(option.msgId).arg(target);
        }

        content += "end\n\n";
        ++result.entriesWritten;
    }

    content += "procedure Node998 begin\n";
    content += "    /* This node always starts combat. Add the combat code for this NPC here. */\n";
    content += "end\n\n";
    content += "procedure Node999 begin\n";
    content += "    /* This node always ends the dialogue. */\n";
    content += "end\n";

    QString error;
    if (!writeExportFile(filePath, content, error)) {
        result.error = error;
        return result;
    }

    result.success = true;
    return result;
}

} // namespace Fallout2