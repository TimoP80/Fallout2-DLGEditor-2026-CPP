#include "plugin/plugin_dialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

#include "core/model/dialogue_model.h"
#include "plugin/plugin_manager.h"

namespace Fallout2 {

namespace {

QString categoryText(unsigned supported)
{
    QStringList names;
    for (int i = 0; i < f2::kCategoryCount; ++i) {
        const auto category = static_cast<f2::Category>(i);
        if ((supported & f2::categoryBit(category)) != 0) {
            names << QString::fromUtf8(f2::categoryLabel(category));
        }
    }
    return names.isEmpty() ? QStringLiteral("None") : names.join(QStringLiteral(", "));
}

QString capabilityText(unsigned capabilities)
{
    QStringList names;
    if (capabilities & f2::CapReadDocument) {
        names << QStringLiteral("read document");
    }
    if (capabilities & f2::CapModifyDocument) {
        names << QStringLiteral("change document");
    }
    if (capabilities & f2::CapCreateNodes) {
        names << QStringLiteral("create nodes");
    }
    if (capabilities & f2::CapDeleteNodes) {
        names << QStringLiteral("delete nodes");
    }
    if (capabilities & f2::CapReadFiles) {
        names << QStringLiteral("read files");
    }
    if (capabilities & f2::CapWriteFiles) {
        names << QStringLiteral("write files");
    }
    return names.isEmpty() ? QStringLiteral("None") : names.join(QStringLiteral(", "));
}

} // namespace

PluginDialog::PluginDialog(PluginManager& manager, DialogueModel& model, QWidget* parent)
    : QDialog(parent)
    , m_manager(manager)
    , m_model(model)
{
    setWindowTitle(QStringLiteral("Plugins"));
    setObjectName(QStringLiteral("pluginDialog"));

    m_filterCombo = new QComboBox(this);
    m_filterCombo->setObjectName(QStringLiteral("pluginCategoryFilter"));
    m_filterCombo->addItem(QStringLiteral("All categories"), -1);
    for (int i = 0; i < f2::kCategoryCount; ++i) {
        m_filterCombo->addItem(QString::fromUtf8(
            f2::categoryLabel(static_cast<f2::Category>(i))), i);
    }

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("pluginList"));

    m_enabledCheck = new QCheckBox(QStringLiteral("Enabled"), this);
    m_enabledCheck->setObjectName(QStringLiteral("pluginEnabled"));
    m_enabledCheck->setEnabled(false);

    m_details = new QTextBrowser(this);
    m_details->setOpenExternalLinks(false);
    m_details->setMinimumWidth(360);

    m_runButton = new QPushButton(QStringLiteral("Run"), this);
    m_runButton->setEnabled(false);

    auto* reloadButton = new QPushButton(QStringLiteral("Reload"), this);
    auto* folderButton = new QPushButton(QStringLiteral("Open Folder"), this);
    auto* closeButton = new QPushButton(QStringLiteral("Close"), this);

    auto* topRow = new QHBoxLayout();
    topRow->addWidget(new QLabel(QStringLiteral("Category:"), this));
    topRow->addWidget(m_filterCombo, 1);
    topRow->addWidget(m_enabledCheck);

    auto* middleRow = new QHBoxLayout();
    middleRow->addWidget(m_list, 1);
    middleRow->addWidget(m_details, 2);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->addWidget(m_runButton);
    buttonRow->addWidget(reloadButton);
    buttonRow->addWidget(folderButton);
    buttonRow->addStretch(1);
    buttonRow->addWidget(closeButton);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(topRow);
    layout->addLayout(middleRow, 1);
    layout->addWidget(m_statusLabel);
    layout->addLayout(buttonRow);

    connect(m_filterCombo, &QComboBox::currentIndexChanged, this, &PluginDialog::onFilterChanged);
    connect(m_list, &QListWidget::currentRowChanged, this, &PluginDialog::onSelectionChanged);
    connect(m_enabledCheck, &QCheckBox::toggled, this, &PluginDialog::onEnabledChanged);
    connect(reloadButton, &QPushButton::clicked, this, &PluginDialog::onReload);
    connect(m_runButton, &QPushButton::clicked, this, &PluginDialog::onRun);
    connect(folderButton, &QPushButton::clicked, this, []() {
        PluginManager::ensurePluginFolders();
        const QStringList folders = PluginManager::pluginFolders();
        if (!folders.isEmpty()) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(folders.first()));
        }
    });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    rebuildList();
    resize(900, 480);
}

