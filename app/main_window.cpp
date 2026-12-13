#include "main_window.h"

#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "fallout2/fallout2_compat.h"
#include "fallout2/fmf_import.h"
#include "graph/scene/dialogue_scene.h"
#include "graph/view/dialogue_view.h"
#include "plugin/plugin_dialog.h"
#include "plugin/plugin_manager.h"
#include "preview/preview_window.h"
#include "storage/project_storage.h"
#include "validation/validator.h"

namespace Fallout2 {

namespace {

//! One-line label for a player option row
QString playerOptionLabel(const PlayerOption& option)
{
    QString target;
    switch (option.targetType) {
    case PlayerOption::TargetType::Node:
        target = option.targetNodeId.isEmpty()
            ? QStringLiteral("-> missing node")
            : QStringLiteral("-> %1").arg(option.targetNodeId);
        break;
    case PlayerOption::TargetType::Combat:
        target = QStringLiteral("-> Combat");
        break;
    case PlayerOption::TargetType::EndDialogue:
        target = QStringLiteral("-> End dialogue");
        break;
    }

    QString text = option.text.trimmed().isEmpty()
        ? QStringLiteral("(no text)")
        : option.text.simplified();
    if (option.reaction == PlayerOption::Reaction::Good) {
        text += QStringLiteral(" [good]");
    } else if (option.reaction == PlayerOption::Reaction::Bad) {
        text += QStringLiteral(" [bad]");
    }
    return QStringLiteral("%1  %2").arg(text, target);
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_model(new DialogueModel())
    , m_storage(new ProjectStorage(this))
    , m_validator(new Validator(this))
    , m_plugins(new PluginManager())
{
    createActions();
    setupUI();
    createMenus();
    createToolBars();
    connectSignals();

    m_scene->setModel(m_model);

    m_plugins->loadAll();
    rebuildPluginMenu();

    updateWindowTitle();
    updateStatus();
    resize(1280, 820);
}

MainWindow::~MainWindow()
{
    delete m_plugins;
}

void MainWindow::setupUI()
{
    // Center: dialogue graph
    m_scene = new DialogueScene(this);
    m_view = new DialogueView(this);
    m_view->setScene(m_scene);
    setCentralWidget(m_view);

    createDocks();
}

void MainWindow::createDocks()
{
    // Left: list of all dialogue nodes
    m_leftSidebar = new QDockWidget("Nodes", this);
    m_leftSidebar->setObjectName("NodesDock");
    QWidget* leftWidget = new QWidget(m_leftSidebar);
    auto* leftLayout = new QVBoxLayout(leftWidget);
    leftLayout->setContentsMargins(4, 4, 4, 4);

    m_nodeList = new QListWidget(leftWidget);
    m_nodeList->setObjectName("nodeList");
    m_nodeList->setSelectionMode(QAbstractItemView::SingleSelection);
    leftLayout->addWidget(m_nodeList, 1);

    auto* nodeButtons = new QHBoxLayout();
    auto* addButton = new QPushButton("Add", leftWidget);
    auto* deleteButton = new QPushButton("Delete", leftWidget);
    connect(addButton, &QPushButton::clicked, this, &MainWindow::onAddNode);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::onDeleteNode);
    nodeButtons->addWidget(addButton);
    nodeButtons->addWidget(deleteButton);
    leftLayout->addLayout(nodeButtons);

    m_leftSidebar->setWidget(leftWidget);
    addDockWidget(Qt::LeftDockWidgetArea, m_leftSidebar);

    // Right: properties of the selected node
    m_rightSidebar = new QDockWidget("Node Properties", this);
    m_rightSidebar->setObjectName("PropertiesDock");
    QWidget* rightWidget = new QWidget(m_rightSidebar);
    auto* form = new QFormLayout(rightWidget);

    m_nodeIdLabel = new QLabel("-", rightWidget);
    m_nodeIdLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_speakerEdit = new QLineEdit(rightWidget);
    m_dialogueEdit = new QPlainTextEdit(rightWidget);
    m_dialogueEdit->setMinimumHeight(140);
    m_commentEdit = new QPlainTextEdit(rightWidget);
    m_commentEdit->setMinimumHeight(70);

    form->addRow("ID:", m_nodeIdLabel);
    form->addRow("Speaker:", m_speakerEdit);
    form->addRow("Dialogue:", m_dialogueEdit);
    form->addRow("Comments:", m_commentEdit);

    // Player options: the replies the player can pick on this node
    auto* optionsHeader = new QLabel("<b>Player Options</b>", rightWidget);
    form->addRow(optionsHeader);

    m_optionList = new QListWidget(rightWidget);
    m_optionList->setMinimumHeight(90);
    m_optionList->setSelectionMode(QAbstractItemView::SingleSelection);
    form->addRow(m_optionList);

    auto* optionButtonRow = new QWidget(rightWidget);
    auto* optionButtonLayout = new QHBoxLayout(optionButtonRow);
    optionButtonLayout->setContentsMargins(0, 0, 0, 0);
    m_addOptionButton = new QPushButton("Add Option", optionButtonRow);
    m_removeOptionButton = new QPushButton("Remove Option", optionButtonRow);
    optionButtonLayout->addWidget(m_addOptionButton);
    optionButtonLayout->addWidget(m_removeOptionButton);
    form->addRow(optionButtonRow);

    m_optionTextEdit = new QLineEdit(rightWidget);
    m_optionTargetTypeCombo = new QComboBox(rightWidget);
    m_optionTargetTypeCombo->addItem("Linked node", int(PlayerOption::TargetType::Node));
    m_optionTargetTypeCombo->addItem("Combat", int(PlayerOption::TargetType::Combat));
    m_optionTargetTypeCombo->addItem("End dialogue", int(PlayerOption::TargetType::EndDialogue));
    m_optionTargetNodeCombo = new QComboBox(rightWidget);
    m_optionReactionCombo = new QComboBox(rightWidget);
    m_optionReactionCombo->addItem("Good", int(PlayerOption::Reaction::Good));
    m_optionReactionCombo->addItem("Neutral", int(PlayerOption::Reaction::Neutral));
    m_optionReactionCombo->addItem("Bad", int(PlayerOption::Reaction::Bad));

    form->addRow("Option text:", m_optionTextEdit);
    form->addRow("Option goes to:", m_optionTargetTypeCombo);
    form->addRow("Target node:", m_optionTargetNodeCombo);
    form->addRow("NPC reaction:", m_optionReactionCombo);

    m_rightSidebar->setWidget(rightWidget);
    m_rightSidebar->setMinimumWidth(320);
    addDockWidget(Qt::RightDockWidgetArea, m_rightSidebar);

    // Bottom: validation and preview
    m_bottomPanel = new QDockWidget("Output", this);
    m_bottomPanel->setObjectName("OutputDock");
    m_bottomTabs = new QTabWidget(m_bottomPanel);

    m_validationList = new QListWidget(m_bottomTabs);
    m_bottomTabs->addTab(m_validationList, "Validation");

    m_preview = new PreviewWindow(m_bottomTabs);
    m_bottomTabs->addTab(m_preview, "Preview");

    m_bottomPanel->setWidget(m_bottomTabs);
    addDockWidget(Qt::BottomDockWidgetArea, m_bottomPanel);
    resizeDocks({m_bottomPanel}, {180}, Qt::Vertical);

    showProperties(nullptr);
}

void MainWindow::createActions()
{
    m_newAct = new QAction("&New", this);
    m_newAct->setShortcut(QKeySequence::New);
    m_openAct = new QAction("&Open...", this);
    m_openAct->setShortcut(QKeySequence::Open);
    m_importFmfAct = new QAction("Import Fan Made Fallout (&fmf)...", this);
    m_saveAct = new QAction("&Save", this);
    m_saveAct->setShortcut(QKeySequence::Save);
    m_saveAsAct = new QAction("Save &As...", this);
    m_saveAsAct->setShortcut(QKeySequence::SaveAs);
    m_exportMsgAct = new QAction("Fallout 2 .&msg...", this);
    m_exportSslAct = new QAction("Fallout 2 .&ssl...", this);
    m_headersPathAct = new QAction("SSL Headers &Folder...", this);
    m_exitAct = new QAction("E&xit", this);
    m_exitAct->setShortcut(QKeySequence::Quit);

    m_addNodeAct = new QAction("Add &Node", this);
    m_addNodeAct->setShortcut(QKeySequence("Ctrl+Shift+N"));
    m_duplicateAct = new QAction("D&uplicate Node", this);
    m_duplicateAct->setShortcut(QKeySequence("Ctrl+D"));
    m_deleteAct = new QAction("De&lete Node", this);
    m_deleteAct->setShortcut(QKeySequence::Delete);
    m_connectAct = new QAction("&Connect Selected", this);
    m_connectAct->setShortcut(QKeySequence("Ctrl+L"));
    m_disconnectAct = new QAction("Disconnec&t Selected", this);

    m_validateAct = new QAction("&Validate", this);
    m_validateAct->setShortcut(QKeySequence(Qt::Key_F5));
    m_previewAct = new QAction("&Preview from Selected", this);
    m_previewAct->setShortcut(QKeySequence(Qt::Key_F6));

    m_zoomInAct = new QAction("Zoom &In", this);
    m_zoomInAct->setShortcut(QKeySequence::ZoomIn);
    m_zoomOutAct = new QAction("Zoom &Out", this);
    m_zoomOutAct->setShortcut(QKeySequence::ZoomOut);
    m_fitAct = new QAction("&Fit Graph", this);
    m_fitAct->setShortcut(QKeySequence("Ctrl+0"));

    m_aboutAct = new QAction("&About", this);

    m_managePluginsAct = new QAction("&Manage Plugins...", this);
    m_reloadPluginsAct = new QAction("&Reload Plugins", this);
    m_openPluginFolderAct = new QAction("Open Plugin &Folder", this);
    m_createPluginAct = new QAction("&Create Plugin...", this);
    m_createDialogueAct = new QAction("&Dialogue Generator...", this);
    m_aboutPluginsAct = new QAction("&About Plugins", this);

    m_deleteAct->setEnabled(false);
    m_duplicateAct->setEnabled(false);
    m_connectAct->setEnabled(false);
    m_disconnectAct->setEnabled(false);
    m_previewAct->setEnabled(false);
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu("&File");
    fileMenu->addAction(m_newAct);
    fileMenu->addAction(m_openAct);
    fileMenu->addAction(m_importFmfAct);
    fileMenu->addSeparator();
    fileMenu->addAction(m_saveAct);
    fileMenu->addAction(m_saveAsAct);
    fileMenu->addSeparator();
    QMenu* exportMenu = fileMenu->addMenu("&Export");
    exportMenu->addAction(m_exportMsgAct);
    exportMenu->addAction(m_exportSslAct);
    exportMenu->addSeparator();
    exportMenu->addAction(m_headersPathAct);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exitAct);

