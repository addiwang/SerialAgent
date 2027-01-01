// SerialAgent OpenAI-compatible streaming LLM client (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QJsonObject>
#include <QJsonArray>
#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTimer>

#include "SseParser.h"

class QNetworkReply;

namespace Sa {

class LlmClient : public QObject {
  Q_OBJECT

public:
  explicit LlmClient(QObject* parent = nullptr);
  ~LlmClient() override;

  void chatCompletion(const QString& baseUrl, const QString& apiKey, const QString& model,
                      const QJsonArray& messages, const QJsonArray& tools);
  void abortRequest();
  bool isRunning() const { return m_running; }

  // Helper: build a chat/completions endpoint from base URL
  static QString endpointForBase(const QString& baseUrl);

signals:
  void partialTextChanged(const QString& fullTextSoFar);
  void turnFinished(const QJsonObject& assistantMessage);
  void requestFailed(const QString& errorMessage);

private slots:
  void onReadyRead();
  void onFinished();
  void onIdleTimeout();

private:
  void handleEventData(const QString& data);
  void emitTurnFinishedOnce();

  QNetworkAccessManager m_nam;
  QNetworkReply* m_reply = nullptr;
  SseParser m_sse;
  QTimer m_idleTimer;

  QString m_fullContent;
  struct ToolAccum {
    QString id;
    QString name;
    QString arguments;
  };
  QMap<int, ToolAccum> m_tools;

  bool m_running = false;
  bool m_finishedEmitted = false;
  bool m_aborted = false;
};

} // namespace Sa