void PluginDialog::rebuildList()
{
    const QString keepId = [this]() {
        const int index = selectedPlugin();
        return index >= 0 && index < m_manager.plugins().size()
            ? m_manager.plugins().at(index).id
            : QString();
    }();

    m_updating = true;
    m_list->clear();
    m_visiblePlugins.clear();

    const int wanted = m_filterCombo->currentData().toInt();
    const QVector<PluginDescription> list = m_manager.plugins();
    for (int i = 0; i < list.size(); ++i) {
        const PluginDescription& plugin = list.at(i);
        if (wanted >= 0 && (plugin.supportedCategories & (1u << wanted)) == 0) {
            continue;
        }
        QString label = plugin.name;
        if (!plugin.version.isEmpty()) {
            label += QStringLiteral(" ") + plugin.version;
        }
        label += QStringLiteral("  [")
            + QString::fromUtf8(f2::categoryLabel(plugin.category)) + QStringLiteral("]");
        if (plugin.legacy) {
            label += QStringLiteral("  (legacy)");
        }
        if (!plugin.enabled) {
            label += QStringLiteral("  (disabled)");
        }
        auto* item = new QListWidgetItem(label, m_list);
        item->setData(Qt::UserRole, i);
        item->setToolTip(plugin.description);
        m_visiblePlugins.append(i);
        if (!keepId.isEmpty() && plugin.id == keepId) {
            m_list->setCurrentRow(m_visiblePlugins.size() - 1);
        }
    }

    const auto incompatible = m_manager.incompatiblePlugins();
    for (const PluginDescription& plugin : incompatible) {
        auto* item = new QListWidgetItem(
            QStringLiteral("%1  [incompatible]").arg(plugin.name), m_list);
        item->setData(Qt::UserRole, -1);
        item->setForeground(Qt::gray);
        item->setToolTip(plugin.compatibilityNote);
    }

    if (m_list->currentRow() < 0 && m_list->count() > 0) {
        m_list->setCurrentRow(0);
    }

    m_statusLabel->setText(
        QStringLiteral("%1 plugin(s) loaded, %2 incompatible. %3")
            .arg(list.size())
            .arg(incompatible.size())
            .arg(m_manager.loadErrors().isEmpty()
                     ? QStringLiteral("No load errors.")
                     : QStringLiteral("%1 load error(s).").arg(m_manager.loadErrors().size())));

    m_updating = false;
    showDetails();
}

void PluginDialog::onFilterChanged()
{
    if (!m_updating) {
        rebuildList();
    }
}

void PluginDialog::onSelectionChanged()
{
    showDetails();
}

void PluginDialog::showDetails()
{
    const int index = selectedPlugin();
    m_updating = true;

    if (index < 0) {
        m_details->clear();
        m_enabledCheck->setEnabled(false);
        m_runButton->setEnabled(false);
        if (m_list->currentItem() && m_list->currentItem()->data(Qt::UserRole).toInt() < 0) {
            m_details->setPlainText(QStringLiteral(
                "This DLL uses another plugin API version and cannot load in this editor.\n\n")
                + m_list->currentItem()->toolTip());
        }
        m_updating = false;
        return;
    }

    const PluginDescription plugin = m_manager.plugins().at(index);
    QString text;
    text += QStringLiteral("<h3>%1</h3>").arg(plugin.name.toHtmlEscaped());
    text += QStringLiteral("<p>%1</p>").arg(plugin.description.toHtmlEscaped());
    text += QStringLiteral("<table>");
    text += QStringLiteral("<tr><td><b>ID</b></td><td>%1</td></tr>").arg(plugin.id.toHtmlEscaped());
    text += QStringLiteral("<tr><td><b>Version</b></td><td>%1</td></tr>").arg(plugin.version.toHtmlEscaped());
    text += QStringLiteral("<tr><td><b>Author</b></td><td>%1</td></tr>").arg(plugin.author.toHtmlEscaped());
    text += QStringLiteral("<tr><td><b>API</b></td><td>%1</td></tr>").arg(plugin.apiVersion);
    text += QStringLiteral("<tr><td><b>Category</b></td><td>%1</td></tr>")
                .arg(QString::fromUtf8(f2::categoryLabel(plugin.category)));
    text += QStringLiteral("<tr><td><b>Interfaces</b></td><td>%1</td></tr>")
                .arg(categoryText(plugin.supportedCategories));
    text += QStringLiteral("<tr><td><b>Capabilities</b></td><td>%1</td></tr>")
                .arg(capabilityText(plugin.capabilities));
    text += QStringLiteral("<tr><td><b>DLL</b></td><td>%1</td></tr>")
                .arg(QDir::toNativeSeparators(plugin.filePath).toHtmlEscaped());
    text += QStringLiteral("</table>");

    const QStringList errors = m_manager.loadErrors();
    if (!errors.isEmpty()) {
        text += QStringLiteral("<p><b>Load errors</b></p><ul>");
        for (const QString& error : errors) {
            text += QStringLiteral("<li>%1</li>").arg(error.toHtmlEscaped());
        }
        text += QStringLiteral("</ul>");
    }

    m_details->setHtml(text);
    m_enabledCheck->setEnabled(true);
    m_enabledCheck->setChecked(plugin.enabled);
    m_runButton->setEnabled(plugin.enabled);

    m_updating = false;
}