    QMenu* editMenu = menuBar()->addMenu("&Edit");
    editMenu->addAction(m_addNodeAct);
    editMenu->addAction(m_duplicateAct);
    editMenu->addAction(m_deleteAct);
    editMenu->addSeparator();
    editMenu->addAction(m_connectAct);
    editMenu->addAction(m_disconnectAct);

    QMenu* dialogueMenu = menuBar()->addMenu("&Dialogue");
    dialogueMenu->addAction(m_previewAct);
    dialogueMenu->addAction(m_validateAct);

    QMenu* toolsMenu = menuBar()->addMenu("&Tools");
    toolsMenu->addAction(m_managePluginsAct);
    m_pluginsMenu = toolsMenu->addMenu("&Plugins");
    toolsMenu->addSeparator();
    toolsMenu->addAction(m_createDialogueAct);
    toolsMenu->addAction(m_createPluginAct);
    toolsMenu->addAction(m_reloadPluginsAct);
    toolsMenu->addAction(m_openPluginFolderAct);
    toolsMenu->addAction(m_aboutPluginsAct);

    QMenu* viewMenu = menuBar()->addMenu("&View");
    viewMenu->addAction(m_zoomInAct);
    viewMenu->addAction(m_zoomOutAct);
    viewMenu->addAction(m_fitAct);
    viewMenu->addSeparator();
    viewMenu->addAction(m_leftSidebar->toggleViewAction());
    viewMenu->addAction(m_rightSidebar->toggleViewAction());
    viewMenu->addAction(m_bottomPanel->toggleViewAction());

