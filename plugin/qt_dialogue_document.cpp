#include "plugin/qt_dialogue_document.h"

#include <QPointF>
#include <QSet>
#include <QSharedPointer>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"

namespace Fallout2 {

namespace {

f2::Option toApiOption(const PlayerOption& option)
{
    f2::Option result;
    result.text = toStdText(option.text);
    switch (option.targetType) {
    case PlayerOption::TargetType::Node:
        result.target = f2::TargetKind::Node;
        break;
    case PlayerOption::TargetType::Combat:
        result.target = f2::TargetKind::Combat;
        break;
    case PlayerOption::TargetType::EndDialogue:
        result.target = f2::TargetKind::EndDialogue;
        break;
    }
    result.targetNodeId = toStdText(option.targetNodeId);
    switch (option.reaction) {
    case PlayerOption::Reaction::Good:
        result.reaction = f2::Reaction::Good;
        break;
    case PlayerOption::Reaction::Bad:
        result.reaction = f2::Reaction::Bad;
        break;
    case PlayerOption::Reaction::Neutral:
        result.reaction = f2::Reaction::Neutral;
        break;
    }
    return result;
}

PlayerOption toModelOption(const f2::Option& option)
{
    PlayerOption result;
    result.text = fromStdText(option.text);
    switch (option.target) {
    case f2::TargetKind::Node:
        result.targetType = PlayerOption::TargetType::Node;
        break;
    case f2::TargetKind::Combat:
        result.targetType = PlayerOption::TargetType::Combat;
        break;
    case f2::TargetKind::EndDialogue:
        result.targetType = PlayerOption::TargetType::EndDialogue;
        break;
    }
    result.targetNodeId = fromStdText(option.targetNodeId);
    switch (option.reaction) {
    case f2::Reaction::Good:
        result.reaction = PlayerOption::Reaction::Good;
        break;
    case f2::Reaction::Bad:
        result.reaction = PlayerOption::Reaction::Bad;
        break;
    case f2::Reaction::Neutral:
        result.reaction = PlayerOption::Reaction::Neutral;
        break;
    }
    return result;
}

} // namespace

std::string toStdText(const QString& text)
{
    const QByteArray utf8 = text.toUtf8();
    return std::string(utf8.constData(), static_cast<std::size_t>(utf8.size()));
}

QString fromStdText(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<int>(text.size()));
}

QtDialogueDocument::QtDialogueDocument(DialogueModel& model)
    : m_model(model)
{
}

f2::ProjectInfo QtDialogueDocument::projectInfo() const
{
    f2::ProjectInfo info;
    info.title = toStdText(m_model.title());
    info.entryNode = entryNode();

    QSet<QString> skillNames;
    std::size_t options = 0;
    for (const QSharedPointer<Node>& node : m_model.allNodes()) {
        if (!node) {
            continue;
        }
        options += static_cast<std::size_t>(node->playerOptions().size());
        for (const SkillCheck& check : node->skillChecks()) {
            if (!skillNames.contains(check.name)) {
                skillNames.insert(check.name);
                info.skillChecks.push_back(toStdText(check.name));
            }
        }
    }
    info.nodeCount = static_cast<std::size_t>(m_model.nodeCount());
    info.optionCount = options;
    return info;
}

std::vector<std::string> QtDialogueDocument::nodeIds() const
{
    std::vector<std::string> ids;
    for (const QSharedPointer<Node>& node : m_model.allNodes()) {
        if (node) {
            ids.push_back(toStdText(node->id()));
        }
    }
    return ids;
}

bool QtDialogueDocument::hasNode(std::string_view id) const
{
    return m_model.hasNode(fromStdText(id));
}

f2::Node QtDialogueDocument::node(std::string_view id) const
{
    f2::Node result;
    const QSharedPointer<Node> source = m_model.node(fromStdText(id));
    if (!source) {
        return result;
    }

    result.id = toStdText(source->id());
    result.speaker = toStdText(source->speaker());
    result.dialogue = toStdText(source->dialogueText());
    result.comments = toStdText(source->comments());
    const QPointF position = source->position();
    result.hasPosition = position.x() >= 0 && position.y() >= 0;
    result.x = position.x();
    result.y = position.y();
    for (const PlayerOption& option : source->playerOptions()) {
        result.options.push_back(toApiOption(option));
    }
    return result;
}

std::vector<std::string> QtDialogueDocument::connections(std::string_view from) const
{
    std::vector<std::string> targets;
    const QVector<QString> list = m_model.outgoingConnections().value(fromStdText(from));
    for (const QString& target : list) {
        targets.push_back(toStdText(target));
    }
    return targets;
}

std::string QtDialogueDocument::entryNode() const
{
    QSet<QString> targets;
    const QVector<QSharedPointer<Node>> nodes = m_model.allNodes();
    for (const QSharedPointer<Node>& node : nodes) {
        if (!node) {
            continue;
        }
        for (const PlayerOption& option : node->playerOptions()) {
            if (option.targetType == PlayerOption::TargetType::Node) {
                targets.insert(option.targetNodeId);
            }
        }
    }

    QString first;
    for (const QSharedPointer<Node>& node : nodes) {
        if (!node) {
            continue;
        }
        if (first.isEmpty()) {
            first = node->id();
        }
        if (!targets.contains(node->id())) {
            return toStdText(node->id());
        }
    }
    return toStdText(first);
}