int PluginDialog::selectedPlugin() const
{
    const QListWidgetItem* item = m_list->currentItem();
    if (!item) {
        return -1;
    }
    return item->data(Qt::UserRole).toInt();
}

void PluginDialog::onEnabledChanged(bool enabled)
{
    if (m_updating) {
        return;
    }
    const int index = selectedPlugin();
    if (index < 0) {
        return;
    }
    m_manager.setEnabled(index, enabled);
    const int row = m_list->currentRow();
    rebuildList();
    m_list->setCurrentRow(row);
    showDetails();
}

void PluginDialog::onReload()
{
    const int count = m_manager.loadAll();
    rebuildList();
    m_statusLabel->setText(QStringLiteral("%1 plugin(s) loaded.").arg(count));
}

void PluginDialog::onRun()
{
    const int index = selectedPlugin();
    if (index < 0) {
        return;
    }
    runSelectedPlugin(index);
}

void PluginDialog::report(const QString& title, const QStringList& messages, bool error)
{
    const QString text = messages.isEmpty()
        ? (error ? QStringLiteral("The plugin failed.") : QStringLiteral("No problems found."))
        : messages.join(QStringLiteral("\n"));
    if (error) {
        QMessageBox::warning(this, title, text);
    } else {
        QMessageBox::information(this, title, text);
    }
}

void PluginDialog::runSelectedPlugin(int index)
{
    const PluginDescription plugin = m_manager.plugins().at(index);
    const QString title = plugin.name;
    QString error;
    QStringList messages;

    if (m_manager.supports(index, f2::Category::Validator)) {
        const bool ok = m_manager.runValidator(index, m_model, &messages, &error);
        if (!ok && !error.isEmpty()) {
            messages.prepend(error);
        }
        report(title, messages, !ok);
        return;
    }

    if (m_manager.supports(index, f2::Category::Importer)) {
        const QString path = QFileDialog::getOpenFileName(this,
            QStringLiteral("Import with %1").arg(title), QString(),
            QStringLiteral("All Files (*)"));
        if (path.isEmpty()) {
            return;
        }
        const bool ok = m_manager.runImporter(index, m_model, path, &messages, &error);
        if (!ok && !error.isEmpty()) {
            messages.prepend(error);
        } else if (ok) {
            m_documentChanged = true;
        }
        report(title, messages, !ok);
        return;
    }

    if (m_manager.supports(index, f2::Category::Exporter)) {
        const QString path = QFileDialog::getSaveFileName(this,
            QStringLiteral("Export with %1").arg(title), QString(),
            QStringLiteral("All Files (*)"));
        if (path.isEmpty()) {
            return;
        }
        const bool ok = m_manager.runExporter(index, m_model, path, &messages, &error);
        if (!ok && !error.isEmpty()) {
            messages.prepend(error);
        }
        report(title, messages, !ok);
        return;
    }

    if (m_manager.supports(index, f2::Category::Generator)) {
        bool accepted = false;
        const QString brief = QInputDialog::getMultiLineText(this,
            QStringLiteral("Generate with %1").arg(title),
            QStringLiteral("Brief:"), QString(), &accepted);
        if (!accepted) {
            return;
        }
        const bool ok = m_manager.runGenerator(index, m_model, brief, &messages, &error);
        if (!ok && !error.isEmpty()) {
            messages.prepend(error);
        } else if (ok) {
            m_documentChanged = true;
        }
        report(title, messages, !ok);
        return;
    }

    if (m_manager.supports(index, f2::Category::EditorCommand)) {
        const QStringList commands = m_manager.commands(index);
        bool accepted = false;
        const QString command = QInputDialog::getItem(this,
            QStringLiteral("Run a command"), QStringLiteral("Command:"), commands, 0,
            false, &accepted);
        if (!accepted || command.isEmpty()) {
            return;
        }
        const bool ok = m_manager.runCommand(index, command, m_model, &messages, &error);
        if (!ok && !error.isEmpty()) {
            messages.prepend(error);
        } else if (ok) {
            m_documentChanged = true;
        }
        report(title, messages, !ok);
        return;
    }

    // Transformer or workflow
    const int changes = m_manager.applyToModel(index, m_model, &error);
    if (changes < 0) {
        QMessageBox::warning(this, title,
            error.isEmpty() ? QStringLiteral("The plugin failed.") : error);
        return;
    }
    if (changes > 0) {
        m_documentChanged = true;
    }
    messages << QStringLiteral("%1 field(s) changed.").arg(changes);
    messages << m_manager.loadErrors();
    messages.removeAll(QString());
    report(title, messages, false);
}

} // namespace Fallout2
