#include "dialogue_spec.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSet>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"

namespace Fallout2 {

namespace {

//! First non-empty string value among \p keys
QString firstString(const QJsonObject& obj, const QStringList& keys)
{
    for (const QString& key : keys) {
        const QJsonValue value = obj.value(key);
        if (value.isString() && !value.toString().trimmed().isEmpty()) {
            return value.toString().trimmed();
        }
    }
    return QString();
}

//! Lower-case target text, without spaces around it
QString tidyTarget(const QString& raw)
{
    return raw.trimmed().toLower();
}

} // namespace

bool DialogueSpec::isValid() const
{
    if (nodes.isEmpty()) {
        return false;
    }
    for (const GeneratedNode& node : nodes) {
        if (node.text.trimmed().isEmpty()) {
            return false;
        }
    }
    return true;
}

QString DialogueSpec::toPlainText() const
{
    QStringList out;
    if (!title.isEmpty()) {
        out << title << QString();
    }

    for (const GeneratedNode& node : nodes) {
        out << QString("[%1] %2").arg(node.key, node.speaker);
        out << QString("    %1").arg(node.text);
        if (!node.comment.isEmpty()) {
            out << QString("    (%1)").arg(node.comment);
        }
        int index = 1;
        for (const GeneratedOption& option : node.options) {
            out << QString("    %1. %2  ->  %3").arg(index++).arg(option.text, option.target);
        }
        out << QString();
    }
    return out.join(QLatin1Char('\n'));
}

DialogueSpec DialogueSpec::fromJson(const QString& text, QString* error)
{
    if (error) {
        error->clear();
    }

    const auto fail = [error](const QString& message) {
        if (error) {
            *error = message;
        }
        return DialogueSpec();
    };

    // Models often wrap the JSON in a code fence
    QString body = text.trimmed();
    const int fence = body.indexOf(QStringLiteral("```"));
    if (fence >= 0) {
        const int firstNewline = body.indexOf(QLatin1Char('\n'), fence);
        if (firstNewline >= 0) {
            body = body.mid(firstNewline + 1);
        }
        const int closeFence = body.lastIndexOf(QStringLiteral("```"));
        if (closeFence >= 0) {
            body = body.left(closeFence);
        }
        body = body.trimmed();
    }

    const int firstBrace = body.indexOf(QLatin1Char('{'));
    const int lastBrace = body.lastIndexOf(QLatin1Char('}'));
    if (firstBrace < 0 || lastBrace <= firstBrace) {
        return fail(QStringLiteral("The reply has no JSON object."));
    }
    body = body.mid(firstBrace, lastBrace - firstBrace + 1);

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body.toUtf8(), &parseError);
    if (doc.isNull() || !doc.isObject()) {
        return fail(QStringLiteral("The JSON is not valid: %1").arg(parseError.errorString()));
    }

    QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("nodes")).isArray()
        && root.value(QStringLiteral("dialogue")).isObject()) {
        root = root.value(QStringLiteral("dialogue")).toObject();
    }
    if (!root.value(QStringLiteral("nodes")).isArray()) {
        return fail(QStringLiteral("The JSON has no \"nodes\" list."));
    }

    DialogueSpec spec;
    spec.title = firstString(root, {QStringLiteral("title"), QStringLiteral("name")});

    QSet<QString> usedKeys;
    int autoKey = 1;

    const QJsonArray nodeArray = root.value(QStringLiteral("nodes")).toArray();
    for (const QJsonValue& value : nodeArray) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject obj = value.toObject();

        GeneratedNode node;
        node.speaker = firstString(obj, {QStringLiteral("speaker"), QStringLiteral("character"),
                                         QStringLiteral("npc")});
        node.text = firstString(obj, {QStringLiteral("text"), QStringLiteral("line"),
                                      QStringLiteral("dialogue"), QStringLiteral("say")});
        node.comment = firstString(obj, {QStringLiteral("comment"), QStringLiteral("comments"),
                                         QStringLiteral("note"), QStringLiteral("notes")});
        if (node.text.isEmpty()) {
            // A node without a line is no use in the editor
            continue;
        }

        QString key = firstString(obj, {QStringLiteral("key"), QStringLiteral("id"),
                                        QStringLiteral("node")});
        key = key.toLower().remove(QLatin1Char(' '));
        if (key.isEmpty()) {
            key = QStringLiteral("n%1").arg(autoKey);
        }
        while (usedKeys.contains(key)) {
            key += QLatin1Char('_');
        }
        ++autoKey;
        usedKeys.insert(key);
        node.key = key;

        const QJsonValue options = obj.contains(QStringLiteral("options"))
            ? obj.value(QStringLiteral("options"))
            : obj.value(QStringLiteral("responses"));
        if (options.isArray()) {
            for (const QJsonValue& optionValue : options.toArray()) {
                GeneratedOption option;
                if (optionValue.isString()) {
                    option.text = optionValue.toString().trimmed();
                } else if (optionValue.isObject()) {
                    const QJsonObject optionObj = optionValue.toObject();
                    option.text = firstString(optionObj, {QStringLiteral("text"), QStringLiteral("line"),
                                                          QStringLiteral("label"), QStringLiteral("reply")});
                    option.target = tidyTarget(firstString(optionObj, {
                        QStringLiteral("target"), QStringLiteral("to"), QStringLiteral("goto"),
                        QStringLiteral("next"), QStringLiteral("goes_to")}));
                }
                if (!option.text.isEmpty()) {
                    node.options.append(option);
                }
            }
        }

        spec.nodes.append(node);
    }

    if (spec.nodes.isEmpty()) {
        return fail(QStringLiteral("The JSON has no dialogue lines."));
    }

    // Fix the targets now that every key is known
    for (GeneratedNode& node : spec.nodes) {
        for (GeneratedOption& option : node.options) {
            if (option.target.isEmpty()) {
                option.target = QStringLiteral("end");
            } else if (usedKeys.contains(option.target) && option.target != node.key) {
                continue;
            } else if (option.target.contains(QStringLiteral("combat"))
                       || option.target == QStringLiteral("fight")
                       || option.target == QStringLiteral("attack")) {
                option.target = QStringLiteral("combat");
            } else {
                option.target = QStringLiteral("end");
            }
        }

        if (node.options.isEmpty()) {
            node.options.append(GeneratedOption{QStringLiteral("Goodbye."),
                                                QStringLiteral("end")});
        }
    }

    return spec;
}

