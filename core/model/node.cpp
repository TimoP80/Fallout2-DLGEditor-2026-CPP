#include "node.h"
#include "dialogue_model.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <QDebug>

namespace Fallout2 {

QJsonObject PlayerOption::toJson() const
{
    QJsonObject obj;
    obj["text"] = text;
    obj["target"] = targetTypeKey(targetType);
    if (targetType == TargetType::Node && !targetNodeId.isEmpty()) {
        obj["node"] = targetNodeId;
    }
    return obj;
}

PlayerOption PlayerOption::fromJson(const QJsonObject& json)
{
    PlayerOption option;
    option.text = json.value("text").toString();
    option.targetType = targetTypeFromKey(json.value("target").toString());
    option.targetNodeId = json.value("node").toString();
    if (option.targetType == TargetType::Node && option.targetNodeId.isEmpty()) {
        option.targetType = TargetType::EndDialogue;
    }
    return option;
}

QString PlayerOption::targetTypeKey(TargetType type)
{
    switch (type) {
    case TargetType::Node:
        return "node";
    case TargetType::Combat:
        return "combat";
    case TargetType::EndDialogue:
        break;
    }
    return "end";
}

PlayerOption::TargetType PlayerOption::targetTypeFromKey(const QString& key)
{
    if (key == "node") {
        return TargetType::Node;
    }
    if (key == "combat") {
        return TargetType::Combat;
    }
    return TargetType::EndDialogue;
}

Node::Node(const QString& id, QObject* parent)
    : QObject(parent)
    , m_id(id)
{
}

Node::~Node()
{
}

QString Node::typeName() const
{
    return "dialogue";
}

bool Node::hasUnsavedChanges() const
{
    return m_unsavedChanges;
}

void Node::setHasUnsavedChanges(bool changed)
{
    m_unsavedChanges = changed;
}

QString Node::id() const
{
    return m_id;
}

void Node::setId(const QString& id)
{
    m_id = id;
}

QString Node::speaker() const
{
    return m_speaker;
}

void Node::setSpeaker(const QString& speaker)
{
    m_speaker = speaker;
}

QString Node::dialogueText() const
{
    return m_dialogueText;
}

void Node::setDialogueText(const QString& text)
{
    m_dialogueText = text;
}

QString Node::comments() const
{
    return m_comments;
}

void Node::setComments(const QString& comments)
{
    m_comments = comments;
}

QPointF Node::position() const
{
    return m_position;
}

void Node::setPosition(const QPointF& position)
{
    m_position = position;
}

const QVector<PlayerOption>& Node::playerOptions() const
{
    return m_playerOptions;
}

void Node::setPlayerOptions(const QVector<PlayerOption>& options)
{
    m_playerOptions = options;
}

void Node::addPlayerOption(const PlayerOption& option)
{
    m_playerOptions.append(option);
}

bool Node::removePlayerOption(int index)
{
    if (index < 0 || index >= m_playerOptions.size()) {
        return false;
    }
    m_playerOptions.removeAt(index);
    return true;
}

bool Node::setPlayerOption(int index, const PlayerOption& option)
{
    if (index < 0 || index >= m_playerOptions.size()) {
        return false;
    }
    m_playerOptions[index] = option;
    return true;
}

DialogueModel* Node::model() const
{
    return m_model;
}

void Node::setModel(DialogueModel* model)
{
    m_model = model;
}

//! Convert node to JSON for serialization
QJsonObject Node::toJson() const
{
    QJsonObject obj;
    obj["id"] = m_id;
    obj["speaker"] = m_speaker;
    obj["dialogue"] = m_dialogueText;
    if (!m_comments.isEmpty()) {
        obj["comments"] = m_comments;
    }
    if (!m_playerOptions.isEmpty()) {
        QJsonArray optionsArray;
        for (const PlayerOption& option : m_playerOptions) {
            optionsArray.append(option.toJson());
        }
        obj["playerOptions"] = optionsArray;
    }
    if (m_position.x() >= 0 && m_position.y() >= 0) {
        obj["x"] = m_position.x();
        obj["y"] = m_position.y();
    }
    return obj;
}

//! Populate node from JSON (deserialization)
bool Node::fromJson(const QJsonObject& json)
{
    if (json.contains("id")) {
        m_id = json["id"].toString();
    }
    if (json.contains("speaker")) {
        m_speaker = json["speaker"].toString();
    }
    if (json.contains("dialogue")) {
        m_dialogueText = json["dialogue"].toString();
    }
    if (json.contains("comments")) {
        m_comments = json["comments"].toString();
    }
    m_playerOptions.clear();
    const QJsonValue optionsValue = json.contains("playerOptions")
        ? json.value("playerOptions")
        : json.value("options");
    if (optionsValue.isArray()) {
        for (const QJsonValue& optionValue : optionsValue.toArray()) {
            if (optionValue.isObject()) {
                m_playerOptions.append(PlayerOption::fromJson(optionValue.toObject()));
            }
        }
    }
    if (json.contains("x") && json.contains("y")) {
        m_position = QPointF(json["x"].toDouble(-1.0), json["y"].toDouble(-1.0));
    }
    return true;
}

QStringList Node::validate() const
{
    QStringList issues;
    if (m_id.isEmpty()) {
        issues << "Node has empty ID";
    }
    if (m_speaker.isEmpty()) {
        issues << "Node has empty speaker";
    }
    if (m_dialogueText.isEmpty()) {
        issues << "Node has empty dialogue text";
    }
    return issues;
}

} // namespace Fallout2
