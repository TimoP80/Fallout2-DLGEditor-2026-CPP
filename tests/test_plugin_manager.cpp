// Headless check for the plugin system.
// Loads the example plugin (tidy_text.dll, passed as argv[1]) through the
// plugin manager, runs it on a small model and checks the change.

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "plugin/plugin_manager.h"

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

    // The test folder holds every example plugin. The editor normally scans its
    // own folders; F2_PLUGIN_DIR points it at this folder instead.
    qputenv("F2_PLUGIN_DIR", QByteArray(PLUGIN_TEST_DIR));

    const QString dll = QDir(QStringLiteral(PLUGIN_TEST_DIR)).filePath("tidy_text.dll");
    check(QFileInfo::exists(dll), QString("example plugin exists: %1").arg(dll));

    PluginManager manager;
    const int count = manager.loadAll();
    check(count == 6, QString("loaded %1 plugin(s), expected 6").arg(count));

    int tidyIndex = -1;
    for (int i = 0; i < manager.plugins().size(); ++i) {
        if (manager.plugins().at(i).id == "org.codebuff.modtools.tidy_text") {
            tidyIndex = i;
        }
    }
    check(tidyIndex >= 0, "the tidy_text plugin is in the list");
    if (tidyIndex < 0) {
        qWarning() << "plugin checks failed";
        return 1;
    }

    for (const QString& error : manager.loadErrors()) {
        qWarning().noquote() << "load error:" << error;
    }

    DialogueModel model;
    auto node = QSharedPointer<Node>(new Node("n1"));
    node->setSpeaker("Guard");
    node->setDialogueText("  Hello    there.  ");
    node->setComments("note   with   spaces");
    PlayerOption option;
    option.text = "I  am  fine.";
    option.targetType = PlayerOption::TargetType::EndDialogue;
    node->addPlayerOption(option);
    model.addNode(node);

    QString error;
    const int changes = manager.applyToModel(tidyIndex, model, &error);
    check(changes == 3, QString("changed %1 field(s), expected 3").arg(changes));

    const QSharedPointer<Node> after = model.node("n1");
    check(after && after->dialogueText() == "Hello there.",
          QString("dialogue text is '%1'").arg(after ? after->dialogueText() : QString()));
    check(after && after->comments() == "note with spaces",
          QString("comments are '%1'").arg(after ? after->comments() : QString()));
    check(after && !after->playerOptions().isEmpty()
              && after->playerOptions().first().text == "I am fine.",
          QString("option text is '%1'")
              .arg(after && !after->playerOptions().isEmpty()
                       ? after->playerOptions().first().text
                       : QString()));

    // A second run must find nothing to change.
    check(manager.applyToModel(tidyIndex, model, &error) == 0, "second run changes nothing");

    // Bad index must report an error, not crash.
    check(manager.applyToModel(99, model, &error) == -1, "bad plugin index is rejected");

    if (failures == 0) {
        qInfo("ALL PLUGIN CHECKS PASSED");
        return 0;
    }
    qWarning("%d plugin check(s) failed", failures);
    return 1;
}