AppliedDialogue applyDialogue(const DialogueSpec& spec, DialogueModel& model, const QPointF& origin)
{
    AppliedDialogue result;
    if (spec.nodes.isEmpty()) {
        return result;
    }

    QHash<QString, QString> idByKey;
    QHash<QString, QSharedPointer<Node>> nodeByKey;

    for (const GeneratedNode& generated : spec.nodes) {
        auto node = QSharedPointer<Node>(new Node(QString()));
        node->setSpeaker(generated.speaker);
        node->setDialogueText(generated.text);
        node->setComments(generated.comment);

        const QString id = model.addNode(node);
        idByKey.insert(generated.key, id);
        nodeByKey.insert(generated.key, node);
        result.nodeIds.append(id);
    }

    // Lay the nodes out by their distance from the start node
    QHash<QString, int> depth;
    QStringList queue{spec.nodes.first().key};
    depth.insert(spec.nodes.first().key, 0);

    for (int i = 0; i < queue.size(); ++i) {
        const QString key = queue.at(i);
        const int next = depth.value(key) + 1;
        for (const GeneratedNode& generated : spec.nodes) {
            if (generated.key != key) {
                continue;
            }
            for (const GeneratedOption& option : generated.options) {
                if (!idByKey.contains(option.target) || depth.contains(option.target)) {
                    continue;
                }
                depth.insert(option.target, next);
                queue.append(option.target);
            }
            break;
        }
    }

    int maxDepth = 0;
    for (auto it = depth.constBegin(); it != depth.constEnd(); ++it) {
        maxDepth = qMax(maxDepth, it.value());
    }

    QHash<int, int> rowsInColumn;
    for (const GeneratedNode& generated : spec.nodes) {
        const int column = depth.value(generated.key, maxDepth + 1);
        const int row = rowsInColumn.value(column);
        rowsInColumn.insert(column, row + 1);

        if (const QSharedPointer<Node> node = nodeByKey.value(generated.key)) {
            node->setPosition(origin + QPointF(column * 300.0, row * 150.0));
        }
    }

    // Add the player options; this also makes the links in the graph
    for (const GeneratedNode& generated : spec.nodes) {
        const QString fromId = idByKey.value(generated.key);
        for (const GeneratedOption& option : generated.options) {
            PlayerOption playerOption;
            playerOption.text = option.text;

            if (option.target == QStringLiteral("combat")) {
                playerOption.targetType = PlayerOption::TargetType::Combat;
            } else if (idByKey.contains(option.target)) {
                playerOption.targetType = PlayerOption::TargetType::Node;
                playerOption.targetNodeId = idByKey.value(option.target);
            } else {
                playerOption.targetType = PlayerOption::TargetType::EndDialogue;
            }

            model.addPlayerOption(fromId, playerOption);
        }
    }

    result.startNodeId = idByKey.value(spec.nodes.first().key);
    return result;
}

} // namespace Fallout2