std::string QtDialogueDocument::createNode(std::string_view suggestedId)
{
    auto node = QSharedPointer<Node>(new Node(fromStdText(suggestedId)));
    const QString id = m_model.addNode(node);
    return toStdText(id);
}

bool QtDialogueDocument::deleteNode(std::string_view id)
{
    return m_model.removeNode(fromStdText(id));
}

std::string QtDialogueDocument::duplicateNode(std::string_view id)
{
    const QSharedPointer<Node> source = m_model.node(fromStdText(id));
    if (!source) {
        return std::string();
    }

    auto copy = QSharedPointer<Node>(new Node(QString()));
    copy->setSpeaker(source->speaker());
    copy->setDialogueText(source->dialogueText());
    copy->setComments(source->comments());
    copy->setPlayerOptions(source->playerOptions());
    copy->setSkillChecks(source->skillChecks());
    QPointF position = source->position();
    if (position.x() >= 0 && position.y() >= 0) {
        position += QPointF(20, 20);
    }
    copy->setPosition(position);

    const QString newId = m_model.addNode(copy);
    return toStdText(newId);
}

bool QtDialogueDocument::setSpeaker(std::string_view id, std::string_view speaker)
{
    const QSharedPointer<Node> node = m_model.node(fromStdText(id));
    if (!node) {
        return false;
    }
    node->setSpeaker(fromStdText(speaker));
    return true;
}

bool QtDialogueDocument::setDialogue(std::string_view id, std::string_view text)
{
    const QSharedPointer<Node> node = m_model.node(fromStdText(id));
    if (!node) {
        return false;
    }
    node->setDialogueText(fromStdText(text));
    return true;
}

bool QtDialogueDocument::setComments(std::string_view id, std::string_view comments)
{
    const QSharedPointer<Node> node = m_model.node(fromStdText(id));
    if (!node) {
        return false;
    }
    node->setComments(fromStdText(comments));
    return true;
}

bool QtDialogueDocument::setPosition(std::string_view id, double x, double y)
{
    const QSharedPointer<Node> node = m_model.node(fromStdText(id));
    if (!node) {
        return false;
    }
    node->setPosition(QPointF(x, y));
    return true;
}

bool QtDialogueDocument::setTitle(std::string_view title)
{
    m_model.setTitle(fromStdText(title));
    return true;
}

bool QtDialogueDocument::targetIsValid(const f2::Option& option) const
{
    if (option.target != f2::TargetKind::Node) {
        return true;
    }
    const QString target = fromStdText(option.targetNodeId);
    if (target.isEmpty()) {
        return false;
    }
    return m_model.hasNode(target) || m_model.hasSkillCheck(target);
}

bool QtDialogueDocument::addOption(std::string_view nodeId, const f2::Option& option)
{
    if (!targetIsValid(option)) {
        return false;
    }
    return m_model.addPlayerOption(fromStdText(nodeId), toModelOption(option));
}

bool QtDialogueDocument::setOption(std::string_view nodeId, std::size_t index,
                                   const f2::Option& option)
{
    if (!targetIsValid(option)) {
        return false;
    }
    return m_model.setPlayerOption(fromStdText(nodeId), static_cast<int>(index),
                                  toModelOption(option));
}

bool QtDialogueDocument::removeOption(std::string_view nodeId, std::size_t index)
{
    return m_model.removePlayerOption(fromStdText(nodeId), static_cast<int>(index));
}

bool QtDialogueDocument::moveOption(std::string_view nodeId, std::size_t from, std::size_t to)
{
    const QString id = fromStdText(nodeId);
    QVector<PlayerOption> options = m_model.playerOptions(id);
    if (from >= static_cast<std::size_t>(options.size())
        || to >= static_cast<std::size_t>(options.size())) {
        return false;
    }
    const PlayerOption moved = options.at(static_cast<int>(from));
    options.removeAt(static_cast<int>(from));
    options.insert(static_cast<int>(to), moved);

    bool ok = true;
    for (int i = 0; i < options.size(); ++i) {
        ok = m_model.setPlayerOption(id, i, options.at(i)) && ok;
    }
    return ok;
}

bool QtDialogueDocument::connectNodes(std::string_view from, std::string_view to)
{
    const QString fromId = fromStdText(from);
    const QString toId = fromStdText(to);
    if (!m_model.hasNode(fromId) || !m_model.hasNode(toId)) {
        return false;
    }
    return m_model.connectNodes(fromId, toId);
}

bool QtDialogueDocument::disconnectNodes(std::string_view from, std::string_view to)
{
    return m_model.disconnectNodes(fromStdText(from), fromStdText(to));
}

} // namespace Fallout2