    QMenu* helpMenu = menuBar()->addMenu("&Help");
    helpMenu->addAction(m_aboutAct);
}

void MainWindow::createToolBars()
{
    m_toolBar = addToolBar("Main Toolbar");
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_toolBar->setMovable(false);

    m_toolBar->addAction(m_newAct);
    m_toolBar->addAction(m_openAct);
    m_toolBar->addAction(m_saveAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_addNodeAct);
    m_toolBar->addAction(m_duplicateAct);
    m_toolBar->addAction(m_deleteAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_connectAct);
    m_toolBar->addAction(m_disconnectAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_validateAct);
    m_toolBar->addAction(m_previewAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_zoomInAct);
    m_toolBar->addAction(m_zoomOutAct);
    m_toolBar->addAction(m_fitAct);

    m_statusLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_statusLabel);
}

void MainWindow::connectSignals()
{
    connect(m_exitAct, &QAction::triggered, this, &QMainWindow::close);

    connect(m_newAct, &QAction::triggered, this, &MainWindow::onNewProject);
    connect(m_openAct, &QAction::triggered, this, &MainWindow::onOpenProject);
    connect(m_importFmfAct, &QAction::triggered, this, &MainWindow::onImportFmf);
    connect(m_saveAct, &QAction::triggered, this, &MainWindow::onSaveProject);
    connect(m_saveAsAct, &QAction::triggered, this, &MainWindow::onSaveProjectAs);
    connect(m_exportMsgAct, &QAction::triggered, this, &MainWindow::onExportMsg);
    connect(m_exportSslAct, &QAction::triggered, this, &MainWindow::onExportSsl);
    connect(m_headersPathAct, &QAction::triggered, this, &MainWindow::onSetHeadersPath);

    connect(m_managePluginsAct, &QAction::triggered, this, &MainWindow::onManagePlugins);
    connect(m_reloadPluginsAct, &QAction::triggered, this, &MainWindow::onReloadPlugins);
    connect(m_openPluginFolderAct, &QAction::triggered, this, &MainWindow::onOpenPluginFolder);
    connect(m_createPluginAct, &QAction::triggered, this, &MainWindow::onCreatePlugin);
    connect(m_createDialogueAct, &QAction::triggered, this, &MainWindow::onCreateDialogue);
    connect(m_aboutPluginsAct, &QAction::triggered, this, &MainWindow::onAboutPlugins);

    connect(m_addNodeAct, &QAction::triggered, this, &MainWindow::onAddNode);
    connect(m_duplicateAct, &QAction::triggered, this, &MainWindow::onDuplicateNode);
    connect(m_deleteAct, &QAction::triggered, this, &MainWindow::onDeleteNode);
    connect(m_connectAct, &QAction::triggered, this, &MainWindow::onConnectSelected);
    connect(m_disconnectAct, &QAction::triggered, this, &MainWindow::onDisconnectSelected);

    connect(m_validateAct, &QAction::triggered, this, &MainWindow::onValidate);
    connect(m_previewAct, &QAction::triggered, this, &MainWindow::onPreviewFromSelected);
    connect(m_aboutAct, &QAction::triggered, this, &MainWindow::onAbout);

    connect(m_zoomInAct, &QAction::triggered, this, [this]() { m_view->zoomIn(); });
    connect(m_zoomOutAct, &QAction::triggered, this, [this]() { m_view->zoomOut(); });
    connect(m_fitAct, &QAction::triggered, m_view, &DialogueView::fitAll);

    // Delete only while the graph has focus, so text editing keeps its Delete key
    m_view->addAction(m_deleteAct);
    m_deleteAct->setShortcutContext(Qt::WidgetWithChildrenShortcut);

    connect(m_nodeList, &QListWidget::itemSelectionChanged, this, [this]() {
        if (m_syncingList) {
            return;
        }
        QListWidgetItem* item = m_nodeList->currentItem();
        if (!item) {
            return;
        }
        const QString id = item->data(Qt::UserRole).toString();
        m_scene->selectNode(id);
        m_scene->centerOnNode(id);
    });

    connect(m_speakerEdit, &QLineEdit::textEdited, this, &MainWindow::onPropertiesEdited);
    connect(m_dialogueEdit, &QPlainTextEdit::textChanged, this, &MainWindow::onPropertiesEdited);
    connect(m_commentEdit, &QPlainTextEdit::textChanged, this, &MainWindow::onPropertiesEdited);

    connect(m_addOptionButton, &QPushButton::clicked, this, &MainWindow::onAddPlayerOption);
    connect(m_removeOptionButton, &QPushButton::clicked, this, &MainWindow::onRemovePlayerOption);
    connect(m_optionList, &QListWidget::currentRowChanged, this, &MainWindow::onPlayerOptionSelected);
    connect(m_optionTextEdit, &QLineEdit::textEdited, this, &MainWindow::onPlayerOptionEdited);
    connect(m_optionTargetTypeCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onPlayerOptionEdited);
    connect(m_optionTargetNodeCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onPlayerOptionEdited);
    connect(m_optionReactionCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onPlayerOptionEdited);

    connect(m_scene, &DialogueScene::selectionChanged, this, &MainWindow::onSelectionChanged);
    connect(m_scene, &DialogueScene::nodeDoubleClicked, this, [this]() {
        m_dialogueEdit->setFocus();
        m_dialogueEdit->selectAll();
    });
    connect(m_scene, &DialogueScene::nodePositionChanged, this, [this]() {
        markDirty();
    });
    connect(m_scene, &DialogueScene::graphChanged, this, [this]() {
        // A link made or removed on the graph can change option targets
        refreshPlayerOptions();
        markDirty();
        updateStatus();
    });
    connect(m_scene, &DialogueScene::centerOnRequested, this, [this](const QPointF& pos) {
        m_view->centerOn(pos);
    });
    connect(m_view, &DialogueView::zoomChanged, this, [this]() {
        updateStatus();
    });
}

