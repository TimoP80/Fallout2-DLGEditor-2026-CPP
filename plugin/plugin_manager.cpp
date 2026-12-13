#include "plugin/plugin_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>

#include "core/model/dialogue_model.h"
#include "core/model/node.h"
#include "plugin/document_transaction.h"
#include "plugin/legacy_transformer.h"
#include "plugin/plugin_guard.h"
#include "plugin/qt_dialogue_document.h"
#include "plugin/result_sink.h"

namespace Fallout2 {

namespace {

using InfoFn = const F2PluginInfo* (*)();
using InitFn = int (*)();
using AllocFn = void* (*)(std::size_t);
using FreeFn = void (*)(void*);
using TransformFn = const char* (*)(const char*);

using ApiVersionFn = int (*)();
using CreateFn = void* (*)();
using DestroyFn = void (*)(void*);

const char* kDisabledKey = "plugins/disabled";

QString appDir()
{
    return QCoreApplication::applicationDirPath();
}

//! Fill the parts of a description that every plugin has
void fillCommonFields(PluginDescription& description, const QString& filePath)
{
    description.filePath = filePath;
    if (description.name.isEmpty()) {
        description.name = QFileInfo(filePath).completeBaseName();
    }
    if (description.actionLabel.isEmpty()) {
        description.actionLabel = description.name;
    }
}

//! Category bits of the interfaces that a version 2 plugin implements
unsigned supportedCategories(f2::IPlugin* plugin)
{
    unsigned supported = 0;
    if (dynamic_cast<f2::IDialogueTransformer*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::Transformer);
    }
    if (dynamic_cast<f2::IDialogueImporter*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::Importer);
    }
    if (dynamic_cast<f2::IDialogueExporter*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::Exporter);
    }
    if (dynamic_cast<f2::IDialogueValidator*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::Validator);
    }
    if (dynamic_cast<f2::IWorkflowPlugin*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::Workflow);
    }
    if (dynamic_cast<f2::IGeneratorPlugin*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::Generator);
    }
    if (dynamic_cast<f2::IEditorCommandPlugin*>(plugin)) {
        supported |= f2::categoryBit(f2::Category::EditorCommand);
    }
    return supported;
}

std::string toUtf8(const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

//! Add the text of a caught exception to the sink, as an error
void addExceptionMessage(CollectingSink& sink, const QString& name, const std::string& text)
{
    if (!text.empty()) {
        sink.errors << QString("The plugin \"%1\" threw an exception: %2")
                           .arg(name, QString::fromUtf8(text.c_str()));
    }
}

} // namespace

PluginManager::PluginManager() = default;

PluginManager::~PluginManager()
{
    unloadAll();
}

QStringList PluginManager::pluginFolders()
{
    // A test or a developer can point the editor at one folder
    const QString override = qEnvironmentVariable("F2_PLUGIN_DIR");
    if (!override.isEmpty()) {
        return {QDir::cleanPath(override)};
    }

    QStringList folders;
    const QString dir = appDir();
    if (!dir.isEmpty()) {
        folders << QDir(dir).filePath("dialogue-plugins");
        folders << QDir::cleanPath(QDir(dir).absoluteFilePath("../dialogue-plugins"));
    }

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (!dataDir.isEmpty()) {
        folders << QDir(dataDir).filePath("dialogue-plugins");
    }

    QStringList unique;
    for (const QString& folder : folders) {
        const QString clean = QDir::cleanPath(folder);
        if (!unique.contains(clean, Qt::CaseInsensitive)) {
            unique.append(clean);
        }
    }
    return unique;
}

bool PluginManager::ensurePluginFolders()
{
    bool ok = true;
    for (const QString& folder : pluginFolders()) {
        if (!QDir().mkpath(folder)) {
            ok = false;
        }
    }
    return ok;
}

QStringList PluginManager::disabledPluginIds()
{
    QSettings settings;
    return settings.value(QString::fromLatin1(kDisabledKey)).toStringList();
}

