// Headless check for the AI assisted dialogue generator.
// Covers the prompt, the offline templates, the JSON reply parser and the
// insertion of a generated dialogue into a model.

#include <QCoreApplication>
#include <QDebug>
#include <QPointF>
#include <QSet>
#include <QString>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "generator/ai_client.h"
#include "generator/dialogue_generator.h"
#include "generator/dialogue_spec.h"

using namespace Fallout2;

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    int failures = 0;
    const auto check = [&failures](bool ok, const QString& what) {
        if (!ok) {
            qWarning().noquote() << "FAIL:" << what;
            ++failures;
        } else {
            qInfo().noquote() << "ok:" << what;
        }
    };

    // --- AI service settings ------------------------------------------------
    AiSettings local;
    local.baseUrl = "http://localhost:11434/v1";
    local.model = "llama3.2";
    check(local.isLocal(), "localhost is a local service");
    check(local.isUsable(), "a local service needs no API key");
    check(local.endpoint() == "http://localhost:11434/v1/chat/completions",
          "the local endpoint is the chat completions path");
    check(local.modelsEndpoint() == "http://localhost:11434/v1/models",
          "the model list endpoint is the models path");

    AiSettings loopback;
    loopback.baseUrl = "http://127.0.0.1:11434/v1";
    loopback.model = "llama3.2";
    check(loopback.isLocal(), "127.0.0.1 is a local service");

    AiSettings remote;
    remote.baseUrl = "https://api.openai.com/v1";
    remote.model = "gpt-4o-mini";
    check(!remote.isLocal(), "a remote service is not local");
    check(!remote.isUsable(), "a remote service needs an API key");
    remote.apiKey = "test-key";
    check(remote.isUsable(), "a remote service with a key is usable");

    AiSettings noModel;
    noModel.baseUrl = "http://localhost:11434/v1";
    noModel.model.clear();
    check(!noModel.isUsable(), "a service without a model is not usable");

    DialogueBrief brief;
    brief.npcName = "Myron";
    brief.playerName = "Chosen One";
    brief.topic = "a job offer";
    brief.tone = "Sarcastic";
    brief.setting = "The Den";
    brief.nodeCount = 6;
    brief.optionsPerNode = 3;
    brief.includeCombat = true;

    // --- Prompt -------------------------------------------------------------
    const QString prompt = DialogueGenerator::buildPrompt(brief);
    check(prompt.contains("Myron"), "prompt names the NPC");
    check(prompt.contains("a job offer"), "prompt has the topic");
    check(prompt.contains("\"nodes\""), "prompt shows the JSON shape");
    check(prompt.contains("6 nodes"), "prompt has the node count");
    check(prompt.contains("Sarcastic"), "prompt has the tone");
    check(DialogueGenerator::systemPrompt().contains("JSON"), "system prompt asks for JSON");

    // --- Offline templates --------------------------------------------------
    const DialogueSpec spec = DialogueGenerator::fromTemplate(brief);
    check(spec.isValid(), "template dialogue is valid");
    check(spec.nodes.size() == 6, "template has the asked node count");
    check(spec.nodes.first().key == "start", "template starts at 'start'");
    check(spec.nodes.first().speaker == "Myron", "template uses the NPC name");
    check(spec.toPlainText().contains("Myron"), "preview shows the speaker");

    QSet<QString> keys;
    for (const GeneratedNode& node : spec.nodes) {
        keys.insert(node.key);
    }
    check(keys.size() == spec.nodes.size(), "template keys are unique");

    bool targetsOk = true;
    bool hasCombat = false;
    for (const GeneratedNode& node : spec.nodes) {
        for (const GeneratedOption& option : node.options) {
            if (option.target == "combat") {
                hasCombat = true;
                continue;
            }
            if (option.target == "end") {
                continue;
            }
            if (!keys.contains(option.target) || option.target == node.key) {
                targetsOk = false;
            }
        }
    }
    check(targetsOk, "every template option points at a real node");
    check(hasCombat, "template adds a combat option");

    DialogueBrief noFight = brief;
    noFight.includeCombat = false;
    noFight.nodeCount = 4;
    const DialogueSpec plain = DialogueGenerator::fromTemplate(noFight);
    check(plain.nodes.size() == 4, "template keeps the minimum node count");
    bool combatInPlain = false;
    for (const GeneratedNode& node : plain.nodes) {
        for (const GeneratedOption& option : node.options) {
            if (option.target == "combat") {
                combatInPlain = true;
            }
        }
    }
    check(!combatInPlain, "no combat option when the brief does not ask for it");

    // --- Insertion into a model --------------------------------------------
    DialogueModel model;
    const AppliedDialogue applied = applyDialogue(spec, model, QPointF(100, 100));
    check(applied.nodeIds.size() == spec.nodes.size(), "every node was added");
    check(model.nodeCount() == spec.nodes.size(), "model node count matches");
    check(model.hasNode(applied.startNodeId), "the start node is in the model");

    bool linksOk = true;
    bool combatInModel = false;
    for (const QSharedPointer<Node>& node : model.allNodes()) {
        for (const PlayerOption& option : node->playerOptions()) {
            if (option.targetType == PlayerOption::TargetType::Node
                && !model.hasNode(option.targetNodeId)) {
                linksOk = false;
            }
            if (option.targetType == PlayerOption::TargetType::Combat) {
                combatInModel = true;
            }
        }
    }
    check(linksOk, "no option points at a missing node");
    check(combatInModel, "the combat option reached the model");
    check(!model.validate().join(" ").contains("points to missing node"),
          "validation finds no broken option target");

    // --- AI reply parsing ---------------------------------------------------
    const QString reply = QStringLiteral(
        "Here is the dialogue:\n```json\n"
        "{\"title\":\"Test\",\"nodes\":["
        "{\"key\":\"start\",\"speaker\":\"Myron\",\"text\":\"Hello.\",\"options\":["
        "{\"text\":\"Go on.\",\"target\":\"more\"},{\"text\":\"Bye.\",\"target\":\"nowhere\"}]},"
        "{\"key\":\"more\",\"speaker\":\"Myron\",\"text\":\"More text.\",\"options\":["
        "{\"text\":\"Fight.\",\"target\":\"fight\"}]},"
        "{\"id\":\"extra\",\"speaker\":\"Myron\",\"text\":\"No options here.\"}]}\n"
        "```\nI hope this helps.");

    QString error;
    const DialogueSpec parsed = DialogueSpec::fromJson(reply, &error);
    check(parsed.isValid(), QString("fenced JSON parses: %1").arg(error));
    check(parsed.title == "Test", "the title is read");
    check(parsed.nodes.size() == 3, "all three nodes are read");
    check(parsed.nodes.at(0).key == "start", "the start key is kept");
    check(parsed.nodes.at(0).options.at(0).target == "more", "a real key target is kept");
    check(parsed.nodes.at(0).options.at(1).target == "end", "an unknown target becomes 'end'");
    check(parsed.nodes.at(1).options.at(0).target == "combat", "a fight target becomes 'combat'");
    check(parsed.nodes.at(2).key == "extra", "the 'id' field is used as a key");
    check(parsed.nodes.at(2).options.size() == 1,
          "a node without options gets a way to end");

    // --- Rejected reply -----------------------------------------------------
    QString badError;
    const DialogueSpec bad = DialogueSpec::fromJson("I cannot write that today.", &badError);
    check(!bad.isValid(), "text without JSON is rejected");
    check(!badError.isEmpty(), "the rejection has a message");

    QString shapeError;
    const DialogueSpec wrongShape = DialogueSpec::fromJson("{\"lines\":[]}", &shapeError);
    check(!wrongShape.isValid(), "JSON without a node list is rejected");
    check(!shapeError.isEmpty(), "the shape error has a message");

    // --- Empty input --------------------------------------------------------
    DialogueModel emptyModel;
    const AppliedDialogue nothing = applyDialogue(DialogueSpec(), emptyModel);
    check(nothing.nodeIds.isEmpty() && emptyModel.nodeCount() == 0,
          "an empty dialogue adds no nodes");

    if (failures == 0) {
        qInfo("ALL GENERATOR CHECKS PASSED");
        return 0;
    }
    qWarning("%d generator check(s) failed", failures);
    return 1;
}