// ---------------------------------------------------------------------------
// Graph selection and properties
// ---------------------------------------------------------------------------

void MainWindow::onSelectionChanged(const QStringList& nodeIds)
{
    m_deleteAct->setEnabled(!nodeIds.isEmpty());
    m_duplicateAct->setEnabled(nodeIds.size() == 1);
    m_connectAct->setEnabled(nodeIds.size() == 2);
    m_disconnectAct->setEnabled(nodeIds.size() == 2);
    m_previewAct->setEnabled(nodeIds.size() == 1);

    if (nodeIds.isEmpty()) {
        showProperties(QSharedPointer<Node>());
    } else {
        showProperties(m_model->node(nodeIds.first()));
    }

    if (!m_syncingList) {
        m_syncingList = true;
        for (int row = 0; row < m_nodeList->count(); ++row) {
            QListWidgetItem* item = m_nodeList->item(row);
            const QString id = item->data(Qt::UserRole).toString();
            item->setSelected(nodeIds.contains(id));
            if (nodeIds.size() == 1 && nodeIds.first() == id) {
                m_nodeList->setCurrentItem(item);
            }
        }
        if (nodeIds.isEmpty()) {
            m_nodeList->clearSelection();
        }
        m_syncingList = false;
    }
}

void MainWindow::showProperties(const QSharedPointer<Node>& node)
{
    m_updatingProperties = true;
    m_propertyNodeId = node ? node->id() : QString();

    const bool hasNode = !node.isNull();
    m_speakerEdit->setEnabled(hasNode);
    m_dialogueEdit->setEnabled(hasNode);
    m_commentEdit->setEnabled(hasNode);

    m_nodeIdLabel->setText(hasNode ? node->id() : QStringLiteral("-"));
    m_speakerEdit->setText(hasNode ? node->speaker() : QString());
    m_dialogueEdit->setPlainText(hasNode ? node->dialogueText() : QString());
    m_commentEdit->setPlainText(hasNode ? node->comments() : QString());

    m_addOptionButton->setEnabled(hasNode);
    m_currentOptionIndex = -1;
    refreshPlayerOptions();

    m_updatingProperties = false;
}

// ---------------------------------------------------------------------------
// Player options
// ---------------------------------------------------------------------------

void MainWindow::refreshPlayerOptions()
{
    m_updatingOptions = true;

    m_optionList->clear();

    const QSharedPointer<Node> node = m_propertyNodeId.isEmpty()
        ? QSharedPointer<Node>()
        : m_model->node(m_propertyNodeId);

    const QVector<PlayerOption> options = node ? node->playerOptions() : QVector<PlayerOption>();
    for (const PlayerOption& option : options) {
        auto* item = new QListWidgetItem(playerOptionLabel(option), m_optionList);
        item->setData(Qt::UserRole, option.text);
    }

    if (m_currentOptionIndex >= options.size()) {
        m_currentOptionIndex = options.size() - 1;
    }
    if (m_currentOptionIndex < -1) {
        m_currentOptionIndex = -1;
    }

    m_optionList->setCurrentRow(m_currentOptionIndex);
    m_updatingOptions = false;

    showPlayerOption(m_currentOptionIndex);
}

void MainWindow::showPlayerOption(int index)
{
    m_updatingOptions = true;

    const QSharedPointer<Node> node = m_propertyNodeId.isEmpty()
        ? QSharedPointer<Node>()
        : m_model->node(m_propertyNodeId);
    const bool hasOption = node && index >= 0 && index < node->playerOptions().size();

    // Target node list: every other node in the project
    m_optionTargetNodeCombo->clear();
    if (node) {
        for (const QSharedPointer<Node>& other : m_model->allNodes()) {
            if (other->id() == node->id()) {
                continue;
            }
            const QString speaker = other->speaker().isEmpty()
                ? QStringLiteral("Unnamed")
                : other->speaker();
            m_optionTargetNodeCombo->addItem(QString("%1 (%2)").arg(speaker, other->id()),
                                             other->id());
        }
    }

    m_optionTextEdit->setEnabled(hasOption);
    m_optionTargetTypeCombo->setEnabled(hasOption);
    m_optionReactionCombo->setEnabled(hasOption);
    m_removeOptionButton->setEnabled(hasOption);

    if (hasOption) {
        const PlayerOption option = node->playerOptions().at(index);
        m_optionTextEdit->setText(option.text);

        const int typeIndex = m_optionTargetTypeCombo->findData(int(option.targetType));
        m_optionTargetTypeCombo->setCurrentIndex(typeIndex >= 0 ? typeIndex : 2);

        const int reactionIndex = m_optionReactionCombo->findData(int(option.reaction));
        m_optionReactionCombo->setCurrentIndex(reactionIndex >= 0 ? reactionIndex : 1);

        if (option.targetType == PlayerOption::TargetType::Node && !option.targetNodeId.isEmpty()) {
            int nodeIndex = m_optionTargetNodeCombo->findData(option.targetNodeId);
            if (nodeIndex < 0) {
                m_optionTargetNodeCombo->addItem(
                    QString("%1 (missing)").arg(option.targetNodeId), option.targetNodeId);
                nodeIndex = m_optionTargetNodeCombo->count() - 1;
            }
            m_optionTargetNodeCombo->setCurrentIndex(nodeIndex);
        }
    } else {
        m_optionTextEdit->clear();
        m_optionTargetTypeCombo->setCurrentIndex(2);
        m_optionReactionCombo->setCurrentIndex(1);
    }

    m_optionTargetNodeCombo->setEnabled(
        hasOption
        && m_optionTargetTypeCombo->currentData().toInt() == int(PlayerOption::TargetType::Node)
        && m_optionTargetNodeCombo->count() > 0);

    m_updatingOptions = false;
}

