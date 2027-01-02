// SerialAgent OpenAI-compatible streaming LLM client (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "LlmClient.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace Sa {

LlmClient::LlmClient(QObject* parent)
  : QObject(parent)
{
  m_idleTimer.setSingleShot(true);
  m_idleTimer.setInterval(120000); // 120s idle timeout for reasoning models
  connect(&m_idleTimer, &QTimer::timeout, this, &LlmClient::onIdleTimeout);
  if (qApp)
    connect(qApp, &QCoreApplication::aboutToQuit, this, &LlmClient::abortRequest);
}

LlmClient::~LlmClient()
{
  abortRequest();
}

QString LlmClient::endpointForBase(const QString& baseUrl)
{
  QString b = baseUrl.trimmed();
  while (b.endsWith(QLatin1Char('/')))
    b.chop(1);
  if (b.endsWith(QStringLiteral("/chat/completions")))
    return b;
  return b + QStringLiteral("/chat/completions");
}

void LlmClient::chatCompletion(const QString& baseUrl, const QString& apiKey, const QString& model,
                              const QJsonArray& messages, const QJsonArray& tools)
{
  abortRequest();

  m_sse.reset();
  m_fullContent.clear();
  m_tools.clear();
  m_finishedEmitted = false;
  m_aborted = false;
  m_running = true;

  QJsonObject body;
  body.insert(QStringLiteral("model"), model);
  body.insert(QStringLiteral("messages"), messages);
  if (!tools.isEmpty())
    body.insert(QStringLiteral("tools"), tools);
  body.insert(QStringLiteral("stream"), true);
  body.insert(QStringLiteral("temperature"), 0.3);

  const QUrl url(endpointForBase(baseUrl));
  // Never send loopback LLM traffic (local Ollama / local servers) through system/WPAD proxies;
  // Windows proxy auto-detect otherwise intercepts 127.0.0.1 requests with 407 responses.
  const QString host = url.host().toLower();
  const bool isLoopback = host == QLatin1String("127.0.0.1")
                          || host == QLatin1String("localhost")
                          || host == QLatin1String("::1");
  m_nam.setProxy(isLoopback ? QNetworkProxy(QNetworkProxy::NoProxy)
                            : QNetworkProxy(QNetworkProxy::DefaultProxy));

  QNetworkRequest req(url);
  req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
  req.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());
  req.setRawHeader("Accept", "text/event-stream");
  // SSE streaming is standard over HTTP/1.1; avoids h2c negotiation against simple local servers.
  req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

  m_reply = m_nam.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
  connect(m_reply, &QNetworkReply::readyRead, this, &LlmClient::onReadyRead);
  connect(m_reply, &QNetworkReply::finished, this, &LlmClient::onFinished);
  m_idleTimer.start();
}

void LlmClient::abortRequest()
{
  m_idleTimer.stop();
  m_aborted = true;
  QNetworkReply* old = m_reply;
  m_reply = nullptr; // detach BEFORE abort(), because abort() emits finished synchronously
  if (old) {
    old->abort();
    old->deleteLater();
  }
  m_running = false;
}

void LlmClient::onReadyRead()
{
  QNetworkReply* r = qobject_cast<QNetworkReply*>(sender());
  if (!r || r != m_reply || m_aborted)
    return;
  m_idleTimer.start();
  const QByteArray bytes = r->readAll();
  const QStringList events = m_sse.appendBytes(bytes);
  for (const auto& e : events)
    handleEventData(e);
}

