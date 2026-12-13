#include "ai_client.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace Fallout2 {

QString AiSettings::endpoint() const
{
    QString url = baseUrl.trimmed();
    if (url.isEmpty()) {
        return QString();
    }
    while (url.endsWith(QLatin1Char('/'))) {
        url.chop(1);
    }
    if (!url.endsWith(QStringLiteral("/chat/completions"))) {
        url += QStringLiteral("/chat/completions");
    }
    return url;
}

QString AiSettings::modelsEndpoint() const
{
    QString url = baseUrl.trimmed();
    if (url.isEmpty()) {
        return QString();
    }
    while (url.endsWith(QLatin1Char('/'))) {
        url.chop(1);
    }
    if (!url.endsWith(QStringLiteral("/models"))) {
        url += QStringLiteral("/models");
    }
    return url;
}

bool AiSettings::isLocal() const
{
    const QUrl url(endpoint());
    if (!url.isValid()) {
        return false;
    }

    const QString host = url.host().toLower();
    return host == QStringLiteral("localhost")
        || host == QStringLiteral("127.0.0.1")
        || host == QStringLiteral("::1")
        || host == QStringLiteral("0.0.0.0");
}

bool AiSettings::isUsable() const
{
    if (endpoint().isEmpty() || model.trimmed().isEmpty()) {
        return false;
    }
    return !apiKey.trimmed().isEmpty() || isLocal();
}

AiClient::AiClient(QObject* parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
}

void AiClient::setSettings(const AiSettings& settings)
{
    m_settings = settings;
}

void AiClient::request(const QString& systemPrompt, const QString& userPrompt)
{
    cancel();

    if (!m_settings.isUsable()) {
        emit failed(QStringLiteral(
            "The AI service is not set up. Add a URL and a model, and a key for a remote service."));
        return;
    }

    QJsonArray messages;
    messages.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("system")},
                                {QStringLiteral("content"), systemPrompt}});
    messages.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                                {QStringLiteral("content"), userPrompt}});

    QJsonObject payload;
    payload[QStringLiteral("model")] = m_settings.model.trimmed();
    payload[QStringLiteral("messages")] = messages;
    payload[QStringLiteral("temperature")] = 0.8;

    const QUrl url(m_settings.endpoint());
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        emit failed(QStringLiteral("The AI service URL is not valid: %1").arg(m_settings.endpoint()));
        return;
    }

    QNetworkRequest networkRequest(url);
    networkRequest.setHeader(QNetworkRequest::ContentTypeHeader,
                             QStringLiteral("application/json"));
    // A local service such as Ollama needs no key
    const QString key = m_settings.apiKey.trimmed();
    if (!key.isEmpty()) {
        networkRequest.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    }

    // A local model can be slow on a CPU, so it gets more time
    int seconds = m_settings.timeoutSeconds > 0 ? m_settings.timeoutSeconds : 90;
    if (m_settings.isLocal()) {
        seconds = qMax(seconds, 300);
    }
    networkRequest.setTransferTimeout(seconds * 1000);

    m_reply = m_network->post(networkRequest,
                              QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(m_reply, &QNetworkReply::finished, this, &AiClient::handleFinished);
}

void AiClient::fetchModels()
{
    if (m_modelsReply) {
        QNetworkReply* old = m_modelsReply;
        m_modelsReply = nullptr;
        old->disconnect(this);
        old->abort();
        old->deleteLater();
    }

    const QUrl url(m_settings.modelsEndpoint());
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        emit modelsReady(QStringList());
        return;
    }

    QNetworkRequest networkRequest(url);
    const QString key = m_settings.apiKey.trimmed();
    if (!key.isEmpty()) {
        networkRequest.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    }
    networkRequest.setTransferTimeout(10000);

    m_modelsReply = m_network->get(networkRequest);
    connect(m_modelsReply, &QNetworkReply::finished, this, &AiClient::handleModelsFinished);
}

void AiClient::handleModelsFinished()
{
    QNetworkReply* reply = m_modelsReply;
    if (!reply) {
        return;
    }
    m_modelsReply = nullptr;
    reply->deleteLater();

    QStringList names;
    if (reply->error() == QNetworkReply::NoError) {
        const QJsonArray data = QJsonDocument::fromJson(reply->readAll()).object()
                                    .value(QStringLiteral("data")).toArray();
        for (const QJsonValue& value : data) {
            const QString name = value.toObject().value(QStringLiteral("id")).toString();
            if (!name.isEmpty() && !names.contains(name)) {
                names.append(name);
            }
        }
    }

    emit modelsReady(names);
}

void AiClient::cancel()
{
    if (!m_reply) {
        return;
    }
    QNetworkReply* reply = m_reply;
    m_reply = nullptr;
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

void AiClient::handleFinished()
{
    QNetworkReply* reply = m_reply;
    if (!reply) {
        return;
    }
    m_reply = nullptr;
    reply->deleteLater();

    const QByteArray data = reply->readAll();

    if (reply->error() != QNetworkReply::NoError) {
        QString message = reply->errorString();

        // Server errors usually carry a readable message
        const QJsonObject body = QJsonDocument::fromJson(data).object();
        QString detail = body.value(QStringLiteral("error")).toObject()
                             .value(QStringLiteral("message")).toString();
        if (detail.isEmpty()) {
            detail = body.value(QStringLiteral("message")).toString();
        }
        if (!detail.isEmpty()) {
            message += QStringLiteral("\n\n") + detail;
        } else {
            const QString plain = QString::fromUtf8(data).trimmed();
            if (!plain.isEmpty() && plain.size() <= 300) {
                message += QStringLiteral("\n\n") + plain;
            }
        }

        emit failed(message);
        return;
    }

    const QJsonObject body = QJsonDocument::fromJson(data).object();
    const QJsonArray choices = body.value(QStringLiteral("choices")).toArray();

    QString text;
    if (!choices.isEmpty()) {
        const QJsonObject first = choices.first().toObject();
        text = first.value(QStringLiteral("message")).toObject()
                   .value(QStringLiteral("content")).toString();
        if (text.isEmpty()) {
            text = first.value(QStringLiteral("text")).toString();
        }
    }

    if (text.trimmed().isEmpty()) {
        emit failed(QStringLiteral("The AI service sent an empty reply."));
        return;
    }

    emit finished(text);
}

} // namespace Fallout2