void PluginManager::saveDisabledPluginIds(const QStringList& ids)
{
    QSettings settings;
    settings.setValue(QString::fromLatin1(kDisabledKey), ids);
}

void PluginManager::unloadAll()
{
    for (Entry& entry : m_entries) {
        if (entry.plugin) {
            entry.plugin->shutdown();
            if (entry.destroyPlugin) {
                entry.destroyPlugin(entry.plugin);
            } else if (entry.legacyAdapter) {
                delete entry.plugin;
            }
            entry.plugin = nullptr;
        }
        if (entry.library) {
            entry.library->unload();
            delete entry.library;
            entry.library = nullptr;
        }
    }
    m_entries.clear();
    m_plugins.clear();
    m_incompatible.clear();
}

int PluginManager::loadAll()
{
    unloadAll();
    m_errors.clear();
    ensurePluginFolders();

    QStringList files;
    for (const QString& folder : pluginFolders()) {
        const QDir dir(folder);
        const QFileInfoList list = dir.entryInfoList({QStringLiteral("*.dll")},
                                                    QDir::Files, QDir::Name);
        for (const QFileInfo& info : list) {
            files.append(info.absoluteFilePath());
        }
    }

    for (const QString& file : files) {
        loadOne(file, &m_errors);
    }

    return m_plugins.size();
}

bool PluginManager::loadOne(const QString& filePath, QStringList* errors)
{
    const QString fileName = QFileInfo(filePath).fileName();

    auto* library = new QLibrary(filePath);
    if (!library->load()) {
        errors->append(QString("%1: cannot load the DLL (%2)").arg(fileName, library->errorString()));
        delete library;
        return false;
    }

    const auto resolve = [&](const char* symbol) {
        return library->resolve(symbol);
    };

    const auto apiFn = reinterpret_cast<ApiVersionFn>(resolve("f2_plugin_api_version"));
    const auto createFn = reinterpret_cast<CreateFn>(resolve("f2_plugin_create"));
    const auto destroyFn = reinterpret_cast<DestroyFn>(resolve("f2_plugin_destroy"));

    Entry entry;
    bool loaded = false;
    if (apiFn && createFn && destroyFn) {
        loaded = loadV2(entry, library, filePath, errors);
    } else {
        loaded = loadLegacy(entry, library, filePath, errors);
    }

    if (loaded) {
        m_entries.append(entry);
        m_plugins.append(entry.info);
        return true;
    }

    // The load function already unloaded the library on failure
    return false;
}

