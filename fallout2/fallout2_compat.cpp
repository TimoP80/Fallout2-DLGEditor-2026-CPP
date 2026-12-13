#include "fallout2/fallout2_compat.h"

#include <QDateTime>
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
    PlayerOption::Reaction reaction{PlayerOption::Reaction::Neutral};
    QString targetNodeId;
};

//! One dialogue node in an export plan
struct ExportNode
{
    QString nodeId;
    QString speaker;
    QString notes;
    QString replyText;
    QString procName;
    int replyId{0};
    QVector<ExportOption> options;
};

//! One float message node in an export plan
struct ExportFloat
{
    QString procName;
    QString notes;
    QStringList messages;
    QVector<int> msgIds;
};

//! One skill check in an export plan
struct ExportSkillCheck
{
    QString procName;
    int skillNumber{0};
    int difficultyModifier{0};
    QString successProc;
    QString failureProc;
};

//! Make text safe for a `//` comment line: every line gets its own prefix
QString commentText(const QString& text)
{
    QString line = text;
    line.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    line.replace(QChar('\r'), QChar('\n'));
    line.replace(QStringLiteral("\n"), QStringLiteral("\n// "));
    return line;
}

//! Everything the .msg and .ssl exports need, built the same way for both
struct ExportPlan
{
    QVector<ExportFloat> floats;
    QVector<ExportNode> nodes;
    QVector<ExportSkillCheck> skillChecks;
    QString entryProc;
    QStringList warnings;
};

QString procedureForNode(const ExportPlan& plan, const QString& nodeId);

