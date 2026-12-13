#include "dialogue_generator.h"

#include <QStringList>

namespace Fallout2 {

namespace {

//! Add one option to a node
void addOption(GeneratedNode& node, const QString& text, const QString& target)
{
    node.options.append(GeneratedOption{text, target});
}

//! The brief topic as a plain phrase, with a fallback
QString topicOf(const DialogueBrief& brief)
{
    const QString topic = brief.topic.trimmed();
    return topic.isEmpty() ? QStringLiteral("a small job") : topic;
}

//! How the NPC starts the talk, by tone
QString greetingFor(const QString& tone, const QString& address, const QString& topic)
{
    if (tone.contains(QStringLiteral("friend"))) {
        return QStringLiteral("%1! Good to see you. I want to talk about %2.").arg(address, topic);
    }
    if (tone.contains(QStringLiteral("threat"))) {
        return QStringLiteral("%1. Keep your hands where I can see them. We must talk about %2.")
            .arg(address, topic);
    }
    if (tone.contains(QStringLiteral("sarc"))) {
        return QStringLiteral("Well, well. %1. Let me guess: this is about %2.")
            .arg(address, topic);
    }
    if (tone.contains(QStringLiteral("myst"))) {
        return QStringLiteral("%1. Names travel far in this place. %2 is a name I hear too often.")
            .arg(address, topic);
    }
    return QStringLiteral("%1. Yes, I thought you would come. This is about %2.")
        .arg(address, topic);
}

//! One more line for the details node, by tone
QString flavourFor(const QString& tone)
{
    if (tone.contains(QStringLiteral("friend"))) {
        return QStringLiteral(" I would not ask if I had another choice.");
    }
    if (tone.contains(QStringLiteral("threat"))) {
        return QStringLiteral(" Do not make me ask twice.");
    }
    if (tone.contains(QStringLiteral("sarc"))) {
        return QStringLiteral(" Simple, even for you.");
    }
    if (tone.contains(QStringLiteral("myst"))) {
        return QStringLiteral(" The rest is not your business.");
    }
    return QString();
}

} // namespace

QString DialogueGenerator::systemPrompt()
{
    return QStringLiteral(
        "You write branching dialogue for the Fallout 2 dialogue editor. "
        "You answer with one JSON object and nothing else: no markdown, no code fence, "
        "no text before or after the JSON.");
}

QString DialogueGenerator::buildPrompt(const DialogueBrief& brief)
{
    const QString npc = brief.npcName.trimmed().isEmpty()
        ? QStringLiteral("an unnamed character") : brief.npcName.trimmed();
    const QString player = brief.playerName.trimmed().isEmpty()
        ? QStringLiteral("the player") : brief.playerName.trimmed();
    const QString tone = brief.tone.trimmed().isEmpty()
        ? QStringLiteral("neutral") : brief.tone.trimmed();
    const QString language = brief.language.trimmed().isEmpty()
        ? QStringLiteral("English") : brief.language.trimmed();
    const int nodeCount = qBound(2, brief.nodeCount, 12);
    const int options = qBound(1, brief.optionsPerNode, 4);

    QString prompt;
    prompt += QStringLiteral("Write a branching dialogue for the Fallout 2 dialogue editor.\n\n");
    prompt += QStringLiteral("Brief\n");
    prompt += QStringLiteral("- Non-player character: %1\n").arg(npc);
    prompt += QStringLiteral("- Player character: %1\n").arg(player);
    prompt += QStringLiteral("- Topic: %1\n").arg(topicOf(brief));
    prompt += QStringLiteral("- Tone: %1\n").arg(tone);
    if (!brief.setting.trimmed().isEmpty()) {
        prompt += QStringLiteral("- Place: %1\n").arg(brief.setting.trimmed());
    }
    prompt += QStringLiteral("- Language: %1\n").arg(language);
    prompt += QStringLiteral("- Number of dialogue nodes: %1\n").arg(nodeCount);
    prompt += QStringLiteral("- Player options per node: 1 to %1\n").arg(options);
    prompt += QStringLiteral("- Add one option that starts a fight: %1\n")
        .arg(brief.includeCombat ? QStringLiteral("yes") : QStringLiteral("no"));

    prompt += QStringLiteral(
        "\nAnswer with one JSON object in this shape:\n"
        "{\"title\":\"...\",\"nodes\":[{\"key\":\"start\",\"speaker\":\"...\",\"text\":\"...\","
        "\"comment\":\"...\",\"options\":[{\"text\":\"...\",\"target\":\"other_key\"}]}]}\n");

    prompt += QStringLiteral("\nRules\n");
    prompt += QStringLiteral("- Write exactly %1 nodes. The first node is the start node.\n").arg(nodeCount);
    prompt += QStringLiteral("- \"key\" is a short lowercase name, and it is unique.\n");
    prompt += QStringLiteral("- \"target\" is the key of another node, or \"end\", or \"combat\".\n");
    prompt += QStringLiteral("- Never make a node point to itself.\n");
    prompt += QStringLiteral("- Every node has at least one player option.\n");
    prompt += QStringLiteral("- Each \"text\" is one spoken line, under 240 characters, "
                             "without quotes.\n");
    prompt += QStringLiteral("- Do not use the target \"combat\" when no fight option is wanted.\n");
    prompt += QStringLiteral("- No markdown and no text after the JSON.\n");

    return prompt;
}

DialogueSpec DialogueGenerator::fromTemplate(const DialogueBrief& brief)
{
    DialogueSpec spec;

    const QString npc = brief.npcName.trimmed().isEmpty()
        ? QStringLiteral("Stranger") : brief.npcName.trimmed();
    const QString address = brief.playerName.trimmed().isEmpty()
        ? QStringLiteral("You") : brief.playerName.trimmed();
    const QString topic = topicOf(brief);
    const QString tone = brief.tone.trimmed().toLower();
    const int total = qBound(4, brief.nodeCount, 12);
    const int extra = total - 4;

    spec.title = topic;

    // Start node: the NPC opens the talk
    GeneratedNode start;
    start.key = QStringLiteral("start");
    start.speaker = npc;
    start.text = greetingFor(tone, address, topic);
    start.comment = QStringLiteral("Start node from the prompt wizard");
    addOption(start, QStringLiteral("Tell me more."),
              extra > 0 ? QStringLiteral("ask_1") : QStringLiteral("details"));
    if (brief.optionsPerNode >= 3) {
        addOption(start, QStringLiteral("Why me?"), QStringLiteral("details"));
    }
    addOption(start, QStringLiteral("I have no time for this."), QStringLiteral("refuse"));
    if (brief.includeCombat) {
        addOption(start, QStringLiteral("Enough talk. Draw your weapon."), QStringLiteral("combat"));
    }
    spec.nodes.append(start);

    // Extra nodes: the NPC keeps talking before the details
    const QStringList fillers{
        QStringLiteral("It is not a simple thing. First, listen."),
        QStringLiteral("There is more. Do not run off."),
        QStringLiteral("I say it once. Then you decide."),
        QStringLiteral("People talk. Most of what they say is wrong."),
        QStringLiteral("There is a price for asking too many questions."),
        QStringLiteral("You look like someone who can keep a secret."),
        QStringLiteral("This place has ears. Keep your voice down."),
        QStringLiteral("I do not trust many people. Today I trust you.")
    };

    for (int i = 1; i <= extra; ++i) {
        GeneratedNode ask;
        ask.key = QStringLiteral("ask_%1").arg(i);
        ask.speaker = npc;
        ask.text = fillers.at((i - 1) % fillers.size());
        addOption(ask, QStringLiteral("Go on."),
                  i < extra ? QStringLiteral("ask_%1").arg(i + 1) : QStringLiteral("details"));
        spec.nodes.append(ask);
    }

    // Details: what the NPC wants
    GeneratedNode details;
    details.key = QStringLiteral("details");
    details.speaker = npc;
    details.text = QStringLiteral("%1 That is what I need. Do it, and I pay.").arg(topic)
        + flavourFor(tone);
    addOption(details, QStringLiteral("I will do it."), QStringLiteral("accept"));
    if (brief.optionsPerNode >= 3) {
        addOption(details, QStringLiteral("What is in it for me?"), QStringLiteral("accept"));
    }
    addOption(details, QStringLiteral("Not interested."), QStringLiteral("refuse"));
    spec.nodes.append(details);

    // Accept: the deal is made
    GeneratedNode accept;
    accept.key = QStringLiteral("accept");
    accept.speaker = npc;
    accept.text = QStringLiteral("Good. Then we have a deal.");
    addOption(accept, QStringLiteral("I will be back."), QStringLiteral("end"));
    spec.nodes.append(accept);

    // Refuse: the NPC gives up
    GeneratedNode refuse;
    refuse.key = QStringLiteral("refuse");
    refuse.speaker = npc;
    refuse.text = QStringLiteral("%1. Your loss. Do not come back.").arg(address);
    addOption(refuse, QStringLiteral("Goodbye."), QStringLiteral("end"));
    spec.nodes.append(refuse);

    return spec;
}

} // namespace Fallout2