bool PluginManager::loadV2(Entry& entry, QLibrary* library, const QString& filePath,
                           QStringList* errors)
{
    const QString fileName = QFileInfo(filePath).fileName();

    const auto apiFn = reinterpret_cast<ApiVersionFn>(library->resolve("f2_plugin_api_version"));
    const auto createFn = reinterpret_cast<CreateFn>(library->resolve("f2_plugin_create"));
    const auto destroyFn = reinterpret_cast<DestroyFn>(library->resolve("f2_plugin_destroy"));

    const int apiVersion = apiFn();
    if (apiVersion != f2::kApiVersion) {
        PluginDescription description;
        description.name = QFileInfo(filePath).completeBaseName();
        description.actionLabel = description.name;
        description.apiVersion = apiVersion;
        description.compatible = false;
        description.compatibilityNote = QString("API version %1, this editor needs %2")
            .arg(apiVersion).arg(f2::kApiVersion);
        fillCommonFields(description, filePath);
        m_incompatible.append(description);
        errors->append(QString("%1: API version %2, this editor needs %3")
            .arg(fileName).arg(apiVersion).arg(f2::kApiVersion));
        library->unload();
        delete library;
        return false;
    }

    std::string thrown;
    void* created = nullptr;
    f2::guardedCall([&] { created = createFn(); return true; }, &thrown);
    if (!thrown.empty()) {
        errors->append(QString("%1: f2_plugin_create() threw an exception: %2")
                           .arg(fileName, QString::fromUtf8(thrown.c_str())));
        library->unload();
        delete library;
        return false;
    }

    auto* plugin = static_cast<f2::IPlugin*>(created);
    if (!plugin) {
        errors->append(QString("%1: the plugin returned no object").arg(fileName));
        library->unload();
        delete library;
        return false;
    }

    CollectingSink sink;
    thrown.clear();
    const bool started = f2::guardedCall([&] { return plugin->initialize(sink); }, &thrown);
    if (!started) {
        const QString reason = !thrown.empty()
            ? QString("initialize() threw an exception: %1")
                  .arg(QString::fromUtf8(thrown.c_str()))
            : (sink.errors.isEmpty() ? QStringLiteral("the plugin refused to start")
                                     : sink.errors.join(QStringLiteral("; ")));
        errors->append(QString("%1: %2").arg(fileName, reason));
        destroyFn(plugin);
        library->unload();
        delete library;
        return false;
    }

    f2::Metadata metadata;
    thrown.clear();
    f2::guardedCall([&] { metadata = plugin->metadata(); return true; }, &thrown);
    if (!thrown.empty()) {
        errors->append(QString("%1: metadata() threw an exception: %2")
                           .arg(fileName, QString::fromUtf8(thrown.c_str())));
        plugin->shutdown();
        destroyFn(plugin);
        library->unload();
        delete library;
        return false;
    }

    const unsigned supported = supportedCategories(plugin);
    if (supported == 0) {
        errors->append(QString("%1: the plugin implements no plugin interface").arg(fileName));
        plugin->shutdown();
        destroyFn(plugin);
        library->unload();
        delete library;
        return false;
    }

    PluginDescription description;
    description.id = QString::fromUtf8(metadata.id.c_str());
    description.name = QString::fromUtf8(metadata.name.c_str());
    description.author = QString::fromUtf8(metadata.author.c_str());
    description.version = QString::fromUtf8(metadata.version.c_str());
    description.description = QString::fromUtf8(metadata.description.c_str());
    description.apiVersion = apiVersion;
    description.category = metadata.category;
    description.capabilities = metadata.capabilities;
    description.supportedCategories = supported;
    description.actionLabel = description.name;
    description.compatible = true;
    fillCommonFields(description, filePath);

    if (description.id.isEmpty()) {
        description.id = description.name;
    }
    description.enabled = !disabledPluginIds().contains(description.id, Qt::CaseInsensitive);

    entry.library = library;
    entry.info = description;
    entry.plugin = plugin;
    entry.destroyPlugin = destroyFn;
    entry.legacyAdapter = false;
    return true;
}