QString sanitizeIdentifier(const QString& value, bool prefixDigitName = true)
{
    QString result;
    for (const QChar& c : value) {
        result.append(c.isLetterOrNumber() || c == QChar('_') ? c : QChar('_'));
    }
    if (result.isEmpty()) {
        result = QStringLiteral("Node");
    }
    if (prefixDigitName && result.at(0).isDigit()) {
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

    // Skill check names become procedures too, so a node must not take one
    for (const QSharedPointer<Node>& node : model->allNodes()) {
        for (const SkillCheck& check : node->skillChecks()) {
            if (!check.name.trimmed().isEmpty()) {
                usedProcs.insert(sanitizeIdentifier(check.name).toLower());
            }
        }
    }

    int nextId = 100;

    // Float nodes come first: their message IDs and procedures are written first
    for (const FloatNode& floatNode : model->floatNodes()) {
        if (floatNode.messages.isEmpty()) {
            plan.warnings << QString("Float node %1 has no messages; it is skipped.")
                .arg(floatNode.name);
            continue;
        }
        ExportFloat exportFloat;
        exportFloat.notes = floatNode.notes;
        exportFloat.messages = floatNode.messages;
        const QString base = sanitizeIdentifier(floatNode.name);
        exportFloat.procName = base;
        int suffix = 2;
        while (usedProcs.contains(exportFloat.procName.toLower())) {
            exportFloat.procName = base + QChar('_') + QString::number(suffix++);
        }
        usedProcs.insert(exportFloat.procName.toLower());
        for (int i = 0; i < floatNode.messages.size(); ++i) {
            exportFloat.msgIds.append(nextId++);
        }
        plan.floats.append(exportFloat);
    }

    for (const QSharedPointer<Node>& node : model->allNodes()) {
        ExportNode exportNode;
        exportNode.nodeId = node->id();
        exportNode.speaker = node->speaker();
        exportNode.notes = node->comments();

        // A node ID keeps its name. The "Node" prefix makes a procedure name, also
        // for IDs that start with a digit ("1" becomes "Node1").
        const QString idPart = sanitizeIdentifier(node->id(), false);
        const QString base = idPart.startsWith(QStringLiteral("Node"), Qt::CaseInsensitive)
            ? idPart
            : QStringLiteral("Node") + idPart;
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
            exportOption.reaction = option.reaction;
            exportOption.targetNodeId = option.targetNodeId;
            exportNode.options.append(exportOption);
        }

        if (exportNode.replyId > 0 && exportNode.options.isEmpty()) {
            plan.warnings << QString("Node %1 has no player options; the dialogue ends after the line.")
                .arg(node->id());
        }

        plan.nodes.append(exportNode);
    }

    // Skill checks point at nodes, so resolve their targets now that the nodes are known
    for (const QSharedPointer<Node>& node : model->allNodes()) {
        for (const SkillCheck& check : node->skillChecks()) {
            if (check.name.trimmed().isEmpty()) {
                plan.warnings << QString("Node %1 has a skill check without a name.").arg(node->id());
                continue;
            }
            ExportSkillCheck exportCheck;
            exportCheck.procName = sanitizeIdentifier(check.name);
            exportCheck.skillNumber = check.skillNumber;
            exportCheck.difficultyModifier = check.difficultyModifier;
            exportCheck.successProc = procedureForNode(plan, check.successTarget);
            exportCheck.failureProc = procedureForNode(plan, check.failureTarget);
            if (exportCheck.successProc.isEmpty()) {
                exportCheck.successProc = QStringLiteral("Node999");
                plan.warnings << QString("Skill check %1 has a missing success node %2; Node999 is used.")
                    .arg(exportCheck.procName, check.successTarget);
            }
            if (exportCheck.failureProc.isEmpty()) {
                exportCheck.failureProc = QStringLiteral("Node999");
                plan.warnings << QString("Skill check %1 has a missing failure node %2; Node999 is used.")
                    .arg(exportCheck.procName, check.failureTarget);
            }
            plan.skillChecks.append(exportCheck);
        }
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

//! Procedure of a skill check, or an empty string when the name is unknown
QString procedureForSkillCheck(const ExportPlan& plan, const QString& name)
{
    for (const ExportSkillCheck& check : plan.skillChecks) {
        if (check.procName.compare(name, Qt::CaseInsensitive) == 0) {
            return check.procName;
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

void Fallout2Compat::setHeadersPath(const QString& path)
{
    m_headersPath = path;
}

QString Fallout2Compat::headersPath() const
{
    return m_headersPath;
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
    content += "# Fallout 2 dialogue text. Generated by VaultScript.\n";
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

    for (const ExportFloat& floatNode : plan.floats) {
        const int count = qMin(floatNode.messages.size(), floatNode.msgIds.size());
        for (int i = 0; i < count; ++i) {
            addEntry(floatNode.msgIds.at(i), floatNode.messages.at(i),
                     "Float " + floatNode.procName);
        }
    }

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

    // The FMF Dialogue Tool template holds the script frame: headers, variables,
    // the standard procedures, Node998 and Node999.
    QFile templateFile(QStringLiteral(":/app/templates/basic_dialogue.ssl"));
    if (!templateFile.open(QFile::ReadOnly | QFile::Text)) {
        result.error = QStringLiteral(
            "The script template basic_dialogue.ssl is missing from the program resources.");
        return result;
    }
    QString content = QString::fromUtf8(templateFile.readAll());
    templateFile.close();

    const QString baseName = QFileInfo(filePath).completeBaseName();
    QString scriptName = sanitizeIdentifier(baseName).toUpper();
    if (scriptName.isEmpty()) {
        scriptName = QStringLiteral("DIALOG");
    }

    // The NPC name comes from the speaker of the entry node
    QString npcName;
    for (const ExportNode& node : plan.nodes) {
        if (!plan.entryProc.isEmpty() && node.procName == plan.entryProc) {
            npcName = node.speaker.trimmed();
            break;
        }
    }
    if (npcName.isEmpty()) {
        npcName = baseName;
    }

    QString nodeHeaders;
    for (const ExportFloat& floatNode : plan.floats) {
        nodeHeaders += QStringLiteral("procedure %1;\n").arg(floatNode.procName);
    }
    for (const ExportNode& node : plan.nodes) {
        nodeHeaders += QStringLiteral("procedure %1;\n").arg(node.procName);
    }

    QString skillCheckHeaders;
    QString skillCheckProcs;
    for (const ExportSkillCheck& check : plan.skillChecks) {
        skillCheckHeaders += QStringLiteral("procedure %1;\n").arg(check.procName);

        QString skillName = SkillCheck::skillEnumName(check.skillNumber);
        if (skillName.isEmpty()) {
            skillName = QStringLiteral("SKILL_CONVERSANT");
            result.warnings << QString("Skill check %1 has unknown skill number %2; SKILL_CONVERSANT is used.")
                .arg(check.procName).arg(check.skillNumber);
        }
        skillCheckProcs += QStringLiteral("procedure %1 begin\n").arg(check.procName);
        skillCheckProcs += QStringLiteral("variable roll_temp;\n");
        skillCheckProcs += QStringLiteral("roll_temp := roll_vs_skill(dude_obj, %1, %2);\n")
            .arg(skillName).arg(check.difficultyModifier);
        skillCheckProcs += QStringLiteral(
            "if is_success(roll_temp) then\nbegin\ncall %1;\nend \nelse begin \ncall %2;\n end \nend\n\n")
            .arg(check.successProc, check.failureProc);
    }

    // The last argument of the option calls is the reaction strength. The
    // editor has no field for it, so the neutral value of the FMF tool is used.
    const int reactionValue = 4;

    QString headersPath = m_headersPath.trimmed();
    if (headersPath.isEmpty()) {
        headersPath = QStringLiteral("..\\headers");
    }
    headersPath.replace(QChar('/'), QChar('\\'));
    while (headersPath.endsWith(QChar('\\'))) {
        headersPath.chop(1);
    }

    QString nodeProcs;
    for (const ExportFloat& floatNode : plan.floats) {
        if (!floatNode.notes.trimmed().isEmpty()) {
            nodeProcs += QStringLiteral("// Node %1\n//\n// Notes:\n//\n").arg(floatNode.procName);
            nodeProcs += QStringLiteral("// %1\n\n").arg(commentText(floatNode.notes.trimmed()));
        }
        nodeProcs += QStringLiteral("procedure %1\nbegin\n").arg(floatNode.procName);
        nodeProcs += QStringLiteral("floater_rand(%1,%2);\n")
            .arg(floatNode.msgIds.first()).arg(floatNode.msgIds.last());
        nodeProcs += QStringLiteral("end\n\n");
    }

    for (const ExportNode& node : plan.nodes) {
        if (!node.notes.trimmed().isEmpty()) {
            nodeProcs += QStringLiteral("// Node %1\n//\n// Notes:\n//\n").arg(node.nodeId);
            nodeProcs += QStringLiteral("// %1\n\n").arg(commentText(node.notes.trimmed()));
        }

        nodeProcs += QStringLiteral("procedure %1\nbegin\n").arg(node.procName);
        nodeProcs += QStringLiteral("debug_msg(\"Current node == %1\");\n").arg(node.procName);

        if (node.replyId > 0) {
            // A node without options ends the dialogue, so the FMF template uses
            // NMessage for it. Reply goes with the option calls below.
            const QString function = node.options.isEmpty() ? QStringLiteral("NMessage")
                                                            : QStringLiteral("Reply");
            nodeProcs += QStringLiteral("//  [%1] \"%2\"\n")
                .arg(node.replyId).arg(commentText(node.replyText.simplified()));
            nodeProcs += QStringLiteral("%1(%2);\n").arg(function).arg(node.replyId);
        }

        for (const ExportOption& option : node.options) {
            QString target;
            switch (option.target) {
            case PlayerOption::TargetType::Node: {
                target = procedureForNode(plan, option.targetNodeId);
                if (target.isEmpty()) {
                    // A skill check is a valid target: the check calls the outcome nodes
                    target = procedureForSkillCheck(plan, option.targetNodeId);
                }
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
            QString function = QStringLiteral("NOption");
            switch (option.reaction) {
            case PlayerOption::Reaction::Good:
                function = QStringLiteral("GOption");
                break;
            case PlayerOption::Reaction::Bad:
                function = QStringLiteral("BOption");
                break;
            case PlayerOption::Reaction::Neutral:
                break;
            }
            nodeProcs += QStringLiteral("//  [%1] \"%2\"\n")
                .arg(option.msgId).arg(commentText(option.text.simplified()));
            nodeProcs += QStringLiteral("%1(%2,%3,%4);\n")
                .arg(function).arg(option.msgId).arg(target).arg(reactionValue);
        }

        nodeProcs += QStringLiteral("end\n\n");
        ++result.entriesWritten;
    }

    QString talkProcCode;
    if (!plan.entryProc.isEmpty()) {
        talkProcCode += QStringLiteral("       start_gdialog(NAME,self_obj,4,-1,-1);\n");
        talkProcCode += QStringLiteral("       gSay_Start;\n");
        talkProcCode += QStringLiteral("       call %1;\n").arg(plan.entryProc);
        talkProcCode += QStringLiteral("       gSay_End;\n");
        talkProcCode += QStringLiteral("       end_dialogue;\n");
    }

    content.replace(QStringLiteral("##SKILLCHECKHEADERS##"), skillCheckHeaders);
    content.replace(QStringLiteral("##CUSTOMPROCHEADERS##"), QString());
    content.replace(QStringLiteral("##SKILLCHECKPROCS##"), skillCheckProcs);
    content.replace(QStringLiteral("##CUSTOMPROCS##"), QString());
    content.replace(QStringLiteral("##VARIABLES##"), QString());
    content.replace(QStringLiteral("##LOCALVARDEBUG##"), QString());
    content.replace(QStringLiteral("##NODEHEADERS##"), nodeHeaders);
    content.replace(QStringLiteral("##NODEPROCS##"), nodeProcs);
    content.replace(QStringLiteral("##TALKPROCCODE##"), talkProcCode);
    content.replace(QStringLiteral("##SCRNUM##"), scriptName);
    content.replace(QStringLiteral("##NAME##"), npcName);
    content.replace(QStringLiteral("##HEADERS_PATH##"), headersPath);
    content.replace(QStringLiteral("##LOCATION##"), QString());
    content.replace(QStringLiteral("##DESCRIPTION##"), QString());
    content.replace(QStringLiteral("##CREATIONDATE##"),
        QDateTime::currentDateTime().toString(QStringLiteral("d.M.yyyy h.mm.ss")));

    QString error;
    if (!writeExportFile(filePath, content, error)) {
        result.error = error;
        return result;
    }

    result.success = true;
    return result;
}

} // namespace Fallout2