void MainWindow::onAddPlayerOption()
{
    if (m_propertyNodeId.isEmpty()) {
        return;
    }

    PlayerOption option;
    option.text = QStringLiteral("New player option");
    option.targetType = PlayerOption::TargetType::EndDialogue;
    if (!m_model->addPlayerOption(m_propertyNodeId, option)) {
        return;
    }

    m_currentOptionIndex = m_model->playerOptions(m_propertyNodeId).size() - 1;
    refreshPlayerOptions();

    m_optionTextEdit->setFocus();
    m_optionTextEdit->selectAll();

    m_scene->refreshNode(m_propertyNodeId);
    markDirty();
    updateStatus();
}

void MainWindow::onRemovePlayerOption()
{
    if (m_propertyNodeId.isEmpty()) {
        return;
    }

    const int index = m_optionList->currentRow();
    if (index < 0 || !m_model->removePlayerOption(m_propertyNodeId, index)) {
        return;
    }

    m_currentOptionIndex = index - 1;
    refreshPlayerOptions();

    // An option may have drawn an edge
    m_scene->refreshNode(m_propertyNodeId);
    m_scene->syncConnectionsFor(m_propertyNodeId);
    markDirty();
    updateStatus();
}

void MainWindow::onPlayerOptionSelected()
{
    if (m_updatingOptions) {
        return;
    }
    m_currentOptionIndex = m_optionList->currentRow();
    showPlayerOption(m_currentOptionIndex);
}

void MainWindow::onPlayerOptionEdited()
{
    if (m_updatingOptions || m_propertyNodeId.isEmpty()) {
        return;
    }

    const int index = m_optionList->currentRow();
    if (index < 0) {
        return;
    }

    PlayerOption option;
    option.text = m_optionTextEdit->text();
    option.targetType = static_cast<PlayerOption::TargetType>(
        m_optionTargetTypeCombo->currentData().toInt());
    option.reaction = static_cast<PlayerOption::Reaction>(
        m_optionReactionCombo->currentData().toInt());
    if (option.targetType == PlayerOption::TargetType::Node) {
        option.targetNodeId = m_optionTargetNodeCombo->currentData().toString();
        if (option.targetNodeId.isEmpty()) {
            // No other node to link to yet
            option.targetType = PlayerOption::TargetType::EndDialogue;
            const int endIndex = m_optionTargetTypeCombo->findData(
                int(PlayerOption::TargetType::EndDialogue));
            if (endIndex >= 0) {
                const QSignalBlocker blocker(m_optionTargetTypeCombo);
                m_optionTargetTypeCombo->setCurrentIndex(endIndex);
            }
        }
    }

    if (!m_model->setPlayerOption(m_propertyNodeId, index, option)) {
        return;
    }

    if (QListWidgetItem* item = m_optionList->item(index)) {
        item->setText(playerOptionLabel(option));
    }

    m_optionTargetNodeCombo->setEnabled(
        option.targetType == PlayerOption::TargetType::Node
        && m_optionTargetNodeCombo->count() > 0);

    // The graph may need a new or removed edge
    m_scene->refreshNode(m_propertyNodeId);
    m_scene->syncConnectionsFor(m_propertyNodeId);
    markDirty();
}

void MainWindow::onPropertiesEdited()
{
    if (m_updatingProperties || m_propertyNodeId.isEmpty()) {
        return;
    }

    const QSharedPointer<Node> node = m_model->node(m_propertyNodeId);
    if (!node) {
        return;
    }

    node->setSpeaker(m_speakerEdit->text());
    node->setDialogueText(m_dialogueEdit->toPlainText());
    node->setComments(m_commentEdit->toPlainText());

    m_scene->refreshNode(m_propertyNodeId);
    updateNodeListItem(m_propertyNodeId);
    markDirty();
}

void MainWindow::refreshNodeList()
{
    const QString currentId = m_nodeList->currentItem()
        ? m_nodeList->currentItem()->data(Qt::UserRole).toString()
        : QString();

    m_syncingList = true;
    m_nodeList->clear();

    for (const QSharedPointer<Node>& node : m_model->allNodes()) {
        QString label = node->speaker().isEmpty() ? QStringLiteral("Unnamed") : node->speaker();
        QString text = node->dialogueText().simplified();
        if (text.isEmpty()) {
            text = QStringLiteral("(empty)");
        } else if (text.size() > 40) {
            text = text.left(37) + "...";
        }
        auto* item = new QListWidgetItem(
            QString("%1  -  %2  (%3)").arg(label, text, node->id()), m_nodeList);
        item->setData(Qt::UserRole, node->id());
        if (node->id() == currentId) {
            m_nodeList->setCurrentItem(item);
        }
    }
    m_syncingList = false;
}

void MainWindow::updateNodeListItem(const QString& nodeId)
{
    const QSharedPointer<Node> node = m_model->node(nodeId);
    if (!node) {
        return;
    }

    for (int row = 0; row < m_nodeList->count(); ++row) {
        QListWidgetItem* item = m_nodeList->item(row);
        if (item->data(Qt::UserRole).toString() != nodeId) {
            continue;
        }
        QString label = node->speaker().isEmpty() ? QStringLiteral("Unnamed") : node->speaker();
        QString text = node->dialogueText().simplified();
        if (text.isEmpty()) {
            text = QStringLiteral("(empty)");
        } else if (text.size() > 40) {
            text = text.left(37) + "...";
        }
        m_syncingList = true;
        item->setText(QString("%1  -  %2  (%3)").arg(label, text, nodeId));
        m_syncingList = false;
        break;
    }
}

// ---------------------------------------------------------------------------
// Node editing actions
// ---------------------------------------------------------------------------

void MainWindow::onAddNode()
{
    auto node = QSharedPointer<Node>(new Node(QString()));
    node->setSpeaker("Speaker");
    node->setDialogueText(QString());
    node->setPosition(m_scene->nextNodePosition());

    const QString id = m_model->addNode(node);
    m_scene->addNodeView(node);
    refreshNodeList();
    m_scene->selectNode(id);
    m_scene->centerOnNode(id);

    markDirty();
    updateStatus();
    m_dialogueEdit->setFocus();
}

