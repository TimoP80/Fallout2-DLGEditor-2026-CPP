#include "node.h"
#include "dialogue_model.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <QDebug>

namespace Fallout2 {

QJsonObject SkillCheck::toJson() const
{
    QJsonObject obj;
    obj["name"] = name;
    obj["skillNumber"] = skillNumber;
    obj["difficultyModifier"] = difficultyModifier;
    if (!successTarget.isEmpty()) {
        obj["success"] = successTarget;
    }
    if (!failureTarget.isEmpty()) {
        obj["failure"] = failureTarget;
    }
    return obj;
}

SkillCheck SkillCheck::fromJson(const QJsonObject& json)
{
    SkillCheck check;
    check.name = json.value("name").toString();
    check.skillNumber = json.value("skillNumber").toInt(0);
    check.difficultyModifier = json.value("difficultyModifier").toInt(0);
    check.successTarget = json.value("success").toString();
    check.failureTarget = json.value("failure").toString();
    return check;
}

//! Skill number to SKILL_* name, from conditions.ini of the FMF tool
QString SkillCheck::skillEnumName(int skillNumber)
{
    static const QStringList names = {
        QStringLiteral("SKILL_SMALL_GUNS"),
        QStringLiteral("SKILL_BIG_GUNS"),
        QStringLiteral("SKILL_ENERGY_WEAPONS"),
        QStringLiteral("SKILL_UNARMED_COMBAT"),
        QStringLiteral("SKILL_MELEE"),
        QStringLiteral("SKILL_THROWING"),
        QStringLiteral("SKILL_FIRST_AID"),
        QStringLiteral("SKILL_DOCTOR"),
        QStringLiteral("SKILL_SNEAK"),
        QStringLiteral("SKILL_LOCKPICK"),
        QStringLiteral("SKILL_STEAL"),
        QStringLiteral("SKILL_TRAPS"),
        QStringLiteral("SKILL_SCIENCE"),
        QStringLiteral("SKILL_REPAIR"),
        QStringLiteral("SKILL_CONVERSANT"),
        QStringLiteral("SKILL_BARTER"),
        QStringLiteral("SKILL_GAMBLING"),
        QStringLiteral("SKILL_OUTDOORSMAN")
    };
    if (skillNumber < 1 || skillNumber > names.size()) {
        return QString();
    }
    return names.at(skillNumber - 1);
}

//! Skill number to a readable name, from conditions.ini of the FMF tool
QString SkillCheck::skillDisplayName(int skillNumber)
{
    static const QStringList names = {
        QStringLiteral("Small Guns"),
        QStringLiteral("Big Guns"),
        QStringLiteral("Energy Weapons"),
        QStringLiteral("Unarmed Combat"),
        QStringLiteral("Melee"),
        QStringLiteral("Throwing"),
        QStringLiteral("First Aid"),
        QStringLiteral("Doctor"),
        QStringLiteral("Sneak"),
        QStringLiteral("Lockpick"),
        QStringLiteral("Steal"),
        QStringLiteral("Traps"),
        QStringLiteral("Science"),
        QStringLiteral("Repair"),
        QStringLiteral("Speech"),
        QStringLiteral("Barter"),
        QStringLiteral("Gambling"),
        QStringLiteral("Outdoorsman")
    };
    if (skillNumber < 1 || skillNumber > names.size()) {
        return QString();
    }
    return names.at(skillNumber - 1);
}

QJsonObject PlayerOption::toJson() const
{
    QJsonObject obj;
    obj["text"] = text;
    obj["target"] = targetTypeKey(targetType);
    obj["reaction"] = reactionKey(reaction);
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
    option.reaction = reactionFromKey(json.value("reaction").toString());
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

QString PlayerOption::reactionKey(Reaction reaction)
{
    switch (reaction) {
    case Reaction::Good:
        return "good";
    case Reaction::Bad:
        return "bad";
    case Reaction::Neutral:
        break;
    }
    return "neutral";
}

PlayerOption::Reaction PlayerOption::reactionFromKey(const QString& key)
{
    if (key == "good") {
        return Reaction::Good;
    }
    if (key == "bad") {
        return Reaction::Bad;
    }
    return Reaction::Neutral;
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

const QVector<SkillCheck>& Node::skillChecks() const
{
    return m_skillChecks;
}

void Node::setSkillChecks(const QVector<SkillCheck>& checks)
{
    m_skillChecks = checks;
}

void Node::addSkillCheck(const SkillCheck& check)
{
    m_skillChecks.append(check);
}

bool Node::hasSkillCheck(const QString& name) const
{
    for (const SkillCheck& check : m_skillChecks) {
        if (check.name.compare(name, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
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
    if (!m_skillChecks.isEmpty()) {
        QJsonArray checksArray;
        for (const SkillCheck& check : m_skillChecks) {
            checksArray.append(check.toJson());
        }
        obj["skillChecks"] = checksArray;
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
    m_skillChecks.clear();
    if (json.contains("skillChecks") && json["skillChecks"].isArray()) {
        for (const QJsonValue& checkValue : json["skillChecks"].toArray()) {
            if (checkValue.isObject()) {
                m_skillChecks.append(SkillCheck::fromJson(checkValue.toObject()));
            }
        }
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
