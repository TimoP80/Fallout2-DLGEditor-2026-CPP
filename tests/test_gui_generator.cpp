// GUI check for the dialogue generator and the project round-trip.
// Run it with the offscreen platform, for example:
//   set QT_QPA_PLATFORM=offscreen
//   test-gui-generator.exe

#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSharedPointer>
#include <QTemporaryDir>
#include <QtTest>

#include "app/main_window.h"
#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "generator/generator_wizard.h"
#include "storage/project_storage.h"

using namespace Fallout2;

namespace {

//! Fill the brief and press Generate; the AI check box stays empty
void generateWithTemplates(GeneratorWizard& wizard, const QString& npc, const QString& topic)
{
    auto* npcEdit = wizard.findChild<QLineEdit*>(QStringLiteral("npcEdit"));
    auto* topicEdit = wizard.findChild<QLineEdit*>(QStringLiteral("topicEdit"));
    auto* generate = wizard.findChild<QPushButton*>(QStringLiteral("generateButton"));
    if (!npcEdit || !topicEdit || !generate) {
        return;
    }

    npcEdit->setText(npc);
    topicEdit->setText(topic);
    generate->click();
}

} // namespace

//! Checks the generator window and the file it writes into the editor
class GuiGeneratorTest : public QObject
{
    Q_OBJECT

private slots:
    void wizardOpensWithGenerateOnly();
    void templateGenerationFillsThePreview();
    void savedProjectOpensInTheEditor();
    void editorRoundTripKeepsTheNodes();
};

void GuiGeneratorTest::wizardOpensWithGenerateOnly()
{
    GeneratorWizard wizard;
    QCOMPARE(wizard.windowTitle(), QStringLiteral("Dialogue Generator"));

    auto* generate = wizard.findChild<QPushButton*>(QStringLiteral("generateButton"));
    auto* save = wizard.findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(generate);
    QVERIFY(save);
    QVERIFY(generate->isEnabled());
    QVERIFY(!save->isEnabled());

    wizard.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wizard));
    QVERIFY(wizard.isVisible());
}

void GuiGeneratorTest::templateGenerationFillsThePreview()
{
    GeneratorWizard wizard;
    wizard.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wizard));

    generateWithTemplates(wizard, QStringLiteral("Myron"), QStringLiteral("a jet deal"));

    auto* preview = wizard.findChild<QPlainTextEdit*>(QStringLiteral("preview"));
    auto* status = wizard.findChild<QLabel*>(QStringLiteral("statusLabel"));
    auto* save = wizard.findChild<QPushButton*>(QStringLiteral("saveButton"));
    QVERIFY(preview);
    QVERIFY(status);
    QVERIFY(save);

    QVERIFY(!preview->toPlainText().isEmpty());
    QVERIFY(status->text().contains(QStringLiteral("ready")));
    QVERIFY(save->isEnabled());
}

void GuiGeneratorTest::savedProjectOpensInTheEditor()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("gui_project.f2dialogue"));

    GeneratorWizard wizard;
    wizard.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wizard));
    generateWithTemplates(wizard, QStringLiteral("Myron"), QStringLiteral("a jet deal"));
    QVERIFY(wizard.saveProjectFile(path));
    QVERIFY(QFile::exists(path));

    MainWindow window;
    QVERIFY(window.loadProject(path));
    QVERIFY(window.model());

    const int count = window.model()->nodeCount();
    QVERIFY(count > 0);

    auto* nodeList = window.findChild<QListWidget*>(QStringLiteral("nodeList"));
    QVERIFY(nodeList);
    QCOMPARE(nodeList->count(), count);
}

void GuiGeneratorTest::editorRoundTripKeepsTheNodes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("gui_round.f2dialogue"));

    GeneratorWizard wizard;
    wizard.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wizard));
    generateWithTemplates(wizard, QStringLiteral("Myron"), QStringLiteral("a jet deal"));
    QVERIFY(wizard.saveProjectFile(path));

    MainWindow window;
    QVERIFY(window.loadProject(path));

    const QString copy = dir.filePath(QStringLiteral("gui_round_copy.f2dialogue"));
    QVERIFY(window.saveProject(copy));
    QVERIFY(QFile::exists(copy));

    ProjectStorage storage;
    DialogueModel reloaded;
    QVERIFY(storage.loadProject(&reloaded, copy));
    QCOMPARE(reloaded.nodeCount(), window.model()->nodeCount());

    for (const QSharedPointer<Node>& node : reloaded.allNodes()) {
        const QSharedPointer<Node> other = window.model()->node(node->id());
        QVERIFY(other);
        QCOMPARE(other->dialogueText(), node->dialogueText());
        QCOMPARE(other->speaker(), node->speaker());
        QCOMPARE(other->playerOptions().size(), node->playerOptions().size());
    }
}

QTEST_MAIN(GuiGeneratorTest)
#include "test_gui_generator.moc"
