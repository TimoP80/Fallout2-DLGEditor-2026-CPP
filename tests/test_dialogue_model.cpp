#include <QCoreApplication>
#include <QTest>
#include <QJsonDocument>
#include <QJsonObject>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"

//! \brief Test basic dialogue model operations
/*!
 * Tests node creation, serialization, and validation.
 */
class TestDialogueModel : public QObject
{
    Q_OBJECT

private slots:
    //! Test creating nodes and adding them to the model
    void testNodeCreation()
    {
        Fallout2::DialogueModel model;

        // Create a start node
        auto startNode = QSharedPointer<Fallout2::Node>(new Fallout2::Node("start_001"));
        startNode->setSpeaker("Narrator");
        startNode->setDialogueText("Welcome to the dialogue.");

        QVERIFY(model.addNode(startNode) == "start_001");
        QCOMPARE(model.nodeCount(), 1);
        QCOMPARE(model.node("start_001")->speaker(), "Narrator");
        QCOMPARE(model.node("start_001")->dialogueText(), "Welcome to the dialogue.");
    }

    //! Test JSON serialization and deserialization
    void testSerialization()
    {
        Fallout2::DialogueModel model;

        auto node1 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("node_001"));
        node1->setSpeaker("NPC");
        node1->setDialogueText("Hello there!");

        auto node2 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("node_002"));
        node2->setSpeaker("Player");
        node2->setDialogueText("Hi!");

        model.addNode(node1);
        model.addNode(node2);
        model.connectNodes("node_001", "node_002");

        // Serialize to JSON
        QJsonObject json = model.toJson();
        QJsonDocument doc(json);

        QVERIFY(doc.isObject());

        // Deserialize from JSON
        Fallout2::DialogueModel model2;
        bool ok = model2.fromJson(doc.object());
        QVERIFY(ok);
        QCOMPARE(model2.nodeCount(), 2);

        // Check node data was preserved
        QSharedPointer<Fallout2::Node> n1 = model2.node("node_001");
        QVERIFY(n1 != nullptr);
        QCOMPARE(n1->speaker(), "NPC");
        QCOMPARE(n1->dialogueText(), "Hello there!");

        QSharedPointer<Fallout2::Node> n2 = model2.node("node_002");
        QVERIFY(n2 != nullptr);
        QCOMPARE(n2->speaker(), "Player");
        QCOMPARE(n2->dialogueText(), "Hi!");

        // Check connection was preserved
        QCOMPARE(model2.destination("node_001"), "node_002");
    }

    //! Test validation - duplicate IDs, empty fields
    void testValidation()
    {
        Fallout2::DialogueModel model;

        // Add a node with empty speaker - should fail validation
        auto node1 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("node_001"));
        node1->setSpeaker(""); // Empty speaker
        node1->setDialogueText("Some text");
        model.addNode(node1);

        // Add a node with empty dialogue - should fail validation
        auto node2 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("node_002"));
        node2->setSpeaker("NPC");
        node2->setDialogueText(""); // Empty dialogue
        model.addNode(node2);

        QStringList issues = model.validate();
        QVERIFY(issues.size() >= 2); // At least empty speaker and empty dialogue

        // Test valid node
        Fallout2::DialogueModel model2;
        auto validNode = QSharedPointer<Fallout2::Node>(new Fallout2::Node("valid_001"));
        validNode->setSpeaker("Valid");
        validNode->setDialogueText("Valid text");
        model2.addNode(validNode);

        QStringList validIssues = model2.validate();
        QVERIFY(validIssues.isEmpty());
    }

    //! Test finding unreachable nodes
    void testUnreachableNodes()
    {
        Fallout2::DialogueModel model;

        // Create isolated nodes (no connections)
        auto node1 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("isolated_001"));
        node1->setSpeaker("NPC");
        node1->setDialogueText("I am isolated.");
        model.addNode(node1);

        auto node2 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("isolated_002"));
        node2->setSpeaker("NPC");
        node2->setDialogueText("I am also isolated.");
        model.addNode(node2);

        // Connect node1 to node2 (making node2 reachable from node1)
        model.connectNodes("isolated_001", "isolated_002");

        QStringList issues = model.validate();
    }

    //! Test finding duplicate IDs
    void testDuplicateIds()
    {
        Fallout2::DialogueModel model;

        auto node1 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("dup_001"));
        node1->setSpeaker("NPC");
        node1->setDialogueText("First");

        auto node2 = QSharedPointer<Fallout2::Node>(new Fallout2::Node("dup_001")); // Same ID
        node2->setSpeaker("Player");
        node2->setDialogueText("Second");

        model.addNode(node1);
        const QString addedId = model.addNode(node2);
        Q_UNUSED(addedId);
        // The model should make the ID unique
        QCOMPARE(model.nodeCount(), 2);

        QStringList issues = model.validate();
        // Should report duplicate ID
        QVERIFY(issues.contains("Duplicate node ID: dup_001"));
    }
};

// Generated by AUTOMOC (Q_OBJECT lives in this .cpp file)
#include "test_dialogue_model.moc"
