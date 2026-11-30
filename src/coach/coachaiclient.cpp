// [AI-generated code: DJ Coach for the "nicofurfy/mixxx" personal fork]

#include "coach/coachaiclient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include "moc_coachaiclient.cpp"

namespace {
const QUrl kMessagesUrl(QStringLiteral("https://api.anthropic.com/v1/messages"));
constexpr int kMaxTokens = 1024;
constexpr int kTimeoutMs = 60000;
} // namespace

CoachAiClient::CoachAiClient(QObject* pParent)
        : QObject(pParent),
          m_pNetwork(new QNetworkAccessManager(this)),
          m_pPendingReply(nullptr) {
}

void CoachAiClient::ask(const QString& apiKey,
        const QString& model,
        const QString& systemPrompt,
        const QJsonArray& messages) {
    if (m_pPendingReply) {
        emit errorOccurred(tr("Attendi la risposta precedente."));
        return;
    }
    if (apiKey.trimmed().isEmpty()) {
        emit errorOccurred(tr("Inserisci la chiave API Anthropic nelle impostazioni della chat."));
        return;
    }

    QNetworkRequest request(kMessagesUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("x-api-key", apiKey.trimmed().toUtf8());
    request.setRawHeader("anthropic-version", "2023-06-01");
    request.setTransferTimeout(kTimeoutMs);

    QJsonObject body;
    body.insert(QStringLiteral("model"), model.trimmed());
    body.insert(QStringLiteral("max_tokens"), kMaxTokens);
    body.insert(QStringLiteral("system"), systemPrompt);
    body.insert(QStringLiteral("messages"), messages);

    m_pPendingReply = m_pNetwork->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(m_pPendingReply, &QNetworkReply::finished, this, &CoachAiClient::slotFinished);
}

void CoachAiClient::slotFinished() {
    QNetworkReply* pReply = m_pPendingReply;
    m_pPendingReply = nullptr;
    if (!pReply) {
        return;
    }
    pReply->deleteLater();

    const QByteArray data = pReply->readAll();
    const QJsonObject obj = QJsonDocument::fromJson(data).object();

    if (pReply->error() != QNetworkReply::NoError) {
        QString message = obj.value(QStringLiteral("error"))
                                  .toObject()
                                  .value(QStringLiteral("message"))
                                  .toString();
        if (message.isEmpty()) {
            message = pReply->errorString();
        }
        const int status = pReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401) {
            message = tr("Chiave API non valida (401). Controlla la chiave.");
        }
        emit errorOccurred(message);
        return;
    }

    QString text;
    const QJsonArray content = obj.value(QStringLiteral("content")).toArray();
    for (const auto& block : content) {
        const QJsonObject blockObj = block.toObject();
        if (blockObj.value(QStringLiteral("type")).toString() == QLatin1String("text")) {
            text += blockObj.value(QStringLiteral("text")).toString();
        }
    }
    if (text.isEmpty()) {
        emit errorOccurred(tr("Risposta vuota dal servizio AI."));
        return;
    }
    emit replyReady(text);
}
