/*
 * SerialAgent — AI agent controller with confirmation gate (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <atomic>

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariantList>

#include "LlmClient.h"

namespace Sa {

class AgentController : public QObject {
  Q_OBJECT

  Q_PROPERTY(QVariantList chatItems READ chatItems NOTIFY chatItemsChanged)
  Q_PROPERTY(QVariantList auditLog READ auditLog NOTIFY auditLogChanged)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(bool waitingConfirmation READ waitingConfirmation NOTIFY waitingConfirmationChanged)
  Q_PROPERTY(QString streamingText READ streamingText NOTIFY streamingTextChanged)
  Q_PROPERTY(bool hasApiKey READ hasApiKey NOTIFY apiKeyChanged)
  Q_PROPERTY(QString baseUrl READ baseUrl WRITE setBaseUrl NOTIFY settingsChanged)
  Q_PROPERTY(QString model READ model WRITE setModel NOTIFY settingsChanged)

public:
  static AgentController& instance();

  QVariantList chatItems() const { return m_chatItems; }
  QVariantList auditLog() const { return m_auditLog; }
  bool busy() const { return m_busy; }
  bool waitingConfirmation() const { return !m_pendingConfirm.isEmpty(); }
  QString streamingText() const { return m_streamingText; }
  bool hasApiKey() const { return m_hasApiKey; }

  QString baseUrl() const;
  void setBaseUrl(const QString& v);
  QString model() const;
  void setModel(const QString& v);

  Q_INVOKABLE void sendUserMessage(const QString& text);
  Q_INVOKABLE void stopTurn();
  Q_INVOKABLE void respondConfirmation(const QString& toolCallId, bool approved);
  Q_INVOKABLE bool setApiKey(const QString& key);
  Q_INVOKABLE void clearApiKey();
  Q_INVOKABLE void clearChat();

  static QJsonArray toolSchemas();

private:
  explicit AgentController(QObject* parent = nullptr);
  ~AgentController() override;
  Q_DISABLE_COPY(AgentController)

  void startNextLlmRequest();
  void onTurnFinished(const QJsonObject& assistantMsg);
  void onRequestFailed(const QString& err);
  void finishTurn();
  void appendChatItem(const QVariantMap& item);
  void recordAudit(const QString& tool, const QString& decision, const QString& detail);
  QString confirmSummaryFor(const QString& name, const QJsonObject& args) const;
  void runApprovedToolAndAppendResult(const QString& id, const QString& name, const QJsonObject& args, bool userApproved);
  void refreshSystemPrompt();
  void refreshApiKeyAsync();
  QString m_cachedKey;
  bool m_hasApiKey = false;
  std::atomic<bool> m_keyLoadInFlight{false};

  LlmClient m_client;

  QJsonArray m_messages; // OpenAI chat message history
  QVariantList m_chatItems;
  QVariantList m_auditLog;

  // Pending confirmations: toolCallId -> {name, args(QJsonObject via QVariantMap)}
  QHash<QString, QVariantMap> m_pendingConfirm;
  QStringList m_awaitingToolIds;

  bool m_busy = false;
  bool m_turnActive = false;
  int m_rounds = 0;
  QString m_streamingText;

signals:
  void chatItemsChanged();
  void auditLogChanged();
  void busyChanged();
  void waitingConfirmationChanged();
  void streamingTextChanged();
  void apiKeyChanged();
  void settingsChanged();
};

} // namespace Sa
