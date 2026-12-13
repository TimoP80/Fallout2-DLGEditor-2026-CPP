#pragma once

#include <QDialog>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTextBrowser;

namespace Fallout2 {

class DialogueModel;
class PluginManager;

//! \brief Window for the plugin list, category filter, enable switches and runs
/*!
 * Tools > Plugins > Manage Plugins... opens this dialog. It shows the
 * category, the API version, the author and the description of each plugin,
 * and reports the plugins that cannot load.
 *
 * The dialog can run every category:
 *  - transformer and workflow change the document,
 *  - validator writes a report,
 *  - importer, exporter and generator ask for a file or a short text,
 *  - editor command offers its commands.
 */
class PluginDialog : public QDialog
{
    Q_OBJECT

public:
    PluginDialog(PluginManager& manager, DialogueModel& model, QWidget* parent = nullptr);

    //! True when a plugin changed the document while the dialog was open
    bool documentChanged() const { return m_documentChanged; }

private slots:
    void onFilterChanged();
    void onSelectionChanged();
    void onEnabledChanged(bool enabled);
    void onReload();
    void onRun();

private:
    void rebuildList();
    void showDetails();
    int selectedPlugin() const;
    void runSelectedPlugin(int index);
    void report(const QString& title, const QStringList& messages, bool error);

    PluginManager& m_manager;
    DialogueModel& m_model;

    QComboBox* m_filterCombo{nullptr};
    QListWidget* m_list{nullptr};
    QTextBrowser* m_details{nullptr};
    QCheckBox* m_enabledCheck{nullptr};
    QPushButton* m_runButton{nullptr};
    QLabel* m_statusLabel{nullptr};

    QVector<int> m_visiblePlugins;
    bool m_documentChanged{false};
    bool m_updating{false};
};

} // namespace Fallout2
