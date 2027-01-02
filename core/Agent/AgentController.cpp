/*
 * SerialAgent — AI agent controller with confirmation gate (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "AgentController.h"
#include "KeyStore.h"
#include <thread>
#include <QPointer>
#include "../Acquisition/WizardController.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>

namespace Sa {

namespace {

QJsonObject makeToolSchema(const QString& name, const QString& desc, const QJsonObject& props, const QJsonArray& required)
{
  QJsonObject params;
  params.insert(QStringLiteral("type"), QStringLiteral("object"));
  params.insert(QStringLiteral("properties"), props);
  if (!required.isEmpty())
    params.insert(QStringLiteral("required"), required);

  QJsonObject fn;
  fn.insert(QStringLiteral("name"), name);
  fn.insert(QStringLiteral("description"), desc);
  fn.insert(QStringLiteral("parameters"), params);

  QJsonObject wrap;
  wrap.insert(QStringLiteral("type"), QStringLiteral("function"));
  wrap.insert(QStringLiteral("function"), fn);
  return wrap;
}

QJsonObject propType(const QString& type, const QString& desc)
{
  QJsonObject o;
  o.insert(QStringLiteral("type"), type);
  o.insert(QStringLiteral("description"), desc);
  return o;
}

QString compactJson(const QJsonObject& obj)
{
  return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

} // namespace

AgentController& AgentController::instance()
{
  static AgentController s_instance;
  return s_instance;
}

AgentController::AgentController(QObject* parent)
  : QObject(parent)
{
  connect(&m_client, &LlmClient::partialTextChanged, this, [this](const QString& full) {
    m_streamingText = full;
    Q_EMIT streamingTextChanged();
  });
  connect(&m_client, &LlmClient::turnFinished, this, &AgentController::onTurnFinished);
  connect(&m_client, &LlmClient::requestFailed, this, &AgentController::onRequestFailed);
  if (qApp)
    connect(qApp, &QCoreApplication::aboutToQuit, this, &AgentController::stopTurn);
  QMetaObject::invokeMethod(this, [this]() { refreshApiKeyAsync(); }, Qt::QueuedConnection);
}

AgentController::~AgentController() = default;

void AgentController::refreshApiKeyAsync()
{
  if (m_keyLoadInFlight.exchange(true))
    return;
  QPointer<AgentController> self(this);
  std::thread([self]() {
    const QString key = KeyStore::loadKey();
    QMetaObject::invokeMethod(self.data(), [self, key]() {
      if (!self)
        return;
      self->m_cachedKey = key;
      self->m_hasApiKey = !key.isEmpty();
      self->m_keyLoadInFlight.store(false);
      Q_EMIT self->apiKeyChanged();
    }, Qt::QueuedConnection);
  }).detach();
}

QString AgentController::baseUrl() const
{
  return QSettings().value(QStringLiteral("Agent/BaseUrl"), QStringLiteral("https://api.deepseek.com")).toString();
}

void AgentController::setBaseUrl(const QString& v)
{
  if (v.trimmed().isEmpty() || v == baseUrl())
    return;
  QSettings().setValue(QStringLiteral("Agent/BaseUrl"), v.trimmed());
  Q_EMIT settingsChanged();
}

QString AgentController::model() const
{
  return QSettings().value(QStringLiteral("Agent/Model"), QStringLiteral("deepseek-chat")).toString();
}

void AgentController::setModel(const QString& v)
{
  if (v.trimmed().isEmpty() || v == model())
    return;
  QSettings().setValue(QStringLiteral("Agent/Model"), v.trimmed());
  Q_EMIT settingsChanged();
}

QJsonArray AgentController::toolSchemas()
{
  QJsonArray arr;

  arr.append(makeToolSchema(QStringLiteral("get_wizard_state"),
                            QStringLiteral("只读：获取当前采集向导阶段、接口参数、点位摘要和采集状态"),
                            QJsonObject(), QJsonArray()));
  arr.append(makeToolSchema(QStringLiteral("list_serial_ports"),
                            QStringLiteral("只读：列出本机当前可用的串口名称列表（如 ttyUSB0、cu.usbserial-xxxx）"),
                            QJsonObject(), QJsonArray()));

  QJsonObject linkProps;
  linkProps.insert(QStringLiteral("transport"), propType(QStringLiteral("string"), QStringLiteral("serial 或 tcp")));
  linkProps.insert(QStringLiteral("port"), propType(QStringLiteral("string"), QStringLiteral("串口名称（串口模式必填）")));
  linkProps.insert(QStringLiteral("baudRate"), propType(QStringLiteral("integer"), QStringLiteral("波特率，例如 9600、19200、115200")));
  linkProps.insert(QStringLiteral("parity"), propType(QStringLiteral("string"), QStringLiteral("校验方式 None / Even / Odd")));
  linkProps.insert(QStringLiteral("dataBits"), propType(QStringLiteral("integer"), QStringLiteral("数据位 7 或 8")));
  linkProps.insert(QStringLiteral("stopBits"), propType(QStringLiteral("integer"), QStringLiteral("停止位 1 或 2")));
  linkProps.insert(QStringLiteral("protocol"), propType(QStringLiteral("string"), QStringLiteral("modbus-rtu 或 modbus-tcp")));
  linkProps.insert(QStringLiteral("host"), propType(QStringLiteral("string"), QStringLiteral("TCP 主机 IP（TCP 模式使用）")));
  linkProps.insert(QStringLiteral("tcpPort"), propType(QStringLiteral("integer"), QStringLiteral("TCP 端口，默认 502")));
  linkProps.insert(QStringLiteral("unitId"), propType(QStringLiteral("integer"), QStringLiteral("Modbus 站号 / Unit ID（0–247）")));
  linkProps.insert(QStringLiteral("pollIntervalMs"), propType(QStringLiteral("integer"), QStringLiteral("采集周期毫秒，>=100")));
  arr.append(makeToolSchema(QStringLiteral("set_transport_params"),
                            QStringLiteral("设置连接与 Modbus 参数（界面会向用户弹确认卡，批准后才生效）。只需传要修改的字段。"),
                            linkProps, QJsonArray()));

  arr.append(makeToolSchema(QStringLiteral("run_modbus_probe"),
                            QStringLiteral("按当前参数与点位执行一次 Modbus 只读试采（界面确认后执行），返回原始十六进制收发帧与解析出的数值，用于验证配置是否正确。"),
                            QJsonObject(), QJsonArray()));

  QJsonObject pointProps;
  pointProps.insert(QStringLiteral("name"), propType(QStringLiteral("string"), QStringLiteral("点位中文名称，如 温度、湿度、转速")));
  pointProps.insert(QStringLiteral("function"), propType(QStringLiteral("integer"), QStringLiteral("Modbus 功能码：3 保持寄存器，4 输入寄存器，1 线圈，2 离散输入")));
  pointProps.insert(QStringLiteral("address"), propType(QStringLiteral("integer"), QStringLiteral("起始寄存器地址（0 起始）")));
  pointProps.insert(QStringLiteral("dataType"), propType(QStringLiteral("string"), QStringLiteral("UINT16 / INT16 / UINT32 / INT32 / FLOAT32（线圈可省略）")));
  pointProps.insert(QStringLiteral("byteOrder"), propType(QStringLiteral("string"), QStringLiteral("ABCD / CDAB / BADC / DCBA，默认 ABCD")));
  pointProps.insert(QStringLiteral("scale"), propType(QStringLiteral("number"), QStringLiteral("线性缩放系数，默认 1")));
  pointProps.insert(QStringLiteral("offset"), propType(QStringLiteral("number"), QStringLiteral("偏移量，默认 0")));
  pointProps.insert(QStringLiteral("unit"), propType(QStringLiteral("string"), QStringLiteral("工程单位，如 ℃、%RH、MPa、rpm")));
  QJsonObject ptObj = propType(QStringLiteral("object"), QStringLiteral("点位定义"));
  ptObj.insert(QStringLiteral("properties"), pointProps);
  QJsonArray ptReq{QStringLiteral("name"), QStringLiteral("function"), QStringLiteral("address")};
  ptObj.insert(QStringLiteral("required"), ptReq);

  QJsonObject pointListProps;
  QJsonObject pointsArray = propType(QStringLiteral("array"), QStringLiteral("完整的点位定义数组（会替换当前点位表）"));
  pointsArray.insert(QStringLiteral("items"), ptObj);
  pointListProps.insert(QStringLiteral("points"), pointsArray);
  arr.append(makeToolSchema(QStringLiteral("apply_point_list"),
                            QStringLiteral("设置完整的点位表（界面确认后替换当前点位）"),
                            pointListProps, QJsonArray{QStringLiteral("points")}));

  arr.append(makeToolSchema(QStringLiteral("start_acquisition"),
                            QStringLiteral("开始按周期采集当前点位（界面确认后执行）。建议在只读试采验证成功后再调用。"),
                            QJsonObject(), QJsonArray()));
  arr.append(makeToolSchema(QStringLiteral("stop_acquisition"),
                            QStringLiteral("停止周期采集（界面确认后执行）"),
                            QJsonObject(), QJsonArray()));

  QJsonObject loadProps;
  loadProps.insert(QStringLiteral("id"), propType(QStringLiteral("string"), QStringLiteral("设备档案 ID")));
  arr.append(makeToolSchema(QStringLiteral("load_device_profile"),
                            QStringLiteral("加载已保存的设备档案（界面确认后执行）"),
                            loadProps, QJsonArray{QStringLiteral("id")}));

  arr.append(makeToolSchema(QStringLiteral("get_serial_session_state"),
                            QStringLiteral("只读：获取串口 232/485 透传连接状态、波特率、收发字节统计与最近收发十六进制摘要（用于分析报文）"),
                            QJsonObject(), QJsonArray()));
  arr.append(makeToolSchema(QStringLiteral("open_serial_session"),
                            QStringLiteral("打开当前串口参数的透传连接（改变连接状态，界面确认后执行）"),
                            QJsonObject(), QJsonArray()));
  arr.append(makeToolSchema(QStringLiteral("close_serial_session"),
                            QStringLiteral("关闭当前串口透传连接（界面确认后执行）"),
                            QJsonObject(), QJsonArray()));
  QJsonObject sendProps;
  sendProps.insert(QStringLiteral("hex"), propType(QStringLiteral("string"), QStringLiteral("要发送的十六进制字节串，如 01 03 00 00 00 01（或按当前输入模式）")));
  sendProps.insert(QStringLiteral("bare"), propType(QStringLiteral("boolean"), QStringLiteral("true 表示不附加帧头帧尾和校验，直接发送原始字节（默认 false）")));
  arr.append(makeToolSchema(QStringLiteral("send_serial_hex"),
                            QStringLiteral("向当前打开的串口发送测试数据（写物理链路，必须在界面确认卡允许后才执行）"),
                            sendProps, QJsonArray{QStringLiteral("hex")}));
  QJsonObject ruleProps;
  ruleProps.insert(QStringLiteral("matchHex"), propType(QStringLiteral("string"), QStringLiteral("触发应答的匹配帧 hex")));
  ruleProps.insert(QStringLiteral("replyHex"), propType(QStringLiteral("string"), QStringLiteral("自动回复的帧 hex")));
  ruleProps.insert(QStringLiteral("matchType"), propType(QStringLiteral("string"), QStringLiteral("匹配方式：prefix / contains / exact")));
  ruleProps.insert(QStringLiteral("delayMs"), propType(QStringLiteral("integer"), QStringLiteral("应答延时毫秒 0–5000")));
  ruleProps.insert(QStringLiteral("appendCrc16"), propType(QStringLiteral("boolean"), QStringLiteral("是否在回复末尾自动追加 CRC16-Modbus")));
  arr.append(makeToolSchema(QStringLiteral("add_auto_reply_rule"),
                            QStringLiteral("添加一条串口自动应答规则（改变串口行为，界面确认后生效）"),
                            ruleProps, QJsonArray{QStringLiteral("matchHex"), QStringLiteral("replyHex")}));

  return arr;
}

void AgentController::sendUserMessage(const QString& text)
{
  const QString t = text.trimmed();
  if (t.isEmpty() || m_turnActive)
    return;

  m_turnActive = true;
  m_rounds = 0;
  m_awaitingToolIds.clear();

  QVariantMap um;
  um.insert(QStringLiteral("kind"), QStringLiteral("user"));
  um.insert(QStringLiteral("text"), t);
  appendChatItem(um);

  QJsonObject umMsg;
  umMsg.insert(QStringLiteral("role"), QStringLiteral("user"));
  umMsg.insert(QStringLiteral("content"), t);
  m_messages.append(umMsg);

  refreshSystemPrompt();
  startNextLlmRequest();
}

void AgentController::refreshSystemPrompt()
{
  QString sys = QStringLiteral(
    "你是 Serial Agent 的 AI 设备接入助手。Serial Agent 是一款完全开源（GPLv3）的遥测与采集软件，"
    "目标是帮用户接入设备并采集数据（不是先手工建项目）。\n"
    "【当前能力范围】当前内置 Modbus RTU 与 Modbus TCP 的只读采集（功能码 1、2、3、4），后续 S7、三菱等按开源路线扩展。"
    "本阶段不提供写寄存器工具。\n"
    "【建议流程】\n"
    "1. 先弄清物理接口（USB 串口/RS-232/RS-485 串口名与波特率校验，或 Modbus TCP 的 IP/端口）和 Modbus 站号 unitId。"
    "若不确定串口名，先调用只读工具 list_serial_ports 查看真实存在的串口列表，不要编造串口名。\n"
    "2. 调用 set_transport_params 设置连接参数（界面会弹确认卡，用户批准后才生效）。\n"
    "3. 根据用户的设备说明、寄存器表或手册片段调用 apply_point_list 设置点位（功能码、地址、数据类型、缩放 scale、偏移 offset、单位 unit）。不要臆造用户未提供且无依据的地址。\n"
    "4. 调用 run_modbus_probe 做只读试采（确认后执行），结合返回的原始十六进制字节 txHex/rxHex 与数值结果向用户解释每个字节含义与换算关系；若超时/CRC失败/异常码，给出排查建议（波特率、站号、接线、A/B 线对调等）。\n"
    "5. 试采数据正确并经用户同意后，调用 start_acquisition 开启周期采集。若用户在工具确认卡上拒绝，尊重其决定（不要反复发起同一请求），询问用户想如何调整。\n"
    "【当前状态】%1");

  QJsonObject sysMsg;
  sysMsg.insert(QStringLiteral("role"), QStringLiteral("system"));
  sysMsg.insert(QStringLiteral("content"), sys.arg(WizardController::instance().summaryForLlm()));

  if (m_messages.isEmpty()) {
    m_messages.prepend(sysMsg);
  } else if (m_messages.at(0).toObject().value(QStringLiteral("role")).toString() == QLatin1String("system")) {
    m_messages[0] = sysMsg;
  } else {
    m_messages.prepend(sysMsg);
  }
}

void AgentController::startNextLlmRequest()
{
  if (!m_turnActive)
    return;

  if (m_rounds >= 6) {
    QVariantMap em;
    em.insert(QStringLiteral("kind"), QStringLiteral("error"));
    em.insert(QStringLiteral("text"), QStringLiteral("工具调用轮次已达上限（6 轮），已自动停止本轮循环。请直接发送下一条指令继续。"));
    appendChatItem(em);
    recordAudit(QStringLiteral("loop"), QStringLiteral("stopped"), QStringLiteral("达到最大轮次 6"));
    finishTurn();
    return;
  }

  QString key = m_cachedKey;
  if (key.isEmpty())
    key = KeyStore::loadKey();
  if (key.isEmpty()) {
    QVariantMap em;
    em.insert(QStringLiteral("kind"), QStringLiteral("error"));
    em.insert(QStringLiteral("text"), QStringLiteral("尚未配置 DeepSeek API Key。可点击上方「设置 Key」填入；或切换到「参数表单」页签使用不依赖 AI 的完整向导。"));
    appendChatItem(em);
    finishTurn();
    return;
  }

  ++m_rounds;
  refreshSystemPrompt();

  if (!m_busy) {
    m_busy = true;
    Q_EMIT busyChanged();
  }

  m_client.chatCompletion(baseUrl(), key, model(), m_messages, toolSchemas());
}

void AgentController::onTurnFinished(const QJsonObject& assistantMsg)
{
  if (!m_turnActive)
    return;

  m_streamingText.clear();
  Q_EMIT streamingTextChanged();

  const QString content = assistantMsg.value(QStringLiteral("content")).toString();
  if (!content.trimmed().isEmpty()) {
    QVariantMap am;
    am.insert(QStringLiteral("kind"), QStringLiteral("assistant"));
    am.insert(QStringLiteral("text"), content);
    appendChatItem(am);
  }

  m_messages.append(assistantMsg);

  const QJsonArray tcs = assistantMsg.value(QStringLiteral("tool_calls")).toArray();
  if (tcs.isEmpty()) {
    finishTurn();
    return;
  }

  m_awaitingToolIds.clear();
  for (const auto& v : tcs) {
    const auto o = v.toObject();
    const QString id = o.value(QStringLiteral("id")).toString();
    const auto fn = o.value(QStringLiteral("function")).toObject();
    const QString name = fn.value(QStringLiteral("name")).toString();
    if (!id.isEmpty() && !m_awaitingToolIds.contains(id))
      m_awaitingToolIds.append(id);
  }

  // Process calls in order; only confirmations pause until user responds
  for (const auto& v : tcs) {
    const auto o = v.toObject();
    const QString id = o.value(QStringLiteral("id")).toString();
    const auto fn = o.value(QStringLiteral("function")).toObject();
    const QString name = fn.value(QStringLiteral("name")).toString();
    const QString rawArgs = fn.value(QStringLiteral("arguments")).toString();

    QJsonObject args;
    if (!rawArgs.trimmed().isEmpty()) {
      const QJsonDocument d = QJsonDocument::fromJson(rawArgs.toUtf8());
      if (d.isObject())
        args = d.object();
    }

    if (WizardController::isMutatingWizardTool(name)) {
      QVariantMap pending;
      pending.insert(QStringLiteral("name"), name);
      pending.insert(QStringLiteral("args"), args.toVariantMap());

      if (m_pendingConfirm.isEmpty() && m_busy) {
        m_busy = false;
        Q_EMIT busyChanged();
      }
      m_pendingConfirm.insert(id, pending);

      QVariantMap cm;
      cm.insert(QStringLiteral("kind"), QStringLiteral("confirm"));
      cm.insert(QStringLiteral("toolCallId"), id);
      cm.insert(QStringLiteral("toolName"), name);
      cm.insert(QStringLiteral("text"), confirmSummaryFor(name, args));
      cm.insert(QStringLiteral("status"), QStringLiteral("pending"));
      appendChatItem(cm);
      recordAudit(name, QStringLiteral("pending"), compactJson(args).left(200));
    } else {
      // Read-only tool: execute immediately
      runApprovedToolAndAppendResult(id, name, args, true);
    }
  }

  Q_EMIT waitingConfirmationChanged();

  // Continue loop only when every tool call has a result and no confirmation cards are pending
  if (m_pendingConfirm.isEmpty() && m_awaitingToolIds.isEmpty() && m_turnActive)
    startNextLlmRequest();
}

void AgentController::runApprovedToolAndAppendResult(const QString& id, const QString& name, const QJsonObject& args, bool userApproved)
{
  QVariantMap resultMap;
  if (userApproved) {
    resultMap = WizardController::instance().callWizardTool(name, args.toVariantMap(), true);
    m_busy = true;
    Q_EMIT busyChanged();
  } else {
    resultMap.insert(QStringLiteral("ok"), false);
    resultMap.insert(QStringLiteral("rejected"), true);
    resultMap.insert(QStringLiteral("error"), QStringLiteral("用户在确认卡上拒绝了该操作"));
  }

  QJsonObject toolMsg;
  toolMsg.insert(QStringLiteral("role"), QStringLiteral("tool"));
  toolMsg.insert(QStringLiteral("tool_call_id"), id);
  toolMsg.insert(QStringLiteral("content"), compactJson(QJsonObject::fromVariantMap(resultMap)));
  m_messages.append(toolMsg);

  m_awaitingToolIds.removeAll(id);

  QVariantMap tm;
  tm.insert(QStringLiteral("kind"), QStringLiteral("tool"));
  QString brief = resultMap.value(QStringLiteral("summary")).toString();
  if (brief.isEmpty()) brief = resultMap.value(QStringLiteral("status")).toString();
  if (brief.isEmpty()) brief = resultMap.value(QStringLiteral("error")).toString();
  if (brief.isEmpty()) brief = QStringLiteral("完成");
  tm.insert(QStringLiteral("text"), QStringLiteral("工具 %1 → %2").arg(name, brief.left(220)));
  appendChatItem(tm);

  recordAudit(name, userApproved ? QStringLiteral("executed") : QStringLiteral("rejected"), brief.left(160));
}

void AgentController::respondConfirmation(const QString& toolCallId, bool approved)
{
  if (!m_pendingConfirm.contains(toolCallId))
    return;

  const auto info = m_pendingConfirm.take(toolCallId);
  const QString name = info.value(QStringLiteral("name")).toString();
  const QJsonObject args = QJsonObject::fromVariantMap(info.value(QStringLiteral("args")).toMap());

  // Update card status in chatItems
  for (int i = 0; i < m_chatItems.size(); ++i) {
    QVariantMap m = m_chatItems.at(i).toMap();
    if (m.value(QStringLiteral("toolCallId")).toString() == toolCallId) {
      m.insert(QStringLiteral("status"), approved ? QStringLiteral("approved") : QStringLiteral("rejected"));
      m_chatItems[i] = m;
    }
  }
  Q_EMIT chatItemsChanged();
  Q_EMIT waitingConfirmationChanged();

  runApprovedToolAndAppendResult(toolCallId, name, args, approved);

  // Resume LLM loop once every tool call of this turn has a result
  if (m_pendingConfirm.isEmpty() && m_awaitingToolIds.isEmpty() && m_turnActive) {
    startNextLlmRequest();
  }
}

void AgentController::onRequestFailed(const QString& err)
{
  if (!m_turnActive)
    return;

  m_streamingText.clear();
  Q_EMIT streamingTextChanged();

  QVariantMap em;
  em.insert(QStringLiteral("kind"), QStringLiteral("error"));
  em.insert(QStringLiteral("text"), QStringLiteral("模型请求失败：%1").arg(err));
  appendChatItem(em);
  finishTurn();
}

void AgentController::stopTurn()
{
  m_client.abortRequest();
  if (!m_pendingConfirm.isEmpty()) {
    for (auto it = m_pendingConfirm.begin(); it != m_pendingConfirm.end(); ++it) {
      for (int i = 0; i < m_chatItems.size(); ++i) {
        QVariantMap m = m_chatItems.at(i).toMap();
        if (m.value(QStringLiteral("toolCallId")).toString() == it.key())
          m.insert(QStringLiteral("status"), QStringLiteral("rejected"));
        m_chatItems[i] = m;
      }
    }
    m_pendingConfirm.clear();
    Q_EMIT chatItemsChanged();
    Q_EMIT waitingConfirmationChanged();
  }
  finishTurn();
}

void AgentController::finishTurn()
{
  m_turnActive = false;
  m_streamingText.clear();
  if (m_busy) {
    m_busy = false;
    Q_EMIT busyChanged();
  }
  Q_EMIT streamingTextChanged();
}

bool AgentController::setApiKey(const QString& key)
{
  QString err;
  const bool ok = KeyStore::saveKey(key, &err);
  if (ok) {
    m_cachedKey = key.trimmed();
    m_hasApiKey = !m_cachedKey.isEmpty();
    m_keyLoadInFlight.store(false);
    Q_EMIT apiKeyChanged();
  }
  return ok;
}

void AgentController::clearApiKey()
{
  KeyStore::clearKey();
  m_cachedKey.clear();
  m_hasApiKey = false;
  m_keyLoadInFlight.store(false);
  Q_EMIT apiKeyChanged();
}

void AgentController::clearChat()
{
  stopTurn();
  m_messages = QJsonArray();
  m_chatItems.clear();
  m_awaitingToolIds.clear();
  Q_EMIT chatItemsChanged();
}

QString AgentController::confirmSummaryFor(const QString& name, const QJsonObject& args) const
{
  if (name == QLatin1String("set_transport_params")) {
    QStringList parts;
    if (args.contains(QStringLiteral("port"))) parts << QStringLiteral("串口=%1").arg(args.value(QStringLiteral("port")).toString());
    if (args.contains(QStringLiteral("baudRate"))) parts << QStringLiteral("波特率=%1").arg(args.value(QStringLiteral("baudRate")).toInt());
    if (args.contains(QStringLiteral("unitId"))) parts << QStringLiteral("站号=%1").arg(args.value(QStringLiteral("unitId")).toInt());
    if (args.contains(QStringLiteral("protocol"))) parts << QStringLiteral("协议=%1").arg(args.value(QStringLiteral("protocol")).toString());
    if (args.contains(QStringLiteral("host"))) parts << QStringLiteral("主机=%1").arg(args.value(QStringLiteral("host")).toString());
    return QStringLiteral("AI 请求修改连接/协议参数：%1").arg(parts.isEmpty() ? compactJson(args) : parts.join(QStringLiteral("，")));
  }
  if (name == QLatin1String("run_modbus_probe"))
    return QStringLiteral("AI 请求按当前点位执行一次 Modbus 只读试采（不修改任何设备数据）。");
  if (name == QLatin1String("apply_point_list"))
    return QStringLiteral("AI 请求替换点位表（共 %1 个点位）：%2")
      .arg(args.value(QStringLiteral("points")).toArray().size())
      .arg(QString::fromUtf8(QJsonDocument(args.value(QStringLiteral("points")).toArray()).toJson(QJsonDocument::Compact)).left(180));
  if (name == QLatin1String("start_acquisition"))
    return QStringLiteral("AI 请求开始周期采集当前点位。是否允许？");
  if (name == QLatin1String("stop_acquisition"))
    return QStringLiteral("AI 请求停止当前周期采集。是否允许？");
  if (name == QLatin1String("open_serial_session"))
    return QStringLiteral("AI 请求打开当前串口透传连接（%1 @ %2）。是否允许？").arg(WizardController::instance().port()).arg(WizardController::instance().baudRate());
  if (name == QLatin1String("close_serial_session"))
    return QStringLiteral("AI 请求关闭当前串口透传连接。是否允许？");
  if (name == QLatin1String("send_serial_hex"))
    return QStringLiteral("AI 请求向串口发送测试数据：%1（bare=%2）。写串口可能影响下位机，是否允许？")
      .arg(args.value(QStringLiteral("hex")).toString().left(120)).arg(args.value(QStringLiteral("bare")).toBool(false) ? "true" : "false");
  if (name == QLatin1String("add_auto_reply_rule"))
    return QStringLiteral("AI 请求添加串口自动应答规则：收到 %1 时回复 %2（延时 %3ms）。是否允许？")
      .arg(args.value(QStringLiteral("matchHex")).toString()).arg(args.value(QStringLiteral("replyHex")).toString()).arg(args.value(QStringLiteral("delayMs")).toInt());
  return QStringLiteral("AI 请求执行 %1：%2").arg(name, compactJson(args).left(180));
}

void AgentController::appendChatItem(const QVariantMap& item)
{
  m_chatItems.append(item);
  Q_EMIT chatItemsChanged();
}

void AgentController::recordAudit(const QString& tool, const QString& decision, const QString& detail)
{
  QVariantMap row;
  row.insert(QStringLiteral("time"), QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")));
  row.insert(QStringLiteral("tool"), tool);
  row.insert(QStringLiteral("decision"), decision);
  row.insert(QStringLiteral("detail"), detail);
  m_auditLog.prepend(row);
  while (m_auditLog.size() > 200)
    m_auditLog.removeLast();
  Q_EMIT auditLogChanged();
}

} // namespace Sa
