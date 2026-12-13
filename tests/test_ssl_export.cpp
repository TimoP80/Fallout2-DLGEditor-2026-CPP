// Headless check for the Fallout 2 .ssl export.
// Covers the template, the headers path, the message IDs and the option
// functions (GOption, NOption, BOption).

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QSharedPointer>
#include <QString>
#include <QTemporaryDir>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "fallout2/fallout2_compat.h"
#include "storage/project_storage.h"

using namespace Fallout2;

namespace {

QString readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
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

    QTemporaryDir dir;
    check(dir.isValid(), "temporary folder is ready");
    if (!dir.isValid()) {
        return 1;
    }

    DialogueModel model;

    auto first = QSharedPointer<Node>(new Node(QStringLiteral("Node001")));
    first->setSpeaker(QStringLiteral("Abraham"));
    first->setDialogueText(QStringLiteral("Hello, primate."));
    first->setComments(QStringLiteral("Entry node."));

    PlayerOption good;
    good.text = QStringLiteral("I like you.");
    good.targetType = PlayerOption::TargetType::Node;
    good.targetNodeId = QStringLiteral("Node002");
    good.reaction = PlayerOption::Reaction::Good;

    PlayerOption neutral;
    neutral.text = QStringLiteral("Attack.");
    neutral.targetType = PlayerOption::TargetType::Combat;

    PlayerOption bad;
    bad.text = QStringLiteral("You are useless.");
    bad.targetType = PlayerOption::TargetType::EndDialogue;
    bad.reaction = PlayerOption::Reaction::Bad;

    first->addPlayerOption(good);
    first->addPlayerOption(neutral);
    first->addPlayerOption(bad);
    model.addNode(first);

    auto second = QSharedPointer<Node>(new Node(QStringLiteral("Node002")));
    second->setSpeaker(QStringLiteral("Abraham"));
    second->setDialogueText(QStringLiteral("I am the overseer."));

    PlayerOption bye;
    bye.text = QStringLiteral("Bye.");
    bye.targetType = PlayerOption::TargetType::EndDialogue;
    second->addPlayerOption(bye);
    model.addNode(second);

    // -- Export with a headers folder that has a trailing slash --------------
    const QString path = dir.filePath(QStringLiteral("abraham.ssl"));
    Fallout2Compat compat;
    compat.setHeadersPath(QStringLiteral("C:/Games/Fallout2/HEADERS/"));
    const ExportResult result = compat.exportSsl(&model, path);

    check(result.success, "the export succeeds");
    check(result.error.isEmpty(), "the export reports no error");
    check(result.entriesWritten == 2, "two node procedures are written");

    const QString text = readFile(path);
    check(!text.isEmpty(), "the file has content");

    // Template frame
    check(text.contains(QStringLiteral("SCRIPT_ABRAHAM")), "the script name is in the file");
    check(text.contains(QStringLiteral("#define NPC_REACTION_VAR")), "the template defines are kept");
    check(text.contains(QStringLiteral("variable temp;")), "the template helper variable is kept");
    check(text.contains(QStringLiteral("procedure Node998 begin")), "Node998 comes from the template");
    check(text.contains(QStringLiteral("procedure Node999 begin")), "Node999 comes from the template");
    check(!text.contains(QStringLiteral("##")), "no template token is left in the file");

    // Headers path
    check(text.contains(QStringLiteral("#include \"C:\\Games\\Fallout2\\HEADERS\\define.h\"")),
          "the headers folder is in the define.h include");
    check(text.contains(QStringLiteral("#include \"C:\\Games\\Fallout2\\HEADERS\\command.h\"")),
          "the headers folder is in the command.h include");