bool PluginManager::loadLegacy(Entry& entry, QLibrary* library, const QString& filePath,
                               QStringList* errors)
{
    const QString fileName = QFileInfo(filePath).fileName();

    const auto resolve = [&](const char* symbol) {
        return library->resolve(symbol);
    };
    const auto infoFn = reinterpret_cast<InfoFn>(resolve("f2_plugin_info"));
    const auto initFn = reinterpret_cast<InitFn>(resolve("f2_plugin_init"));
    const auto allocFn = reinterpret_cast<AllocFn>(resolve("f2_plugin_alloc"));
    const auto freeFn = reinterpret_cast<FreeFn>(resolve("f2_plugin_free"));
    const auto transformFn = reinterpret_cast<TransformFn>(resolve("f2_plugin_transform"));

    if (!infoFn || !initFn || !allocFn || !freeFn || !transformFn) {
        errors->append(QString("%1: not an editor plugin (a required function is missing)").arg(fileName));
        library->unload();
        delete library;
        return false;
    }

    if (initFn() != 0) {
        errors->append(QString("%1: the plugin refused to start").arg(fileName));
        library->unload();
        delete library;
        return false;
    }

    const F2PluginInfo* raw = infoFn();
    if (!raw) {
        errors->append(QString("%1: the plugin returned no info").arg(fileName));
        library->unload();
        delete library;
        return false;
    }

    if (raw->api_version != F2_PLUGIN_API_VERSION) {
        PluginDescription description;
        description.name = QFileInfo(filePath).completeBaseName();
        description.actionLabel = description.name;
        description.apiVersion = raw->api_version;
        description.compatible = false;
        description.compatibilityNote = QString("API version %1, this editor needs %2")
            .arg(raw->api_version).arg(F2_PLUGIN_API_VERSION);
        fillCommonFields(description, filePath);
        m_incompatible.append(description);
        errors->append(QString("%1: API version %2, this editor needs %3")
            .arg(fileName).arg(raw->api_version).arg(F2_PLUGIN_API_VERSION));
        library->unload();
        delete library;
        return false;
    }

    auto* adapter = new LegacyTransformerPlugin(*raw, transformFn, freeFn);

    PluginDescription description;
    description.id = QString::fromUtf8(raw->id ? raw->id : "");
    description.name = QString::fromUtf8(raw->name ? raw->name : "");
    description.author = QString::fromUtf8(raw->author ? raw->author : "");
    description.version = QString::fromUtf8(raw->version ? raw->version : "");
    description.description = QString::fromUtf8(raw->description ? raw->description : "");
    description.actionLabel = QString::fromUtf8(raw->action_label ? raw->action_label : "");
    description.apiVersion = F2_PLUGIN_API_VERSION;
    description.category = f2::Category::Transformer;
    description.capabilities = f2::CapReadDocument | f2::CapModifyDocument;
    description.supportedCategories = f2::categoryBit(f2::Category::Transformer);
    description.legacy = true;
    description.compatible = true;
    fillCommonFields(description, filePath);

    if (description.id.isEmpty()) {
        description.id = description.name;
    }
    description.enabled = !disabledPluginIds().contains(description.id, Qt::CaseInsensitive);

    entry.library = library;
    entry.info = description;
    entry.plugin = adapter;
    entry.destroyPlugin = nullptr;
    entry.legacyAdapter = true;
    return true;
}

bool PluginManager::isEnabled(int index) const
{
    if (index < 0 || index >= m_plugins.size()) {
        return false;
    }
    return m_plugins.at(index).enabled;
}

void PluginManager::setEnabled(int index, bool enabled)
{
    if (index < 0 || index >= m_plugins.size()) {
        return;
    }
    m_plugins[index].enabled = enabled;
    if (index < m_entries.size()) {
        m_entries[index].info.enabled = enabled;
    }

    const QString id = m_plugins.at(index).id;
    if (id.isEmpty()) {
        return;
    }
    QStringList disabled = disabledPluginIds();
    disabled.removeAll(id);
    if (!enabled) {
        disabled << id;
    }
    saveDisabledPluginIds(disabled);
}

bool PluginManager::supports(int index, f2::Category category) const
{
    if (index < 0 || index >= m_plugins.size()) {
        return false;
    }
    return (m_plugins.at(index).supportedCategories & f2::categoryBit(category)) != 0;
}

QStringList PluginManager::commands(int index) const
{
    if (index < 0 || index >= m_entries.size() || !m_entries.at(index).plugin) {
        return QStringList();
    }
    auto* plugin = dynamic_cast<f2::IEditorCommandPlugin*>(m_entries.at(index).plugin);
    if (!plugin) {
        return QStringList();
    }
    std::string thrown;
    std::vector<std::string> names;
    f2::guardedCall([&] { names = plugin->commands(); return true; }, &thrown);
    if (!thrown.empty()) {
        return QStringList();
    }

    QStringList list;
    for (const std::string& command : names) {
        list << QString::fromUtf8(command.c_str());
    }
    return list;
}

bool PluginManager::checkEntry(int index, QString* error) const
{
    if (index < 0 || index >= m_entries.size() || !m_entries.at(index).plugin) {
        if (error) {
            *error = QStringLiteral("The plugin is not loaded.");
        }
        return false;
    }
    return true;
}