void MainWindow::onDuplicateNode()
{
    const QSharedPointer<Node> source = m_scene->selectedNode();
    if (!source) {
        return;
    }

    auto copy = QSharedPointer<Node>(new Node(QString()));
    copy->setSpeaker(source->speaker());
    copy->setDialogueText(source->dialogueText());
    copy->setComments(source->comments());
    copy->setPosition(source->position() + QPointF(30, 30));

    const QString id = m_model->addNode(copy);
    m_scene->addNodeView(copy);
    refreshNodeList();
    m_scene->selectNode(id);
    markDirty();
    updateStatus();
}

void MainWindow::onDeleteNode()
{
    const QStringList ids = m_scene->selectedNodeIds();
    if (ids.isEmpty()) {
        return;
    }

    for (const QString& id : ids) {
        m_model->removeNode(id);
        m_scene->removeNodeView(id);
    }

    refreshNodeList();
    showProperties(nullptr);
    markDirty();
    updateStatus();
}

void MainWindow::onConnectSelected()
{
    const QStringList ids = m_scene->selectedNodeIds();
    if (ids.size() != 2) {
        return;
    }

    const QString from = ids.first();
    const QString to = ids.last();
    if (!m_model->connectNodes(from, to)) {
        statusBar()->showMessage("These nodes are already connected, or they are the same node.", 4000);
        return;
    }

    m_scene->connectNodesView(from, to);
    markDirty();
    statusBar()->showMessage(QString("Connected %1 -> %2").arg(from, to), 4000);
}

void MainWindow::onDisconnectSelected()
{
    const QStringList ids = m_scene->selectedNodeIds();
    if (ids.size() != 2) {
        return;
    }

    const QString from = ids.first();
    const QString to = ids.last();
    if (m_model->disconnectNodes(from, to)) {
        m_scene->disconnectNodesView(from, to);
        refreshPlayerOptions();
        markDirty();
        statusBar()->showMessage(QString("Disconnected %1 -> %2").arg(from, to), 4000);
    }
}

void MainWindow::onPreviewFromSelected()
{
    QString startId;
    const QStringList ids = m_scene->selectedNodeIds();
    if (!ids.isEmpty()) {
        startId = ids.first();
    } else if (!m_model->allNodes().isEmpty()) {
        startId = m_model->allNodes().first()->id();
    }

    if (startId.isEmpty()) {
        QMessageBox::information(this, "Preview", "Add a node before you start the preview.");
        return;
    }

    m_preview->setModel(m_model);
    m_preview->startAtNode(startId);
    m_bottomTabs->setCurrentWidget(m_preview);
    m_bottomPanel->show();
    m_bottomPanel->raise();
}

void MainWindow::onValidate()
{
    const ValidationMessages messages = m_validator->validateModel(m_model);

    m_validationList->clear();
    auto addAll = [this](const QString& prefix, const QStringList& list) {
        for (const QString& message : list) {
            new QListWidgetItem(prefix + message, m_validationList);
        }
    };
    addAll("[Error] ", messages.errors);
    addAll("[Warning] ", messages.warnings);
    addAll("[Info] ", messages.info);

    if (m_validationList->count() == 0) {
        m_validationList->addItem("No problems found.");
    }

    m_bottomTabs->setCurrentWidget(m_validationList);
    m_bottomPanel->show();
    m_bottomPanel->raise();

    statusBar()->showMessage(QString("%1 error(s), %2 warning(s), %3 info message(s).")
        .arg(messages.errors.size()).arg(messages.warnings.size()).arg(messages.info.size()), 6000);
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, "About",
        "VaultScript\n"
        "Version 1.1.0\n\n"
        "A C++20 Qt 6 dialogue editor for Fallout 2. It exports .ssl scripts\n"
        "and it loads plugins.");
}

// ---------------------------------------------------------------------------
// Plugins
// ---------------------------------------------------------------------------

void MainWindow::rebuildPluginMenu()
{
    if (!m_pluginsMenu) {
        return;
    }

    m_pluginsMenu->clear();

    const QVector<PluginDescription> list = m_plugins->plugins();
    if (list.isEmpty()) {
        QAction* none = m_pluginsMenu->addAction("No plugins found");
        none->setEnabled(false);
        return;
    }

    for (int i = 0; i < list.size(); ++i) {
        if (!list.at(i).enabled) {
            continue;
        }
        if (!m_plugins->supports(i, f2::Category::Transformer)
            && !m_plugins->supports(i, f2::Category::Workflow)) {
            continue;
        }
        QAction* action = m_pluginsMenu->addAction(list.at(i).actionLabel);
        if (!list.at(i).description.isEmpty()) {
            action->setToolTip(list.at(i).description);
        }
        connect(action, &QAction::triggered, this, [this, i]() { onRunPlugin(i); });
    }

    if (m_pluginsMenu->isEmpty()) {
        QAction* none = m_pluginsMenu->addAction("No dialogue plugins found");
        none->setEnabled(false);
    }
}

void MainWindow::onManagePlugins()
{
    PluginDialog dialog(*m_plugins, *m_model, this);
    dialog.exec();

    if (!dialog.documentChanged()) {
        rebuildPluginMenu();
        return;
    }

    const QString selectedId = m_propertyNodeId;
    m_scene->refresh();
    refreshNodeList();
    refreshPlayerOptions();
    m_preview->setModel(m_model);

    if (!selectedId.isEmpty() && m_model->hasNode(selectedId)) {
        showProperties(m_model->node(selectedId));
    } else {
        showProperties(nullptr);
    }

    m_scene->update();
    updateStatus();
    markDirty();
    rebuildPluginMenu();
    statusBar()->showMessage(QString("A plugin changed the dialogue."), 6000);
}

void MainWindow::onReloadPlugins()
{
    const int count = m_plugins->loadAll();
    rebuildPluginMenu();

    statusBar()->showMessage(QString("Loaded %1 plugin(s).").arg(count), 5000);

    if (!m_plugins->loadErrors().isEmpty()) {
        QMessageBox::warning(this, "Plugins",
            QString("Some plugins did not load:\n\n%1")
                .arg(m_plugins->loadErrors().join("\n")));
    }
}

void MainWindow::onOpenPluginFolder()
{
    PluginManager::ensurePluginFolders();
    const QStringList folders = PluginManager::pluginFolders();
    if (folders.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(folders.first()));
}