    // Dialogue nodes
    check(text.contains(QStringLiteral("procedure Node001;")), "Node001 has a forward declaration");
    check(text.contains(QStringLiteral("procedure Node001\nbegin")), "Node001 has a procedure");
    check(text.contains(QStringLiteral("call Node001;")), "talk_p_proc calls the entry node");
    check(text.contains(QStringLiteral("Reply(100);")), "the node text is a Reply call");
    check(text.contains(QStringLiteral("GOption(101,Node002,4);")), "a good option is a GOption");
    check(text.contains(QStringLiteral("NOption(102,Node998,4);")), "a neutral combat option is a NOption");
    check(text.contains(QStringLiteral("BOption(103,Node999,4);")), "a bad end option is a BOption");
    check(text.contains(QStringLiteral("//  [100] \"Hello, primate.\"")), "the text is a comment");
    check(text.contains(QStringLiteral("// Entry node.")), "the node notes are in a comment");

    // -- The project file keeps the reaction --------------------------------
    ProjectStorage storage;
    const QString projectPath = dir.filePath(QStringLiteral("abraham.f2dialogue"));
    check(storage.saveProject(&model, projectPath), "the project is saved");

    DialogueModel loaded;
    check(storage.loadProject(&loaded, projectPath), "the project is loaded");
    const QSharedPointer<Node> loadedFirst = loaded.node(QStringLiteral("Node001"));
    check(loadedFirst != nullptr, "the loaded project has Node001");
    if (loadedFirst) {
        const QVector<PlayerOption> options = loadedFirst->playerOptions();
        check(options.size() == 3, "the loaded node has three options");
        if (options.size() == 3) {
            check(options.at(0).reaction == PlayerOption::Reaction::Good,
                  "the good reaction is saved");
            check(options.at(1).reaction == PlayerOption::Reaction::Neutral,
                  "the neutral reaction is saved");
            check(options.at(2).reaction == PlayerOption::Reaction::Bad,
                  "the bad reaction is saved");
        }
    }

    // -- Numeric node IDs and a node without options -------------------------
    DialogueModel numeric;
    auto one = QSharedPointer<Node>(new Node(QStringLiteral("1")));
    one->setSpeaker(QStringLiteral("Abraham"));
    one->setDialogueText(QStringLiteral("One."));
    numeric.addNode(one);

    auto two = QSharedPointer<Node>(new Node(QStringLiteral("2")));
    two->setSpeaker(QStringLiteral("Abraham"));
    two->setDialogueText(QStringLiteral("Two."));
    PlayerOption back;
    back.text = QStringLiteral("Back.");
    back.targetType = PlayerOption::TargetType::Node;
    back.targetNodeId = QStringLiteral("1");
    two->addPlayerOption(back);
    numeric.addNode(two);

    Fallout2Compat numericCompat;
    const QString numericPath = dir.filePath(QStringLiteral("numeric.ssl"));
    const ExportResult numericResult = numericCompat.exportSsl(&numeric, numericPath);
    const QString numericText = readFile(numericPath);

    check(numericResult.success, "the export of numeric node IDs succeeds");
    check(numericText.contains(QStringLiteral("procedure Node1\nbegin")),
          "a numeric node ID becomes the procedure Node1");
    check(!numericText.contains(QStringLiteral("NodeN1")), "the procedure name has no N prefix");
    check(numericText.contains(QStringLiteral("NMessage(100);")),
          "a node without options uses NMessage");
    check(numericText.contains(QStringLiteral("Reply(101);")),
          "a node with options uses Reply");
    check(numericText.contains(QStringLiteral("NOption(102,Node1,4);")),
          "an option points at the Node1 procedure");

    // -- Default headers folder ---------------------------------------------
    Fallout2Compat defaults;
    const QString defaultPath = dir.filePath(QStringLiteral("default.ssl"));
    const ExportResult defaultResult = defaults.exportSsl(&model, defaultPath);
    const QString defaultText = readFile(defaultPath);

    check(defaultResult.success, "the export with the default folder succeeds");
    check(defaults.headersPath() == QStringLiteral("..\\headers"), "the default headers folder is ..\\headers");
    check(defaultText.contains(QStringLiteral("#include \"..\\headers\\define.h\"")),
          "the default headers folder is written");

    if (failures == 0) {
        qInfo() << "All .ssl export checks passed.";
    } else {
        qWarning() << failures << "check(s) failed.";
    }
    return failures == 0 ? 0 : 1;
}