bool PluginManager::checkEnabled(int index, QString* error) const
{
    if (!checkEntry(index, error)) {
        return false;
    }
    if (!m_entries.at(index).info.enabled) {
        if (error) {
            *error = QString("The plugin \"%1\" is disabled.").arg(m_entries.at(index).info.name);
        }
        return false;
    }
    return true;
}

int PluginManager::finishMutation(DocumentTransaction& transaction, const CollectingSink& sink,
                                  bool ok, const QString& pluginName, QString* error)
{
    if (!ok) {
        transaction.rollback();
        if (error) {
            *error = sink.errors.isEmpty()
                ? QString("The plugin \"%1\" reported a failure. All changes are rolled back.")
                      .arg(pluginName)
                : QString("The plugin \"%1\" failed. All changes are rolled back.\n\n%2")
                      .arg(pluginName, sink.errors.join(QStringLiteral("\n")));
        }
        return -1;
    }

    const QStringList newIssues = transaction.newValidationIssues();
    if (!newIssues.isEmpty()) {
        transaction.rollback();
        if (error) {
            *error = QString("The plugin \"%1\" left the dialogue invalid, so all changes are "
                             "rolled back.\n\n%2")
                         .arg(pluginName, newIssues.mid(0, 20).join(QStringLiteral("\n")));
        }
        return -1;
    }

    const int changes = transaction.changedFieldCount();
    transaction.commit();
    return changes;
}

bool PluginManager::finishBoolean(DocumentTransaction& transaction, const CollectingSink& sink,
                                  bool ok, const QString& pluginName, QString* error)
{
    return finishMutation(transaction, sink, ok, pluginName, error) >= 0;
}

int PluginManager::applyToModel(int index, DialogueModel& model, QString* error)
{
    if (!checkEnabled(index, error)) {
        return -1;
    }

    f2::IPlugin* plugin = m_entries.at(index).plugin;
    const QString name = m_entries.at(index).info.name;

    DocumentTransaction transaction(model);
    QtDialogueDocument document(model);
    CollectingSink sink;

    std::string thrown;
    bool ok = false;
    if (auto* transformer = dynamic_cast<f2::IDialogueTransformer*>(plugin)) {
        ok = f2::guardedCall([&] { return transformer->transform(document, sink); }, &thrown);
    } else if (auto* workflow = dynamic_cast<f2::IWorkflowPlugin*>(plugin)) {
        ok = f2::guardedCall([&] { return workflow->run(document, sink); }, &thrown);
    } else {
        if (error) {
            *error = QString("The plugin \"%1\" does not change the dialogue.").arg(name);
        }
        return -1;
    }
    addExceptionMessage(sink, name, thrown);

    return finishMutation(transaction, sink, ok, name, error);
}

bool PluginManager::runValidator(int index, DialogueModel& model, QStringList* messages,
                                 QString* error)
{
    if (!checkEnabled(index, error)) {
        return false;
    }
    auto* validator = dynamic_cast<f2::IDialogueValidator*>(m_entries.at(index).plugin);
    if (!validator) {
        if (error) {
            *error = QString("The plugin \"%1\" is not a validator.")
                         .arg(m_entries.at(index).info.name);
        }
        return false;
    }

    QtDialogueDocument document(model);
    CollectingSink sink;
    std::string thrown;
    const bool ok = f2::guardedCall([&] { return validator->validate(document, sink); }, &thrown);
    addExceptionMessage(sink, m_entries.at(index).info.name, thrown);
    if (messages) {
        *messages = sink.allMessages();
    }
    if (!ok && error && sink.errors.isEmpty()) {
        *error = QString("The plugin \"%1\" reported a failure.")
                     .arg(m_entries.at(index).info.name);
    }
    return ok;
}