void MainWindow::onRunPlugin(int index)
{
    const QVector<PluginDescription> list = m_plugins->plugins();
    if (index < 0 || index >= list.size()) {
        return;
    }
    const QString name = list.at(index).name;

    if (m_model->nodeCount() == 0) {
        QMessageBox::information(this, "Plugins",
            "Open or create a dialogue before you run a plugin.");
        return;
    }

    QString error;
    const int changes = m_plugins->applyToModel(index, *m_model, &error);
    if (changes < 0) {
        QMessageBox::warning(this, "Plugins", error);
        return;
    }

    if (changes == 0) {
        statusBar()->showMessage(QString("Plugin \"%1\" made no changes.").arg(name), 6000);
        return;
    }

    const QString selectedId = m_propertyNodeId;
    m_scene->refresh();
    refreshNodeList();
    m_preview->setModel(m_model);

    if (!selectedId.isEmpty() && m_model->hasNode(selectedId)) {
        m_scene->selectNode(selectedId);
    } else {
        showProperties(nullptr);
    }

    m_scene->update();
    updateStatus();
    markDirty();

    statusBar()->showMessage(
        QString("Plugin \"%1\" changed %2 field(s).").arg(name).arg(changes), 8000);
}

void MainWindow::onAboutPlugins()
{
    const QVector<PluginDescription> list = m_plugins->plugins();

    QStringList text;
    if (list.isEmpty()) {
        text << "No plugins are loaded.";
    } else {
        for (const PluginDescription& plugin : list) {
            text << QString("%1 %2").arg(plugin.name, plugin.version);
            text << QString("  %1%2")
                .arg(QString::fromUtf8(f2::categoryLabel(plugin.category)),
                     plugin.enabled ? QString() : QStringLiteral(" (disabled)"));
            if (!plugin.author.isEmpty()) {
                text << QString("  by %1").arg(plugin.author);
            }
            if (!plugin.description.isEmpty()) {
                text << QString("  %1").arg(plugin.description);
            }
            text << QString("  %1").arg(QDir::toNativeSeparators(plugin.filePath));
            text << QString();
        }
    }

    text << "Plugin folders:";
    for (const QString& folder : PluginManager::pluginFolders()) {
        text << QString("  %1").arg(QDir::toNativeSeparators(folder));
    }

    if (!m_plugins->loadErrors().isEmpty()) {
        text << QString();
        text << "Load errors:";
        text << m_plugins->loadErrors();
    }

    QMessageBox::information(this, "Plugins", text.join("\n"));
}

void MainWindow::onCreateDialogue()
{
    const QString generator = QDir(QCoreApplication::applicationDirPath())
        .filePath("vaultscript-generator.exe");

    if (!QFileInfo::exists(generator)) {
        QMessageBox::information(this, "VaultScript Generator",
            QString("The dialogue generator is not installed.\n\nExpected here:\n%1")
                .arg(QDir::toNativeSeparators(generator)));
        return;
    }

    if (!QProcess::startDetached(generator, QStringList())) {
        QMessageBox::warning(this, "VaultScript Generator",
            QString("Cannot start the dialogue generator:\n%1")
                .arg(QDir::toNativeSeparators(generator)));
    }
}

void MainWindow::onCreatePlugin()
{
    const QString wizard = QDir(QCoreApplication::applicationDirPath())
        .filePath("vaultscript-plugin-wizard.exe");

    if (!QFileInfo::exists(wizard)) {
        QMessageBox::information(this, "Create Plugin",
            QString("The plugin creation tool is not installed.\n\nExpected here:\n%1")
                .arg(QDir::toNativeSeparators(wizard)));
        return;
    }

    if (!QProcess::startDetached(wizard, QStringList())) {
        QMessageBox::warning(this, "Create Plugin",
            QString("Cannot start the plugin creation tool:\n%1")
                .arg(QDir::toNativeSeparators(wizard)));
    }
}

// ---------------------------------------------------------------------------
// File handling
// ---------------------------------------------------------------------------

bool MainWindow::maybeSave()
{
    if (!m_dirty) {
        return true;
    }

    const auto answer = QMessageBox::question(this, "Unsaved Changes",
        "The project has unsaved changes. Do you want to save them?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    if (answer == QMessageBox::Save) {
        return saveProjectInteractive();
    }
    return answer == QMessageBox::Discard;
}

bool MainWindow::saveToPath(const QString& path)
{
    if (!m_storage->saveProject(m_model, path)) {
        QMessageBox::warning(this, "Save Error", QString("Cannot save the project to:\n%1").arg(path));
        return false;
    }

    m_currentPath = path;
    m_dirty = false;
    updateWindowTitle();
    statusBar()->showMessage(QString("Saved %1").arg(QFileInfo(path).fileName()), 4000);
    return true;
}

bool MainWindow::saveProjectInteractive()
{
    if (m_currentPath.isEmpty()) {
        const QString path = QFileDialog::getSaveFileName(this, "Save Project", QString(),
            "Fallout Dialogue Project (*.f2dialogue);;All Files (*)");
        if (path.isEmpty()) {
            return false;
        }
        return saveToPath(path);
    }
    return saveToPath(m_currentPath);
}

bool MainWindow::saveProject(const QString& filePath)
{
    return saveToPath(filePath);
}

void MainWindow::onNewProject()
{
    if (!maybeSave()) {
        return;
    }

    m_model->clear();
    m_currentPath.clear();
    m_dirty = false;

    m_scene->refresh();
    m_scene->clearSelection();
    showProperties(nullptr);
    refreshNodeList();
    m_preview->setModel(m_model);
    m_validationList->clear();

    updateWindowTitle();
    updateStatus();
    statusBar()->showMessage("Created a new dialogue project.", 3000);
}

void MainWindow::onOpenProject()
{
    if (!maybeSave()) {
        return;
    }

    const QString path = QFileDialog::getOpenFileName(this, "Open Project", QString(),
        "Fallout Dialogue Project (*.f2dialogue);;JSON Files (*.json);;All Files (*)");
    if (path.isEmpty()) {
        return;
    }
    loadProject(path);
}

