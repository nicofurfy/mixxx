#pragma once

// [AI-generated code: DJ Coach for the "nicofurfy/mixxx" personal fork]

#include <QJsonArray>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

/// Minimal client for the Anthropic Messages API.
class CoachAiClient : public QObject {
    Q_OBJECT
  public:
    explicit CoachAiClient(QObject* pParent = nullptr);

    /// messages: [{"role":"user"|"assistant","content":"..."}]
    void ask(const QString& apiKey,
            const QString& model,
            const QString& systemPrompt,
            const QJsonArray& messages);
    bool isBusy() const {
        return m_pPendingReply != nullptr;
    }

  signals:
    void replyReady(const QString& text);
    void errorOccurred(const QString& message);

  private slots:
    void slotFinished();

  private:
    QNetworkAccessManager* m_pNetwork;
    QNetworkReply* m_pPendingReply;
};
