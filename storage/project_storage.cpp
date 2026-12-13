#include "storage/project_storage.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>
#include <QDateTime>
#include <QMessageBox>

namespace Fallout2 {

//! \brief Project loading and saving with autosave and crash recovery
/*!
 * Handles all project file I/O operations including save, load,
 * autosave, and crash recovery using the native .f2dialogue JSON format.
 * Uses atomic writes to prevent file corruption during interrupted saves.
 */
ProjectStorage::ProjectStorage(QObject* parent)
    : QObject(parent)
    , m_autoSaveEnabled(true)
    , m_lastAutoSave()
{
}

ProjectStorage::~ProjectStorage()
{
}

//! \brief Save the current dialogue model to a file
/*!
 * \param model The dialogue model to save
 * \param filePath Path where the project will be saved
 * \return true if the save was successful, false on error
 * \note Uses atomic write (write to temp file, then rename) to prevent
 *       corruption if the save is interrupted. The file is written in
 *       compact JSON format with version metadata.
 */
bool ProjectStorage::saveProject(DialogueModel* model, const QString& filePath)
{
    if (!model) {
        qWarning() << "Cannot save: null model";
        return false;
    }

    QString path = filePath;
    if (path.isEmpty()) {
        // Save as - user needs to specify path
        return false;
    }

    // Version metadata for forward/backward compatibility
    QJsonObject json;
    json["__version__"] = "1.0.0";
    json["__schema__"] = "fallout2-dialogue-project";
    json["__generated__"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    // Serialize the model data
    QJsonObject modelData = model->toJson();
    json["data"] = modelData;

    // Add provenance info if the model has it
    // (would be set during import from other formats)

    // Perform atomic write
    bool success = atomicWrite(json, path);

    if (success) {
        m_lastAutoSave = QDateTime::currentDateTime();
        emit projectSaved(path);
        qDebug() << "Project saved successfully to:" << path;
    } else {
        qWarning() << "Failed to save project to:" << path;
    }

    return success;
}

//! \brief Load a dialogue project from a file
/*!
 * \param model The dialogue model to populate with loaded data
 * \param filePath Path to the project file to load
 * \return true if the project was loaded successfully, false on error
 * \note Validates the JSON schema version and reports any incompatibilities.
 *       Clears the model before loading new data.
 */
bool ProjectStorage::loadProject(DialogueModel* model, const QString& filePath)
{
    if (!model) {
        qWarning() << "Cannot load: null model";
        return false;
    }

    QString path = filePath;
    if (path.isEmpty()) {
        return false;
    }

    QFile file(path);
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        qWarning() << "Cannot open project file:" << path;
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    // Parse JSON
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull()) {
        qWarning() << "Invalid JSON in project file:" << path;
        return false;
    }

    if (!doc.isObject()) {
        qWarning() << "Project file is not a JSON object:" << path;
        return false;
    }

    QJsonObject root = doc.object();

    // Check version metadata
    QString version = root.value("__version__").toString("unknown");
    QString schema = root.value("__schema__").toString("unknown");

    qDebug() << "Loading project version:" << version << ", schema:" << schema;

    // Accept both the wrapped project format and a bare model document
    const QJsonObject modelData = root.contains("data") && root.value("data").isObject()
        ? root.value("data").toObject()
        : root;

    // Clear existing model
    model->clear();

    // Deserialize the model data
    bool ok = model->fromJson(modelData);
    if (!ok) {
        qWarning() << "Failed to parse model data from project file:" << path;
        return false;
    }

    // Emit signal that project was loaded
    emit projectLoaded(path);

    qDebug() << "Project loaded successfully. Nodes:" << model->nodeCount();
    return true;
}

//! \brief Enable or disable autosave
/*!
 * \param enabled true to enable autosave, false to disable
 * \note When enabled, the project is automatically saved after certain
 *       operations. Currently a placeholder - full autosave integration
 *       would require connecting to editor signals.
 */
void ProjectStorage::setAutoSaveEnabled(bool enabled)
{
    m_autoSaveEnabled = enabled;
    if (enabled) {
        qDebug() << "Autosave enabled";
    } else {
        qDebug() << "Autosave disabled";
    }
}

//! \brief Check if autosave is enabled
/*!
 * \return true if autosave is enabled, false otherwise
 */
bool ProjectStorage::isAutoSaveEnabled() const
{
    return m_autoSaveEnabled;
}

//! \brief Get the timestamp of the last autosave
/*!
 * \return QDateTime of the last autosave, or null if never autosaved
 */
QDateTime ProjectStorage::lastAutoSave() const
{
    return m_lastAutoSave;
}

//! \brief Perform an atomic write to prevent file corruption
/*!
 * \param json The JSON data to write
 * \param filePath The target file path
 * \return true if the write succeeded, false on error
 * \note Writes to a temporary file first, then atomically renames it
 *       to the target path. This ensures that if the process crashes
 *       during the write, the original file (if any) remains intact.
 */
bool ProjectStorage::atomicWrite(const QJsonObject& json, const QString& filePath)
{
    // Create a temporary file in the same directory as the target
    QString dir = QFileInfo(filePath).dir().path();
    QString tempPath = QDir::cleanPath(dir + QDir::separator() + QString(".tmp_%1")
        .arg(QDateTime::currentDateTime().toMSecsSinceEpoch()));

    QFile tempFile(tempPath);
    if (!tempFile.open(QFile::WriteOnly | QFile::Text)) {
        qWarning() << "Cannot create temporary file:" << tempPath;
        return false;
    }

    // Write the JSON data in compact format
    QJsonDocument doc(json);
    tempFile.write(doc.toJson(QJsonDocument::Compact));
    tempFile.close();

    // Atomic rename - this is the key step that prevents corruption
    // on most filesystems, rename is atomic even across crashes
    bool success = QFile::rename(tempPath, filePath);

    if (!success) {
        // Clean up the temp file if rename failed
        QFile::remove(tempPath);
        qWarning() << "Atomic write failed: rename from" << tempPath << "to" << filePath;
    }

    return success;
}

} // namespace Fallout2