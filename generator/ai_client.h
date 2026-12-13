#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;

namespace Fallout2 {

//! Connection data for an OpenAI-compatible chat API
struct AiSettings
{
    QString baseUrl{QStringLiteral("https://api.openai.com/v1")}; //!< API root, without the path
    QString model{QStringLiteral("gpt-4o-mini")};
    QString apiKey;
    int timeoutSeconds{90};

    //! Full chat completions URL; "/chat/completions" is added when missing
    QString endpoint() const;

    //! Model list URL; "/models" is added when missing
    QString modelsEndpoint() const;

    //! True when the URL points at this computer, for example a local Ollama
    bool isLocal() const;

    //! True when a URL and a model are set. A local service needs no key.
    bool isUsable() const;
};

//! \brief Sends one prompt to the AI service and reports the reply text
class AiClient : public QObject
{
    Q_OBJECT

public:
    explicit AiClient(QObject* parent = nullptr);

    void setSettings(const AiSettings& settings);
    const AiSettings& settings() const { return m_settings; }

    //! True while a request is open
    bool isRunning() const { return m_reply != nullptr; }

    //! Post the two prompts to the service; the answer comes as a signal
    void request(const QString& systemPrompt, const QString& userPrompt);

    //! Ask the service for its model names; the answer comes as a signal
    void fetchModels();

    //! Abort the open request without a signal
    void cancel();

signals:
    //! The reply text from the model
    void finished(const QString& text);

    //! The request failed; the text can be shown to the user
    void failed(const QString& message);

    //! The model names from fetchModels(); empty when the service did not answer
    void modelsReady(const QStringList& names);

private:
    void handleFinished();
    void handleModelsFinished();

    QNetworkAccessManager* m_network{nullptr};
    QNetworkReply* m_reply{nullptr};
    QNetworkReply* m_modelsReply{nullptr};
    AiSettings m_settings;
};

} // namespace Fallout2