void LlmClient::handleEventData(const QString& data)
{
  const QString trimmed = data.trimmed();
  if (trimmed.isEmpty())
    return;
  if (trimmed == QLatin1String("[DONE]")) {
    emitTurnFinishedOnce();
    return;
  }

  const QJsonDocument doc = QJsonDocument::fromJson(trimmed.toUtf8());
  if (!doc.isObject())
    return;
  const QJsonObject root = doc.object();
  if (root.contains(QStringLiteral("error"))) {
    const QString msg = root.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
    if (!msg.isEmpty() && !m_finishedEmitted) {
      m_finishedEmitted = true;
      m_running = false;
      m_idleTimer.stop();
      Q_EMIT requestFailed(QStringLiteral("模型接口返回错误：%1").arg(msg));
      return;
    }
  }

  const auto choices = root.value(QStringLiteral("choices")).toArray();
  if (choices.isEmpty())
    return;
  const auto delta = choices.at(0).toObject().value(QStringLiteral("delta")).toObject();

  const QString piece = delta.value(QStringLiteral("content")).toString();
  if (!piece.isEmpty()) {
    m_fullContent.append(piece);
    Q_EMIT partialTextChanged(m_fullContent);
  }

  const auto tcs = delta.value(QStringLiteral("tool_calls")).toArray();
  for (const auto& tv : tcs) {
    const auto t = tv.toObject();
    const int idx = t.value(QStringLiteral("index")).toInt(0);
    auto& acc = m_tools[idx];
    const QString idPart = t.value(QStringLiteral("id")).toString();
    if (!idPart.isEmpty() && !acc.id.contains(idPart))
      acc.id += idPart;
    const auto fn = t.value(QStringLiteral("function")).toObject();
    const QString namePart = fn.value(QStringLiteral("name")).toString();
    if (!namePart.isEmpty() && !acc.name.contains(namePart))
      acc.name += namePart;
    acc.arguments += fn.value(QStringLiteral("arguments")).toString();
  }
}

void LlmClient::emitTurnFinishedOnce()
{
  if (m_finishedEmitted)
    return;
  m_finishedEmitted = true;
  m_running = false;
  m_idleTimer.stop();

  QJsonObject msg;
  msg.insert(QStringLiteral("role"), QStringLiteral("assistant"));
  msg.insert(QStringLiteral("content"), m_fullContent);

  if (!m_tools.isEmpty()) {
    QJsonArray arr;
    for (auto it = m_tools.constBegin(); it != m_tools.constEnd(); ++it) {
      const ToolAccum& a = it.value();
      QJsonObject fn;
      fn.insert(QStringLiteral("name"), a.name);
      fn.insert(QStringLiteral("arguments"), a.arguments);
      QJsonObject tc;
      tc.insert(QStringLiteral("id"), a.id.isEmpty() ? QStringLiteral("call_%1").arg(it.key()) : a.id);
      tc.insert(QStringLiteral("type"), QStringLiteral("function"));
      tc.insert(QStringLiteral("function"), fn);
      arr.append(tc);
    }
    msg.insert(QStringLiteral("tool_calls"), arr);
  }

  Q_EMIT turnFinished(msg);
}

void LlmClient::onFinished()
{
  QNetworkReply* r = qobject_cast<QNetworkReply*>(sender());
  if (!r || r != m_reply || m_aborted)
    return;

  // Drain remaining buffered events before possibly emitting turnFinished
  const QByteArray bytes = r->readAll();
  const QStringList events = m_sse.appendBytes(bytes);
  for (const auto& e : events)
    handleEventData(e);

  // A turnFinished handler may already have started a new request (replaced m_reply)
  if (m_reply != r || m_finishedEmitted)
    return;

  const int httpStatus = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  const auto netErr = r->error();
  if (netErr != QNetworkReply::NoError || httpStatus >= 400) {
    const QByteArray body = r->readAll();
    QString detail = QString::fromUtf8(body).trimmed();
    if (detail.size() > 400)
      detail = detail.left(400) + QStringLiteral("...");
    const QString errStr = r->errorString();
    m_reply = nullptr;
    m_running = false;
    m_idleTimer.stop();
    r->deleteLater();
    const QString full = QStringLiteral("HTTP %1：%2 %3").arg(httpStatus).arg(errStr, detail).simplified();
    Q_EMIT requestFailed(full.isEmpty() ? QStringLiteral("网络请求失败") : full);
    return;
  }

  m_reply = nullptr;
  r->deleteLater();
  m_idleTimer.stop();
  emitTurnFinishedOnce();
}

void LlmClient::onIdleTimeout()
{
  if (m_running) {
    abortRequest();
    Q_EMIT requestFailed(QStringLiteral("模型响应空闲超时（120 秒无数据）"));
  }
}

} // namespace Sa
