#include "plugin/document_transaction.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QMap>
#include <QSet>

#include "core/model/dialogue_model.h"

namespace Fallout2 {

namespace {

QMap<QString, QJsonObject> indexNodes(const QJsonObject& json)
{
    QMap<QString, QJsonObject> nodes;
    for (const QJsonValue& value : json.value(QStringLiteral("nodes")).toArray()) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        nodes.insert(object.value(QStringLiteral("id")).toString(), object);
    }
    return nodes;
}

bool arraysDiffer(const QJsonArray& left, const QJsonArray& right)
{
    return left != right;
}

} // namespace

DocumentTransaction::DocumentTransaction(DialogueModel& model)
    : m_model(model)
{
    begin();
}

void DocumentTransaction::begin()
{
    m_before = m_model.toJson();
    m_issuesBefore = m_model.validate();
    m_active = true;
}

void DocumentTransaction::rollback()
{
    if (!m_active) {
        return;
    }
    m_model.fromJson(m_before);
    m_active = false;
}

void DocumentTransaction::commit()
{
    m_active = false;
}

QJsonObject DocumentTransaction::current() const
{
    return m_model.toJson();
}

bool DocumentTransaction::changed() const
{
    return m_model.toJson() != m_before;
}

int DocumentTransaction::changedFieldCount() const
{
    const QMap<QString, QJsonObject> before = indexNodes(m_before);
    const QMap<QString, QJsonObject> after = indexNodes(m_model.toJson());

    QSet<QString> ids;
    for (auto it = before.constBegin(); it != before.constEnd(); ++it) {
        ids.insert(it.key());
    }
    for (auto it = after.constBegin(); it != after.constEnd(); ++it) {
        ids.insert(it.key());
    }

    int changes = 0;
    const QStringList textFields = {
        QStringLiteral("speaker"),
        QStringLiteral("dialogue"),
        QStringLiteral("comments")
    };

    for (const QString& id : ids) {
        const bool hadBefore = before.contains(id);
        const bool hasAfter = after.contains(id);
        if (hadBefore != hasAfter) {
            ++changes;
            continue;
        }

        const QJsonObject oldNode = before.value(id);
        const QJsonObject newNode = after.value(id);

        for (const QString& field : textFields) {
            if (oldNode.value(field).toString() != newNode.value(field).toString()) {
                ++changes;
            }
        }
        if (oldNode.value(QStringLiteral("x")).toDouble(-1)
                != newNode.value(QStringLiteral("x")).toDouble(-1)
            || oldNode.value(QStringLiteral("y")).toDouble(-1)
                != newNode.value(QStringLiteral("y")).toDouble(-1)) {
            ++changes;
        }

        const QJsonArray oldOptions = oldNode.value(QStringLiteral("playerOptions")).toArray();
        const QJsonArray newOptions = newNode.value(QStringLiteral("playerOptions")).toArray();
        changes += qAbs(oldOptions.size() - newOptions.size());
        const int common = qMin(oldOptions.size(), newOptions.size());
        for (int i = 0; i < common; ++i) {
            if (arraysDiffer(QJsonArray{oldOptions.at(i)}, QJsonArray{newOptions.at(i)})) {
                ++changes;
            }
        }
    }

    if (m_before.value(QStringLiteral("title")).toString()
        != m_model.toJson().value(QStringLiteral("title")).toString()) {
        ++changes;
    }
    return changes;
}

QStringList DocumentTransaction::newValidationIssues() const
{
    const QSet<QString> before(m_issuesBefore.constBegin(), m_issuesBefore.constEnd());
    QStringList added;
    for (const QString& issue : m_model.validate()) {
        if (!before.contains(issue)) {
            added << issue;
        }
    }
    return added;
}

} // namespace Fallout2