bool PluginManager::runImporter(int index, DialogueModel& model, const QString& path,
                                QStringList* messages, QString* error)
{
    if (!checkEnabled(index, error)) {
        return false;
    }
    auto* importer = dynamic_cast<f2::IDialogueImporter*>(m_entries.at(index).plugin);
    if (!importer) {
        if (error) {
            *error = QString("The plugin \"%1\" is not an importer.")
                         .arg(m_entries.at(index).info.name);
        }
        return false;
    }

    DocumentTransaction transaction(model);
    QtDialogueDocument document(model);
    CollectingSink sink;
    std::string thrown;
    const bool ok = f2::guardedCall(
        [&] { return importer->importFile(toUtf8(path), document, sink); }, &thrown);
    addExceptionMessage(sink, m_entries.at(index).info.name, thrown);
    const bool finished = finishBoolean(transaction, sink, ok, m_entries.at(index).info.name, error);
    if (messages) {
        *messages = sink.allMessages();
    }
    return finished;
}

bool PluginManager::runExporter(int index, DialogueModel& model, const QString& path,
                                QStringList* messages, QString* error)
{
    if (!checkEnabled(index, error)) {
        return false;
    }
    auto* exporter = dynamic_cast<f2::IDialogueExporter*>(m_entries.at(index).plugin);
    if (!exporter) {
        if (error) {
            *error = QString("The plugin \"%1\" is not an exporter.")
                         .arg(m_entries.at(index).info.name);
        }
        return false;
    }

    QtDialogueDocument document(model);
    CollectingSink sink;
    std::string thrown;
    const bool ok = f2::guardedCall(
        [&] { return exporter->exportFile(toUtf8(path), document, sink); }, &thrown);
    addExceptionMessage(sink, m_entries.at(index).info.name, thrown);
    if (messages) {
        *messages = sink.allMessages();
    }
    if (!ok && error && sink.errors.isEmpty()) {
        *error = QString("The plugin \"%1\" reported a failure.")
                     .arg(m_entries.at(index).info.name);
    }
    return ok;
}

bool PluginManager::runGenerator(int index, DialogueModel& model, const QString& brief,
                                 QStringList* messages, QString* error)
{
    if (!checkEnabled(index, error)) {
        return false;
    }
    auto* generator = dynamic_cast<f2::IGeneratorPlugin*>(m_entries.at(index).plugin);
    if (!generator) {
        if (error) {
            *error = QString("The plugin \"%1\" is not a generator.")
                         .arg(m_entries.at(index).info.name);
        }
        return false;
    }

    DocumentTransaction transaction(model);
    QtDialogueDocument document(model);
    CollectingSink sink;
    std::string thrown;
    const bool ok = f2::guardedCall(
        [&] { return generator->generate(toUtf8(brief), document, sink); }, &thrown);
    addExceptionMessage(sink, m_entries.at(index).info.name, thrown);
    const bool finished = finishBoolean(transaction, sink, ok, m_entries.at(index).info.name, error);
    if (messages) {
        *messages = sink.allMessages();
    }
    return finished;
}

bool PluginManager::runCommand(int index, const QString& command, DialogueModel& model,
                               QStringList* messages, QString* error)
{
    if (!checkEnabled(index, error)) {
        return false;
    }
    auto* plugin = dynamic_cast<f2::IEditorCommandPlugin*>(m_entries.at(index).plugin);
    if (!plugin) {
        if (error) {
            *error = QString("The plugin \"%1\" has no editor commands.")
                         .arg(m_entries.at(index).info.name);
        }
        return false;
    }

    DocumentTransaction transaction(model);
    QtDialogueDocument document(model);
    CollectingSink sink;
    std::string thrown;
    const bool ok = f2::guardedCall(
        [&] { return plugin->runCommand(toUtf8(command), document, sink); }, &thrown);
    addExceptionMessage(sink, m_entries.at(index).info.name, thrown);
    const bool finished = finishBoolean(transaction, sink, ok, m_entries.at(index).info.name, error);
    if (messages) {
        *messages = sink.allMessages();
    }
    return finished;
}

} // namespace Fallout2