void MainWindow::onImportFmf()
{
    if (!maybeSave()) {
        return;
    }

    const QString path = QFileDialog::getOpenFileName(this,
        "Import Fan Made Fallout Dialogue", QString(),
        "Fan Made Fallout Dialogue (*.fmf);;All Files (*)");
    if (path.isEmpty()) {
        return;
    }

    FmfImporter importer;
    const FmfImportResult result = importer.importFile(m_model, path);
    if (!result.success) {
        QMessageBox::warning(this, "Import .fmf",
            QString("The import failed.\n\n%1").arg(result.error));
        return;
    }

    m_currentPath.clear();
    m_dirty = true;

    m_scene->refresh();
    m_scene->clearSelection();
    showProperties(nullptr);
    refreshNodeList();
    m_validationList->clear();

    updateWindowTitle();
    updateStatus();
    statusBar()->showMessage(QString("Imported %1 node(s) and %2 option(s) from %3")
        .arg(result.nodeCount).arg(result.optionCount).arg(QFileInfo(path).fileName()), 8000);

    if (!result.warnings.isEmpty()) {
        QMessageBox::information(this, "Import .fmf",
            QString("The file was imported with these warnings:\n\n%1")
                .arg(result.warnings.join("\n")));
    }
}

bool MainWindow::loadProject(const QString& filePath)
{
    if (!m_storage->loadProject(m_model, filePath)) {
        QMessageBox::warning(this, "Open Project", QString("Cannot open the project:\n%1").arg(filePath));
        return false;
    }

    m_currentPath = filePath;
    m_dirty = false;

    m_scene->refresh();
    m_scene->clearSelection();
    showProperties(nullptr);
    refreshNodeList();
    m_preview->setModel(m_model);
    m_validationList->clear();

    updateWindowTitle();
    updateStatus();
    statusBar()->showMessage(QString("Opened %1").arg(QFileInfo(filePath).fileName()), 4000);
    return true;
}

void MainWindow::onSaveProject()
{
    saveProjectInteractive();
}

void MainWindow::onSaveProjectAs()
{
    const QString path = QFileDialog::getSaveFileName(this, "Save Project As", QString(),
        "Fallout Dialogue Project (*.f2dialogue);;All Files (*)");
    if (!path.isEmpty()) {
        saveToPath(path);
    }
}

QString MainWindow::suggestedExportPath(const QString& suffix) const
{
    if (m_currentPath.isEmpty()) {
        return QString();
    }
    const QFileInfo info(m_currentPath);
    return info.dir().filePath(info.completeBaseName() + suffix);
}

QString MainWindow::sslHeadersPath() const
{
    QSettings settings;
    return settings.value(QStringLiteral("export/headersPath"),
                          QStringLiteral("..\\headers")).toString();
}

void MainWindow::onSetHeadersPath()
{
    const QString dir = QFileDialog::getExistingDirectory(this,
        "Fallout 2 Headers Folder", sslHeadersPath());
    if (dir.isEmpty()) {
        return;
    }

    const QString path = QDir::toNativeSeparators(dir);
    QSettings settings;
    settings.setValue(QStringLiteral("export/headersPath"), path);
    statusBar()->showMessage(
        QString("Headers folder for .ssl export: %1").arg(path), 8000);
}

void MainWindow::showExportResult(const QString& title, const QString& filePath,
                                  const ExportResult& result, const QString& unit)
{
    if (!result.success) {
        QMessageBox::warning(this, title,
            QString("The export failed.\n\n%1").arg(result.error));
        return;
    }

    statusBar()->showMessage(
        QString("Exported %1 %2 to %3")
            .arg(result.entriesWritten).arg(unit, QFileInfo(filePath).fileName()), 8000);

    if (!result.warnings.isEmpty()) {
        QMessageBox::information(this, title,
            QString("The file was written with these warnings:\n\n%1")
                .arg(result.warnings.join("\n")));
    }
}

void MainWindow::onExportMsg()
{
    if (m_model->nodeCount() == 0) {
        QMessageBox::information(this, "Export .msg",
            "Add at least one node before you export.");
        return;
    }

    const QString path = QFileDialog::getSaveFileName(this, "Export Fallout 2 .msg",
        suggestedExportPath(".msg"),
        "Fallout 2 Message File (*.msg);;All Files (*)");
    if (path.isEmpty()) {
        return;
    }

    Fallout2Compat compat;
    showExportResult("Export .msg", path, compat.exportMsg(m_model, path), "message(s)");
}

void MainWindow::onExportSsl()
{
    if (m_model->nodeCount() == 0) {
        QMessageBox::information(this, "Export .ssl",
            "Add at least one node before you export.");
        return;
    }

    const QString path = QFileDialog::getSaveFileName(this, "Export Fallout 2 .ssl",
        suggestedExportPath(".ssl"),
        "Fallout 2 Script File (*.ssl);;All Files (*)");
    if (path.isEmpty()) {
        return;
    }

    Fallout2Compat compat;
    compat.setHeadersPath(sslHeadersPath());
    showExportResult("Export .ssl", path, compat.exportSsl(m_model, path), "procedure(s)");
}

// ---------------------------------------------------------------------------
// Window state
// ---------------------------------------------------------------------------

void MainWindow::markDirty()
{
    if (m_dirty) {
        return;
    }
    m_dirty = true;
    updateWindowTitle();
}

void MainWindow::updateWindowTitle()
{
    const QString name = m_currentPath.isEmpty()
        ? QStringLiteral("Untitled")
        : QFileInfo(m_currentPath).fileName();
    setWindowTitle(QString("%1[*] - VaultScript").arg(name));
    setWindowModified(m_dirty);
}

void MainWindow::updateStatus()
{
    if (m_statusLabel) {
        m_statusLabel->setText(QString("%1 node(s)  |  Zoom %2%")
            .arg(m_model->nodeCount())
            .arg(qRound(m_view->zoomLevel() * 100)));
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (maybeSave()) {
        event->accept();
    } else {
        event->ignore();
    }
}

} // namespace Fallout2
