#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "plugin/f2_plugin.h"
#include "plugin/f2_plugin_api.h"

class QLibrary;

namespace Fallout2 {

class DialogueModel;
class CollectingSink;
class DocumentTransaction;

//! One loaded plugin, described by the data the DLL reports
struct PluginDescription
{
    QString id;
    QString name;
    QString author;
    QString version;
    QString description;
    QString actionLabel;
    QString filePath;
    int apiVersion{1};
    f2::Category category{f2::Category::Transformer}; //!< Primary category
    unsigned capabilities{0};          //!< f2::Capability flags
    unsigned supportedCategories{0};   //!< Bits from f2::categoryBit()
    bool legacy{false};                //!< Loaded through the version 1 adapter
    bool enabled{true};
    bool compatible{true};             //!< False when the API version is wrong
    QString compatibilityNote;
};

//! \brief Loads editor plugins (DLLs) and runs them on the dialogue document
/*!
 * Plugins are found in these folders, in this order:
 *   - <app dir>/dialogue-plugins
 *   - <app dir>/../dialogue-plugins
 *   - <user app data>/dialogue-plugins
 *
 * A DLL with the version 2 entry points is loaded as a v2 plugin. A DLL with
 * the version 1 f2_plugin_* functions is wrapped by the legacy adapter, so old
 * plugins keep working as text transformers.
 *
 * Every document change runs inside a transaction. A failed plugin, or a
 * plugin that leaves new validation issues, is rolled back.
 */
class PluginManager
{
public:
    PluginManager();
    ~PluginManager();

    PluginManager(const PluginManager&) = delete;
    PluginManager& operator=(const PluginManager&) = delete;

    //! Folders that are searched for plugins, in load order
    static QStringList pluginFolders();

    //! Create the plugin folders that do not exist yet
    static bool ensurePluginFolders();

    //! Unload all plugins and load every DLL in the plugin folders again.
    //! Returns the number of plugins that loaded.
    int loadAll();

    //! Loaded plugins, in load order
    const QVector<PluginDescription>& plugins() const { return m_plugins; }

    //! Plugins that loaded but cannot run with this editor (wrong API version)
    const QVector<PluginDescription>& incompatiblePlugins() const { return m_incompatible; }

    //! Messages from the last loadAll() call
    const QStringList& loadErrors() const { return m_errors; }

    //! True when the plugin is enabled in the settings
    bool isEnabled(int index) const;

    //! Enable or disable a plugin; the value is saved in the settings
    void setEnabled(int index, bool enabled);

    //! True when the plugin implements the interface of this category
    bool supports(int index, f2::Category category) const;

    //! Commands of an editor command plugin
    QStringList commands(int index) const;

    //! Run a transformer or a workflow over all text it asks for.
    //! Returns the number of changed fields, or -1 on error.
    int applyToModel(int index, DialogueModel& model, QString* error);

    //! Run a validator. It does not change the document.
    bool runValidator(int index, DialogueModel& model, QStringList* messages, QString* error);

    //! Read a file into the document. Rolled back on failure.
    bool runImporter(int index, DialogueModel& model, const QString& path,
                     QStringList* messages, QString* error);

    //! Write the document to a file
    bool runExporter(int index, DialogueModel& model, const QString& path,
                     QStringList* messages, QString* error);

    //! Write a new dialogue from a brief. Rolled back on failure.
    bool runGenerator(int index, DialogueModel& model, const QString& brief,
                      QStringList* messages, QString* error);

    //! Run one editor command. Rolled back on failure.
    bool runCommand(int index, const QString& command, DialogueModel& model,
                    QStringList* messages, QString* error);

private:
    struct Entry
    {
        QLibrary* library{nullptr};
        PluginDescription info;
        f2::IPlugin* plugin{nullptr};       //!< Version 2 object, or the legacy adapter
        void (*destroyPlugin)(void*){nullptr}; //!< Version 2 destroy function
        bool legacyAdapter{false};
    };

    bool loadOne(const QString& filePath, QStringList* errors);
    bool loadV2(Entry& entry, QLibrary* library, const QString& filePath, QStringList* errors);
    bool loadLegacy(Entry& entry, QLibrary* library, const QString& filePath, QStringList* errors);

    void unloadAll();

    //! Common end of a changing run: rollback on failure or new validation issues
    int finishMutation(DocumentTransaction& transaction, const CollectingSink& sink,
                       bool ok, const QString& pluginName, QString* error);
    bool finishBoolean(DocumentTransaction& transaction, const CollectingSink& sink,
                       bool ok, const QString& pluginName, QString* error);

    bool checkEntry(int index, QString* error) const;
    bool checkEnabled(int index, QString* error) const;

    static QStringList disabledPluginIds();
    static void saveDisabledPluginIds(const QStringList& ids);

    QVector<Entry> m_entries;
    QVector<PluginDescription> m_plugins;
    QVector<PluginDescription> m_incompatible;
    QStringList m_errors;
};

} // namespace Fallout2
