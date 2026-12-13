// Headless check for the plugin API version 2.
//
// The test loads the example plugins from PLUGIN_TEST_DIR, then checks:
//   - discovery, metadata and categories,
//   - the legacy version 1 adapter (tidy_text),
//   - the DialogueDocument operations and their input checks,
//   - the transaction rollback,
//   - a transformer, a workflow and a validator,
//   - the JSON exporter and importer,
//   - enable and disable.
//
// Build and run it with:
//   cmake --build build --target test-plugin-api
//   build\test-plugin-api.exe

#include <QCoreApplication>
#include <QDebug>

#include <stdexcept>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "plugin/document_transaction.h"
#include "plugin/plugin_guard.h"
#include "plugin/plugin_manager.h"
#include "plugin/qt_dialogue_document.h"

using namespace Fallout2;

namespace {

int findPlugin(const PluginManager& manager, const QString& id)
{
    const QVector<PluginDescription> list = manager.plugins();
    for (int i = 0; i < list.size(); ++i) {
        if (list.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

QString text(const std::string& value)
{
    return QString::fromUtf8(value.c_str());
}

bool hasMessage(const QStringList& messages, const QString& needle)
{
    for (const QString& message : messages) {
        if (message.contains(needle, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

} // namespace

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

    qputenv("F2_PLUGIN_DIR", QByteArray(PLUGIN_TEST_DIR));

    PluginManager manager;
    const int loaded = manager.loadAll();
    for (const QString& error : manager.loadErrors()) {
        qInfo().noquote() << "load error:" << error;
    }

    check(loaded == 6, QString("loaded %1 plugin(s), expected 6").arg(loaded));
    check(manager.loadErrors().isEmpty(), "every example plugin loads");

    // ---- metadata and categories ----

    const int beautifier = findPlugin(manager, "org.codebuff.modtools.beautifier");
    const int statistics = findPlugin(manager, "org.codebuff.modtools.statistics");
    const int validator = findPlugin(manager, "org.codebuff.modtools.dialogue_validator");
    const int batchText = findPlugin(manager, "org.codebuff.modtools.batch_text");
    const int jsonIo = findPlugin(manager, "org.codebuff.modtools.json_io");
    const int tidyText = findPlugin(manager, "org.codebuff.modtools.tidy_text");

    check(beautifier >= 0, "the beautifier plugin is found by ID");
    check(statistics >= 0, "the statistics plugin is found by ID");
    check(validator >= 0, "the validator plugin is found by ID");
    check(batchText >= 0, "the batch text plugin is found by ID");
    check(jsonIo >= 0, "the JSON plugin is found by ID");
    check(tidyText >= 0, "the legacy tidy_text plugin is found by ID");

    if (beautifier < 0 || statistics < 0 || validator < 0 || batchText < 0 || jsonIo < 0
        || tidyText < 0) {
        qWarning() << "The example plugins are not in" << PLUGIN_TEST_DIR;
        return 1;
    }

    const QVector<PluginDescription> plugins = manager.plugins();
    check(plugins.at(beautifier).category == f2::Category::Transformer,
          "the beautifier reports the transformer category");
    check(plugins.at(beautifier).version == "1.0.0", "the beautifier reports its version");
    check(plugins.at(beautifier).author == "Codebuff ModTools", "the beautifier reports its author");
    check(plugins.at(beautifier).apiVersion == 2, "the beautifier uses API version 2");
    check(plugins.at(statistics).category == f2::Category::Workflow,
          "the statistics plugin reports the workflow category");
    check(plugins.at(validator).category == f2::Category::Validator,
          "the validator plugin reports the validator category");
    check(manager.supports(jsonIo, f2::Category::Exporter), "the JSON plugin is an exporter");
    check(manager.supports(jsonIo, f2::Category::Importer), "the JSON plugin is also an importer");
    check(!manager.supports(jsonIo, f2::Category::Validator),
          "the JSON plugin is not a validator");
    check(plugins.at(tidyText).legacy, "tidy_text loads through the legacy adapter");
    check(plugins.at(tidyText).apiVersion == 1, "tidy_text reports API version 1 as a legacy plugin");
    check(plugins.at(tidyText).enabled, "plugins are enabled by default");

    // ---- document API ----

    DialogueModel model;
    QtDialogueDocument document(model);

    const std::string first = document.createNode("first");
    const std::string second = document.createNode("second");
    check(text(first) == "first", "createNode keeps a free ID");
    const std::string unique = document.createNode("first");
    check(text(unique) != "first", "createNode makes a used ID unique");
    document.setSpeaker(first, "Guard");
    document.setDialogue(first, "Hello.");
    document.setComments(first, "a note");
    document.setPosition(first, 10, 20);
    document.setTitle("Test dialogue");

    f2::Option good;
    good.text = "I am fine.";
    good.target = f2::TargetKind::Node;
    good.targetNodeId = second;
    good.reaction = f2::Reaction::Good;
    check(document.addOption(first, good), "addOption accepts an existing node target");

    f2::Option bad;
    bad.text = "Bad link";
    bad.target = f2::TargetKind::Node;
    bad.targetNodeId = "missing";
    check(!document.addOption(first, bad), "addOption rejects a target that does not exist");

    f2::Option ending;
    ending.text = "Bye.";
    ending.target = f2::TargetKind::EndDialogue;
    check(document.addOption(second, ending), "addOption accepts an end-dialogue target");

    f2::Node firstNode = document.node(first);
    check(firstNode.options.size() == 1, "the node has one option");
    check(firstNode.options.at(0).targetNodeId == second, "the option points at the second node");
    check(firstNode.x == 10 && firstNode.y == 20, "the node keeps its position");
    check(document.connections(first).size() == 1, "the option creates a graph link");

    f2::Option moved = firstNode.options.at(0);
    moved.text = "Moved.";
    check(document.setOption(first, 0, moved), "setOption replaces an option");
    check(!document.setOption(first, 5, moved), "setOption rejects a bad index");
    check(!document.setOption(first, 0, bad), "setOption rejects a missing target");
    check(document.moveOption(first, 0, 0), "moveOption keeps an option in place");
    check(!document.moveOption(first, 0, 9), "moveOption rejects a bad index");

    const std::string copy = document.duplicateNode(first);
    check(!copy.empty() && copy != first, "duplicateNode makes a new ID");
    check(document.node(copy).dialogue == "Hello.", "the copy keeps the text");

    check(document.connectNodes(first, copy), "connectNodes adds a link");
    check(document.disconnectNodes(first, copy), "disconnectNodes removes it");
    check(!document.connectNodes(first, "missing"), "connectNodes rejects a missing node");

    check(document.deleteNode(second), "deleteNode removes a node");
    check(!document.node(first).options.empty()
              && document.node(first).options.at(0).target == f2::TargetKind::EndDialogue,
          "an option that pointed at the removed node now ends the dialogue");

    check(document.nodeIds().size() == 3, "the document has three nodes");
    check(document.projectInfo().nodeCount == 3, "projectInfo reports the node count");
    check(document.projectInfo().title == "Test dialogue", "projectInfo reports the title");

    // ---- transaction ----

    const QJsonObject beforeJson = model.toJson();
    {
        DocumentTransaction transaction(model);
        document.setDialogue(first, "Changed text");
        document.createNode("extra");
        check(transaction.changed(), "the transaction sees a change");
        check(transaction.changedFieldCount() > 0, "the transaction counts changed fields");
        transaction.rollback();
    }
    check(model.toJson() == beforeJson, "rollback restores the document exactly");
    check(!model.hasNode("extra"), "rollback removes a node that the run added");

    // A run that adds a validation problem is rolled back, like a failed run
    {
        DocumentTransaction transaction(model);
        const std::string island = document.createNode("island_node");
        check(!island.empty(), "the run added a node without text or speaker");
        check(!transaction.newValidationIssues().isEmpty(),
              "the transaction reports the new validation problem");
        transaction.rollback();
    }
    check(!model.hasNode("island_node"), "the run with a new problem is rolled back");

    // ---- value ownership: a copy belongs to the caller ----

    f2::Node snapshot;
    {
        f2::Node copy = document.node(first);
        copy.dialogue = "changed copy";
        snapshot = document.node(first);
    }
    check(document.node(first).dialogue == "Hello.", "a node copy does not change the document");
    check(snapshot.dialogue == "Hello.", "a node copy keeps its text after the source changes");

    const f2::ProjectInfo info = document.projectInfo();
    document.setTitle("Another title");
    check(info.title == "Test dialogue", "a project info copy does not follow the document");
    document.setTitle("Test dialogue");

    // ---- exception guard ----

    std::string thrown;
    check(f2::guardedCall([] { return true; }, &thrown), "the guard passes a true result");
    check(thrown.empty(), "the guard reports nothing for a normal call");
    thrown.clear();
    check(!f2::guardedCall([] { return false; }, &thrown), "the guard passes a false result");
    thrown.clear();
    check(!f2::guardedCall([]() -> bool { throw std::runtime_error("boom"); }, &thrown),
          "the guard turns an exception into false");
    check(thrown == "boom", "the guard keeps the text of the exception");
    thrown.clear();
    check(!f2::guardedCall([]() -> bool { throw 42; }, &thrown),
          "the guard catches an unknown exception");
    check(thrown == "unknown exception", "the guard describes an unknown exception");

    // ---- transformer: beautifier ----

    DialogueModel beautified;
    QtDialogueDocument beautifiedDoc(beautified);
    const std::string root = beautifiedDoc.createNode("root");
    const std::string left = beautifiedDoc.createNode("left");
    const std::string right = beautifiedDoc.createNode("right");
    f2::Option linkToLeft;
    linkToLeft.text = "Left";
    linkToLeft.target = f2::TargetKind::Node;
    linkToLeft.targetNodeId = left;
    beautifiedDoc.addOption(root, linkToLeft);
    beautifiedDoc.setDialogue(root, "Which way?");
    beautifiedDoc.setDialogue(left, "Left.");
    beautifiedDoc.setDialogue(right, "Right.");

    QString error;
    const int beautifyChanges = manager.applyToModel(beautifier, beautified, &error);
    check(beautifyChanges > 0, QString("the beautifier changed %1 field(s)").arg(beautifyChanges));
    check(error.isEmpty(), QString("the beautifier reports no error: %1").arg(error));
    check(beautified.node(text(root))->position().x() >= 0, "the beautifier set a position");
    check(beautified.nodeCount() == 3, "the beautifier did not add nodes");

    // ---- transformer: batch text ----

    DialogueModel batch;
    auto batchNode = QSharedPointer<Node>(new Node("line"));
    batchNode->setSpeaker("NPC");
    batchNode->setDialogueText("Wait - what...");
    PlayerOption batchOption;
    batchOption.text = "Hm...";
    batchOption.targetType = PlayerOption::TargetType::EndDialogue;
    batchNode->addPlayerOption(batchOption);
    batch.addNode(batchNode);

    const int batchChanges = manager.applyToModel(batchText, batch, &error);
    check(batchChanges == 2, QString("the batch transformer changed %1 text(s), expected 2")
                                 .arg(batchChanges));
    check(batch.node("line")->dialogueText().contains(QString::fromUtf8("\xE2\x80\x94")),
          "the batch transformer wrote an em dash");
    check(batch.node("line")->dialogueText().contains(QString::fromUtf8("\xE2\x80\xA6")),
          "the batch transformer wrote an ellipsis");

    // ---- validator ----

    DialogueModel invalid;
    auto invalidNode = QSharedPointer<Node>(new Node("bad"));
    invalidNode->setSpeaker("NPC");
    invalidNode->setDialogueText("Hello.");
    PlayerOption broken;
    broken.text = "Broken link";
    broken.targetType = PlayerOption::TargetType::Node;
    broken.targetNodeId = "missing";
    invalidNode->addPlayerOption(broken);
    auto unreachable = QSharedPointer<Node>(new Node("island"));
    unreachable->setSpeaker("NPC");
    unreachable->setDialogueText("Alone.");
    invalid.addNode(invalidNode);
    invalid.addNode(unreachable);

    QStringList messages;
    const bool validated = manager.runValidator(validator, invalid, &messages, &error);
    check(validated, QString("the validator ran: %1").arg(error));
    check(hasMessage(messages, "missing node"), "the validator reports the missing target");
    check(hasMessage(messages, "not reachable"), "the validator reports the unreachable node");
    check(invalid.node("bad")->playerOptions().first().targetNodeId == "missing",
          "the validator did not change the document");

    // ---- JSON exporter and importer ----

    QTemporaryDir folder;
    check(folder.isValid(), "a temporary folder is ready");
    const QString jsonPath = folder.filePath("dialogue.json");

    DialogueModel source;
    QtDialogueDocument sourceDoc(source);
    const std::string sourceA = sourceDoc.createNode("alpha");
    const std::string sourceB = sourceDoc.createNode("beta");
    sourceDoc.setSpeaker(sourceA, "Guard");
    sourceDoc.setSpeaker(sourceB, "Guard");
    sourceDoc.setDialogue(sourceA, "Hello there.");
    sourceDoc.setDialogue(sourceB, "Goodbye.");
    f2::Option juliaOption;
    juliaOption.text = "Go on.";
    juliaOption.target = f2::TargetKind::Node;
    juliaOption.targetNodeId = sourceB;
    juliaOption.reaction = f2::Reaction::Neutral;
    sourceDoc.addOption(sourceA, juliaOption);

    messages.clear();
    check(manager.runExporter(jsonIo, source, jsonPath, &messages, &error),
          QString("the JSON exporter ran: %1").arg(error));
    check(QFileInfo::exists(jsonPath), "the JSON file exists");

    DialogueModel imported;
    messages.clear();
    const bool importedOk = manager.runImporter(jsonIo, imported, jsonPath, &messages, &error);
    check(importedOk, QString("the JSON importer ran: %1 %2")
                          .arg(error, messages.join(QStringLiteral("; "))));
    check(imported.nodeCount() == 2, QString("the import made %1 node(s), expected 2")
                                         .arg(imported.nodeCount()));
    check(imported.node("alpha") && imported.node("alpha")->dialogueText() == "Hello there.",
          "the imported text matches");
    check(imported.node("alpha") && imported.node("alpha")->playerOptions().size() == 1
              && imported.node("alpha")->playerOptions().first().targetNodeId == "beta",
          "the imported option keeps its target");

    // A bad file must leave the document alone
    const QString brokenPath = folder.filePath("broken.json");
    QFile brokenFile(brokenPath);
    if (brokenFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        brokenFile.write("this is not json");
        brokenFile.close();
    }
    const int countBefore = imported.nodeCount();
    messages.clear();
    const bool importedBad = manager.runImporter(jsonIo, imported, brokenPath, &messages, &error);
    check(!importedBad, "the importer rejects a broken file");
    check(imported.nodeCount() == countBefore, "the failed import is rolled back");

    // ---- legacy adapter ----

    DialogueModel legacy;
    auto legacyNode = QSharedPointer<Node>(new Node("n1"));
    legacyNode->setSpeaker("Guard");
    legacyNode->setDialogueText("  Hello    there.  ");
    legacyNode->setComments("note   with   spaces");
    PlayerOption legacyOption;
    legacyOption.text = "I  am  fine.";
    legacyOption.targetType = PlayerOption::TargetType::EndDialogue;
    legacyNode->addPlayerOption(legacyOption);
    legacy.addNode(legacyNode);

    const int legacyChanges = manager.applyToModel(tidyText, legacy, &error);
    check(legacyChanges == 3, QString("the legacy plugin changed %1 field(s), expected 3")
                                  .arg(legacyChanges));
    check(legacy.node("n1")->dialogueText() == "Hello there.",
          "the legacy plugin changed the dialogue text");
    check(legacy.node("n1")->playerOptions().first().text == "I am fine.",
          "the legacy plugin changed the option text");

    // ---- enable and disable ----

    manager.setEnabled(batchText, false);
    check(!manager.isEnabled(batchText), "a plugin can be disabled");
    const int disabledChanges = manager.applyToModel(batchText, batch, &error);
    check(disabledChanges == -1, "a disabled plugin does not run");
    check(error.contains("disabled"), QString("the error names the disabled plugin: %1").arg(error));
    manager.setEnabled(batchText, true);
    check(manager.isEnabled(batchText), "a plugin can be enabled again");

    // ---- workflow ----

    check(manager.applyToModel(statistics, batch, &error) == 0,
          QString("the statistics workflow leaves the document unchanged: %1").arg(error));

    if (failures == 0) {
        qInfo("ALL PLUGIN API CHECKS PASSED");
        return 0;
    }
    qWarning("%d plugin API check(s) failed", failures);
    return 1;
}
