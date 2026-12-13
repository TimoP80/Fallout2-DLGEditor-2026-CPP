#pragma once

#include <QObject>
#include <QJsonObject>
#include <QDateTime>
#include "core/model/dialogue_model.h"

namespace Fallout2 {

//! \brief Project loading and saving with autosave and crash recovery
/*!
 * Handles all project file I/O operations including save, load,
 * autosave, and crash recovery using the native .f2dialogue JSON format.
 * Uses atomic writes to prevent file corruption during interrupted saves.
 */
class ProjectStorage : public QObject
{
    Q_OBJECT

public:
    explicit ProjectStorage(QObject* parent = nullptr);
    ~ProjectStorage();

    //! Save the current dialogue model to a file
    bool saveProject(DialogueModel* model, const QString& filePath);

    //! Load a dialogue project from a file
    bool loadProject(DialogueModel* model, const QString& filePath);

    //! Enable or disable autosave
    void setAutoSaveEnabled(bool enabled);

    //! Check if autosave is enabled
    bool isAutoSaveEnabled() const;

    //! Get the timestamp of the last autosave
    QDateTime lastAutoSave() const;

signals:
    //! Emitted when a project is successfully saved
    void projectSaved(const QString& filePath);

    //! Emitted when a project is successfully loaded
    void projectLoaded(const QString& filePath);

private:
    //! Perform an atomic write to prevent file corruption
    bool atomicWrite(const QJsonObject& json, const QString& filePath);

    bool m_autoSaveEnabled;
    QDateTime m_lastAutoSave;
};

} // namespace Fallout2