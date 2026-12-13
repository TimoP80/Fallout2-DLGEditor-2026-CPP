#pragma once

#include <QMainWindow>
#include <QStringList>

#include "core/model/dialogue_model.h"

class QAction;
class QCloseEvent;
class QComboBox;
class QDockWidget;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QToolBar;

namespace Fallout2 {

class DialogueScene;
class DialogueView;
class Node;
class PluginManager;
class PreviewWindow;
class ProjectStorage;
class Validator;
struct ExportResult;

//! \brief Main application window for VaultScript
/*!
 * Shows the dialogue graph in the center, the node list on the left,
 * the selected node's properties on the right, and validation and
 * preview tabs at the bottom.
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    //! Setup the menu bar, toolbar, and panels
    void setupUI();

    //! Load a dialogue project file
    bool loadProject(const QString& filePath);

    //! Save the current project to a file
    bool saveProject(const QString& filePath);

    //! Get the current dialogue model
    DialogueModel* model() const { return m_model; }

private slots:
    //! File actions
    void onNewProject();
    void onOpenProject();
    void onImportFmf();
    void onSaveProject();
    void onSaveProjectAs();
    void onExportMsg();
    void onExportSsl();
    void onSetHeadersPath();

    //! Editing actions
    void onAddNode();
    void onDuplicateNode();
    void onDeleteNode();
    void onConnectSelected();
    void onDisconnectSelected();
    void onPreviewFromSelected();
    void onValidate();
    void onAbout();

    //! Plugin actions
    void onManagePlugins();
    void onReloadPlugins();
    void onOpenPluginFolder();
    void onRunPlugin(int index);
    void onAboutPlugins();
    void onCreatePlugin();
    void onCreateDialogue();

    //! React to a new graph selection
    void onSelectionChanged(const QStringList& nodeIds);

    //! Write the property widgets back into the selected node
    void onPropertiesEdited();

    //! Player option actions
    void onAddPlayerOption();
    void onRemovePlayerOption();
    void onPlayerOptionSelected();
    void onPlayerOptionEdited();

private:
    void createActions();
    void createMenus();
    void createToolBars();
    void createDocks();
    void connectSignals();

    bool maybeSave();
    bool saveToPath(const QString& path);
    bool saveProjectInteractive();
    QString suggestedExportPath(const QString& suffix) const;
    QString sslHeadersPath() const;

    void updateWindowTitle();
    void markDirty();
    void refreshNodeList();
    void updateNodeListItem(const QString& nodeId);
    void showProperties(const QSharedPointer<Node>& node);
    void refreshPlayerOptions();
    void showPlayerOption(int index);
    void showExportResult(const QString& title, const QString& filePath,
                          const ExportResult& result, const QString& unit);
    void rebuildPluginMenu();
    void updateStatus();
    void closeEvent(QCloseEvent* event) override;

    DialogueModel* m_model{nullptr};
    ProjectStorage* m_storage{nullptr};
    Validator* m_validator{nullptr};
    PluginManager* m_plugins{nullptr};

    DialogueScene* m_scene{nullptr};
    DialogueView* m_view{nullptr};
    PreviewWindow* m_preview{nullptr};

    QListWidget* m_nodeList{nullptr};
    QListWidget* m_validationList{nullptr};
    QTabWidget* m_bottomTabs{nullptr};
    QDockWidget* m_leftSidebar{nullptr};
    QDockWidget* m_rightSidebar{nullptr};
    QDockWidget* m_bottomPanel{nullptr};
    QLabel* m_nodeIdLabel{nullptr};
    QLineEdit* m_speakerEdit{nullptr};
    QPlainTextEdit* m_dialogueEdit{nullptr};
    QPlainTextEdit* m_commentEdit{nullptr};
    QListWidget* m_optionList{nullptr};
    QLineEdit* m_optionTextEdit{nullptr};
    QComboBox* m_optionTargetTypeCombo{nullptr};
    QComboBox* m_optionTargetNodeCombo{nullptr};
    QComboBox* m_optionReactionCombo{nullptr};
    QPushButton* m_addOptionButton{nullptr};
    QPushButton* m_removeOptionButton{nullptr};
    QLabel* m_statusLabel{nullptr};
    QToolBar* m_toolBar{nullptr};

    QAction* m_newAct{nullptr};
    QAction* m_openAct{nullptr};
    QAction* m_importFmfAct{nullptr};
    QAction* m_saveAct{nullptr};
    QAction* m_saveAsAct{nullptr};
    QAction* m_exportMsgAct{nullptr};
    QAction* m_exportSslAct{nullptr};
    QAction* m_headersPathAct{nullptr};
    QAction* m_exitAct{nullptr};
    QAction* m_addNodeAct{nullptr};
    QAction* m_duplicateAct{nullptr};
    QAction* m_deleteAct{nullptr};
    QAction* m_connectAct{nullptr};
    QAction* m_disconnectAct{nullptr};
    QAction* m_validateAct{nullptr};
    QAction* m_previewAct{nullptr};
    QAction* m_zoomInAct{nullptr};
    QAction* m_zoomOutAct{nullptr};
    QAction* m_fitAct{nullptr};
    QAction* m_aboutAct{nullptr};
    QMenu* m_pluginsMenu{nullptr};
    QAction* m_managePluginsAct{nullptr};
    QAction* m_reloadPluginsAct{nullptr};
    QAction* m_openPluginFolderAct{nullptr};
    QAction* m_createPluginAct{nullptr};
    QAction* m_createDialogueAct{nullptr};
    QAction* m_aboutPluginsAct{nullptr};

    QString m_currentPath;
    QString m_propertyNodeId;
    int m_currentOptionIndex{-1};
    bool m_dirty{false};
    bool m_updatingProperties{false};
    bool m_syncingList{false};
    bool m_updatingOptions{false};
};

} // namespace Fallout2
