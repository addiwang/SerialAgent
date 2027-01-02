/*
 * SerialAgent — Acquisition wizard & session controller (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "WizardController.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSerialPortInfo>
#include <QStandardPaths>
#include <QThread>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSerialPort>
#include <QUrl>
#include <QUuid>
#include <QTimer>

#include "ModbusSession.h"
#include "ModbusPoller.h"
#include "GearLibrary.h"
#include "GearSession.h"
#include "SerialRawSession.h"
#include "SerialFrameCodec.h"

namespace Sa {

namespace {

struct ProbeBundle {
  bool ok = false;
  QString status;
  QVariantList rows;
  QString txHex;
  QString rxHex;
  QString logText;
  QVariantMap trace;
};

QVariantMap pointRow(const QString& name, const QString& unit, const QString& value, const QString& raw, const QString& status, int address = -1)
{
  QVariantMap m;
  m.insert(QStringLiteral("name"), name);
  m.insert(QStringLiteral("unit"), unit);
  m.insert(QStringLiteral("value"), value);
  m.insert(QStringLiteral("raw"), raw);
  m.insert(QStringLiteral("status"), status);
  if (address >= 0)
    m.insert(QStringLiteral("address"), address);
  return m;
}

QVariantList gearSamplesToRows(const QList<GearPointSample>& samples, QVariantMap& valuesMap)
{
  QVariantList rows;
  for (const auto& smp : samples) {
    QVariantMap m = pointRow(smp.tag, smp.unit, smp.value.toString(),
                             smp.isNumeric ? QString::number(smp.numeric, 'g', 10) : QString(),
                             QStringLiteral("正常"));
    rows.append(m);
    valuesMap.insert(smp.tag, smp.isNumeric ? QVariant(smp.numeric) : QVariant());
  }
  return rows;
}

QVariantList samplesToSignalList(const QList<GearPointSample>& samples)
{
  QVariantList out;
  for (const auto& smp : samples) {
    QVariantMap m;
    m.insert(QStringLiteral("tag"), smp.tag);
    m.insert(QStringLiteral("unit"), smp.unit);
    m.insert(QStringLiteral("valueText"), smp.value.toString());
    m.insert(QStringLiteral("isNumeric"), smp.isNumeric);
    m.insert(QStringLiteral("numeric"), smp.numeric);
    out.append(m);
  }
  return out;
}

ProbeBundle runModbusProbeWorker(const DeviceProfile& prof)
{
  ProbeBundle b;
  ModbusSession session;
  QString openErr;
  if (!session.open(prof, &openErr, 1800)) {
    b.status = QStringLiteral("连接失败：%1").arg(openErr);
    b.logText = QStringLiteral("[连接失败] %1\n").arg(openErr);
    return b;
  }
  const int timeoutMs = qBound(250, prof.pollIntervalMs * 2, 1500);
  const auto cycle = runModbusGroupedCycle(session, prof, timeoutMs);
  session.close();

  b.txHex = cycle.lastTxHex;
  b.rxHex = cycle.lastRxHex;
  b.logText = cycle.logText;
  b.rows = cycle.rows;
  b.ok = cycle.okCount > 0;
  if (cycle.okCount == cycle.totalCount)
    b.status = QStringLiteral("试采成功：%1 个点位读取正常").arg(cycle.okCount);
  else if (b.ok)
    b.status = QStringLiteral("部分点位成功（%1/%2）").arg(cycle.okCount).arg(cycle.totalCount);
  else {
    QStringList errs;
    for (const auto& v : cycle.rows) {
      const auto m = v.toMap();
      if (m.value(QStringLiteral("status")).toString() != QLatin1String("正常"))
        errs.append(QStringLiteral("%1: %2").arg(m.value(QStringLiteral("name")).toString(), m.value(QStringLiteral("status")).toString()));
    }
    b.status = errs.isEmpty() ? QStringLiteral("试采失败") : errs.join(QStringLiteral("；"));
  }
  return b;
}

ProbeBundle runGearProbeWorker(const DeviceProfile& prof)
{
  ProbeBundle b;
  GearSession gs;
  const bool openHw = (prof.transport == QLatin1String("serial")) ? !prof.port.trimmed().isEmpty() : true;
  QString err;
  if (!gs.openGear(prof, openHw, &err)) {
    b.status = err;
    b.logText = QStringLiteral("[Gear 加载失败] %1\n").arg(err);
    return b;
  }

  const QString gearTitle = gs.meta().value(QStringLiteral("name")).toString();
  QElapsedTimer timer;
  timer.start();

  QByteArray lastRx;
  QByteArray lastTx;
  QList<GearPointSample> lastSamples;
  double lastMs = 0.0;

  if (openHw) {
    while (timer.elapsed() < 1800) {
      QByteArray rx;
      if (gs.drainChannel(60, 12, rx)) {
        lastRx = rx;
        const GearCallOutput out = gs.feedBytes(rx);
        lastMs = out.elapsedMs;
        if (out.ok) {
          if (!out.outBytes.isEmpty()) {
            lastTx = out.outBytes;
            gs.writeChannel(out.outBytes);
          }
          if (!out.json.isEmpty())
            lastSamples = GearSession::parsePointsFromJson(out.json);
          b.logText += QStringLiteral("RX %1 | TX(回写) %2\n").arg(bytesToHex(reinterpret_cast<const uint8_t*>(rx.constData()), qMin(rx.size(), 120)),
                                                               bytesToHex(reinterpret_cast<const uint8_t*>(out.outBytes.constData()), qMin(out.outBytes.size(), 120)));
          if (!lastSamples.isEmpty())
            b.logText += QStringLiteral("Gear 解析：%1\n").arg(out.json.left(300));
        } else {
          b.logText += QStringLiteral("[Gear 沙箱异常] %1\n").arg(out.error);
        }
      }
    }
  } else {
    // Timer-only probe without hardware: give poll_output one chance.
    const GearCallOutput pol = gs.pollTick(QDateTime::currentMSecsSinceEpoch());
    lastMs = pol.elapsedMs;
    if (pol.ok && !pol.json.isEmpty())
      lastSamples = GearSession::parsePointsFromJson(pol.json);
  }
  gs.unload();

  QVariantMap valuesMap;
  b.rows = gearSamplesToRows(lastSamples, valuesMap);
  b.txHex = bytesToHex(reinterpret_cast<const uint8_t*>(lastTx.constData()), lastTx.size());
  b.rxHex = bytesToHex(reinterpret_cast<const uint8_t*>(lastRx.constData()), qMin(lastRx.size(), 120));
  b.trace.insert(QStringLiteral("inHex"), b.rxHex);
  b.trace.insert(QStringLiteral("outHex"), b.txHex);
  b.trace.insert(QStringLiteral("resText"), lastSamples.isEmpty() ? QStringLiteral("（本次无 JSON 点位输出）") : QStringLiteral("解析到 %1 个点位").arg(lastSamples.size()));
  b.trace.insert(QStringLiteral("elapsedMs"), QString::number(lastMs, 'f', 2));
  b.trace.insert(QStringLiteral("gearName"), gearTitle);

  b.ok = true;
  if (!openHw)
    b.status = QStringLiteral("Gear 已加载（未接硬件）：可离线回放或在周期采集的定时 poll 中运行");
  else if (!b.rows.isEmpty())
    b.status = QStringLiteral("Gear 试采成功：解析到 %1 个点位").arg(b.rows.size());
  else
    b.status = QStringLiteral("Gear 已连接运行，暂未匹配到有效帧（可看「原始报文」核对）");
  return b;
}

ProbeBundle runRawSerialListenWorker(const DeviceProfile& prof)
{
  ProbeBundle b;
  QSerialPort port;
  port.setPortName(prof.port);
  port.setBaudRate(prof.baudRate);
  port.setDataBits(static_cast<QSerialPort::DataBits>(prof.dataBits));
  if (prof.parity == QLatin1String("Even")) port.setParity(QSerialPort::EvenParity);
  else if (prof.parity == QLatin1String("Odd")) port.setParity(QSerialPort::OddParity);
  else port.setParity(QSerialPort::NoParity);
  port.setStopBits(prof.stopBits == 2 ? QSerialPort::TwoStop : QSerialPort::OneStop);
  if (!port.open(QIODevice::ReadOnly)) {
    b.status = QStringLiteral("串口打开失败：%1").arg(port.errorString());
    b.logText = QStringLiteral("[串口试听打开失败] %1\n").arg(port.errorString());
    return b;
  }
  QByteArray all;
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < 1200) {
    if (port.waitForReadyRead(60)) {
      QByteArray part = port.readAll();
      if (!part.isEmpty()) {
        all.append(part);
        b.logText += QStringLiteral("[RX %1] %2\n").arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")), bytesToHexSpaced(part));
      }
    }
  }
  port.close();
  b.rxHex = bytesToHex(reinterpret_cast<const uint8_t*>(all.constData()), qMin(all.size(), 300));
  b.ok = true;
  b.status = all.isEmpty() ? QStringLiteral("串口试听 1.2s 未收到数据（可打开透传持续监听或检查接线/波特率）")
                           : QStringLiteral("串口试听完成：收到 %1 字节（已输出到原始报文）").arg(all.size());
  return b;
}

QByteArray encodePayloadForMode(const QString& input, const QString& mode, const QString& encoding, QString* err)
{
  if (mode == QLatin1String("text"))
    return encodeTextWithEscapes(input, encoding, err);
  QByteArray bytes;
  if (!parseHexInput(input, bytes, err))
    return {};
  return bytes;
}

} // namespace

WizardController& WizardController::instance()
{
  static WizardController s_instance;
  return s_instance;
}

WizardController::WizardController(QObject* parent)
  : QObject(parent)
{
  m_profile = DeviceProfileStore::builtinTemplates().value(0);
  m_profile.id.clear();
  m_profile.port.clear();

  m_statusText = QStringLiteral("就绪：请先在「参数表单」选择串口与协议参数，或直接点「只读试采」验证");

  connect(this, &WizardController::internalPollRows, this,
          [this](const QVariantList& rows, const QVariantList& values, int okCount, int totalCount) {
            pushRowsToHistory(rows, values);
            m_statusText = QStringLiteral("采集中：%1/%2 点位正常 · 周期 %3 ms").arg(okCount).arg(totalCount).arg(m_profile.pollIntervalMs);
            Q_EMIT pointRowsChanged();
            Q_EMIT statusChanged();
          }, Qt::QueuedConnection);

  connect(this, &WizardController::internalProbeDone, this,
          [this](bool ok, const QString& status, const QVariantList& rows, const QString& txHex, const QString& rxHex) {
            m_busy = false;
            m_statusText = status;
            m_pointRows = rows;
            m_lastTxHex = txHex;
            m_lastRxHex = rxHex;
            if (m_histories.size() != static_cast<size_t>(m_profile.points.size()))
              m_histories.assign(m_profile.points.size(), {});
            Q_EMIT busyChanged();
            Q_EMIT statusChanged();
            Q_EMIT pointRowsChanged();
            Q_EMIT lastRawChanged();
            Q_EMIT probeCompleted(ok, status);
          }, Qt::QueuedConnection);

  m_serialFlushTimer = new QTimer(this);
  m_serialFlushTimer->setSingleShot(true);
  m_serialFlushTimer->setInterval(30);
  connect(m_serialFlushTimer, &QTimer::timeout, this, [this]() { flushSerialConsoleLines(); });
  m_serialStats = QVariantMap{{QStringLiteral("rxBytes"), 0}, {QStringLiteral("txBytes"), 0},
                              {QStringLiteral("rxFrames"), 0}, {QStringLiteral("txFrames"), 0},
                              {QStringLiteral("rts"), false}, {QStringLiteral("dtr"), false},
                              {QStringLiteral("cts"), false}, {QStringLiteral("dsr"), false},
                              {QStringLiteral("dcd"), false}, {QStringLiteral("ri"), false},
                              {QStringLiteral("timerActive"), false}, {QStringLiteral("timerSentTotal"), 0},
                              {QStringLiteral("batchActive"), false}, {QStringLiteral("batchSentTotal"), 0}};

  connect(this, &WizardController::internalSerialOpened, this,
          [this](bool ok, const QString& msg) {
            m_serialConnected = ok;
            m_statusText = msg;
            Q_EMIT serialStateChanged();
            Q_EMIT statusChanged();
            if (!ok) {
              if (m_serialSession) { m_serialSession->stop(); m_serialSession.reset(); }
            }
          }, Qt::QueuedConnection);

  connect(this, &WizardController::internalSerialClosed, this,
          [this](const QString& msg) {
            m_serialConnected = false;
            m_statusText = msg;
            flushSerialConsoleLines();
            Q_EMIT serialStateChanged();
            Q_EMIT statusChanged();
          }, Qt::QueuedConnection);

  connect(this, &WizardController::internalSerialRx, this,
          [this](const QByteArray& f) { handleSerialFrameRecord(f, false, QString()); }, Qt::QueuedConnection);

  connect(this, &WizardController::internalSerialTx, this,
          [this](const QByteArray& b, const QString& tag) { handleSerialFrameRecord(b, true, tag); }, Qt::QueuedConnection);

  connect(this, &WizardController::internalSerialStats, this,
          [this](const QVariantMap& s) {
            m_serialStats = s;
            Q_EMIT serialStatsChanged();
            if (m_serialSession) {
              const QVariantList rs = m_serialSession->ruleStats();
              bool anyChanged = false;
              QVariantList updated = m_profile.autoReplyRules;
              for (int i = 0; i < rs.size() && i < updated.size(); ++i) {
                QVariantMap rm = updated.at(i).toMap();
                const int h = rs.at(i).toMap().value(QStringLiteral("hits")).toInt();
                if (rm.value(QStringLiteral("hitCount")).toInt() != h) {
                  rm.insert(QStringLiteral("hitCount"), h);
                  updated[i] = rm;
                  anyChanged = true;
                }
              }
              if (anyChanged) {
                m_profile.autoReplyRules = updated;
                Q_EMIT autoReplyRulesChanged();
              }
            }
          }, Qt::QueuedConnection);

  connect(this, &WizardController::internalAcquireEnded, this,
          [this](const QString& status) {
            if (m_acquiring) {
              m_acquiring = false;
              Q_EMIT acquiringChanged();
            }
            closeCsvLog();
            m_statusText = status;
            Q_EMIT statusChanged();
          }, Qt::QueuedConnection);

  connect(this, &WizardController::internalGearUpdate, this,
          [this](bool hasSamples, const QVariantList& samples, const QVariantMap& trace, const QString& status) {
            if (m_busy && !m_acquiring) {
              m_busy = false;
              Q_EMIT busyChanged();
            }
            if (hasSamples) {
              for (const auto& v : samples) {
                const QVariantMap m = v.toMap();
                const QString tag = m.value(QStringLiteral("tag")).toString();
                if (!m_gearTagOrder.contains(tag)) {
                  if (m_gearTagOrder.size() >= 1000)
                    continue;
                  m_gearTagOrder.append(tag);
                }
                m_gearSampleByTag.insert(tag, pointRow(tag, m.value(QStringLiteral("unit")).toString(),
                                                      m.value(QStringLiteral("valueText")).toString(),
                                                      m.value(QStringLiteral("numeric")).toString(), QStringLiteral("正常")));
                m_gearValuesByTag.insert(tag, m.value(QStringLiteral("isNumeric")).toBool()
                                                 ? QVariant(m.value(QStringLiteral("numeric"))) : QVariant());
              }
              QVariantList rows;
              QVariantList values;
              const int cap = qMin(m_gearTagOrder.size(), 256);
              for (int i = 0; i < m_gearTagOrder.size() && i < 1000; ++i)
                rows.append(m_gearSampleByTag.value(m_gearTagOrder.at(i)));
              for (int i = 0; i < cap; ++i)
                values.append(m_gearValuesByTag.value(m_gearTagOrder.at(i)));
              pushRowsToHistory(rows.mid(0, cap), values);
              m_pointRows = rows;
              Q_EMIT pointRowsChanged();
            }
            if (!trace.isEmpty()) {
              m_lastGearTrace = trace;
              Q_EMIT gearTraceChanged();
            }
            if (!status.isEmpty()) {
              m_statusText = status;
              Q_EMIT statusChanged();
            }
          }, Qt::QueuedConnection);

  if (qApp) {
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
      stopAcquisition();
    });
  }

  refreshProfilesList();
  refreshGearLibrary();
}

WizardController::~WizardController()
{
  teardownSerialSession();
  m_acqStop.store(true);
  if (m_acqThread.joinable())
    m_acqThread.join();
  closeCsvLog();
}

QString WizardController::stageLabel() const
{
  switch (m_stage) {
    case 0: return QStringLiteral("① 物理接口");
    case 1: return QStringLiteral("② 链路参数");
    case 2: return QStringLiteral("③ 协议与点位");
    case 3: return QStringLiteral("④ 只读试采验证");
    default: return QStringLiteral("⑤ 确认并采集");
  }
}

void WizardController::nextStage()
{
  if (m_stage < 4) {
    ++m_stage;
    Q_EMIT stageChanged();
  }
}

void WizardController::prevStage()
{
  if (m_stage > 0) {
    --m_stage;
    Q_EMIT stageChanged();
  }
}

QStringList WizardController::availableSerialPorts() const
{
  QStringList out;
  const auto ports = QSerialPortInfo::availablePorts();
  for (const auto& p : ports)
    out.append(p.portName());
  out.sort();
  return out;
}

void WizardController::setTransportType(int t)
{
  if (m_acquiring) return;
  m_profile.transport = (t == 1) ? QStringLiteral("tcp") : QStringLiteral("serial");
  if (t == 1) {
    if (m_profile.protocol != QLatin1String("modbus-tcp"))
      m_profile.protocol = QStringLiteral("modbus-tcp");
  } else if (m_profile.protocol != QLatin1String("serial-232")
             && m_profile.protocol != QLatin1String("serial-485")
             && m_profile.protocol != QLatin1String("modbus-rtu")) {
    m_profile.protocol = QStringLiteral("modbus-rtu");
  }
  emitAllProfileSignals();
}

void WizardController::setPort(const QString& v) { if (!m_acquiring) { m_profile.port = v; Q_EMIT profileChanged(); } }
void WizardController::setBaudRate(int v) { if (!m_acquiring && v > 0) { m_profile.baudRate = v; Q_EMIT profileChanged(); } }
void WizardController::setDataBits(int v) { if (!m_acquiring && (v == 7 || v == 8)) { m_profile.dataBits = v; Q_EMIT profileChanged(); } }
void WizardController::setParity(const QString& v) { if (!m_acquiring) { m_profile.parity = v; Q_EMIT profileChanged(); } }
void WizardController::setStopBits(int v) { if (!m_acquiring && (v == 1 || v == 2)) { m_profile.stopBits = v; Q_EMIT profileChanged(); } }
void WizardController::setRs485HalfDuplex(bool v) { if (!m_acquiring) { m_profile.rs485HalfDuplex = v; Q_EMIT profileChanged(); } }
void WizardController::setHost(const QString& v) { if (!m_acquiring) { m_profile.host = v; Q_EMIT profileChanged(); } }
void WizardController::setTcpPort(int v) { if (!m_acquiring && v > 0 && v <= 65535) { m_profile.tcpPort = v; Q_EMIT profileChanged(); } }
void WizardController::setProtocol(const QString& v)
{
  if (m_acquiring)
    return;
  if (v != QLatin1String("modbus-rtu") && v != QLatin1String("modbus-tcp") && v != QLatin1String("gear")
      && v != QLatin1String("serial-232") && v != QLatin1String("serial-485"))
    return;
  if (m_profile.protocol != v && m_serialSession)
    closeSerialPort();
  if (m_profile.protocol != v && (v == QLatin1String("serial-232") || v == QLatin1String("serial-485"))) {
    m_profile.transport = QStringLiteral("serial");
    m_profile.rs485HalfDuplex = (v == QLatin1String("serial-485"));
    m_profile.flowControl = QStringLiteral("none");
    m_profile.rawConfig.insert(QStringLiteral("echoFilterEnabled"), v == QLatin1String("serial-485"));
  } else if (m_profile.protocol != v && v == QLatin1String("modbus-tcp")) {
    m_profile.transport = QStringLiteral("tcp");
  } else if (m_profile.protocol != v && v == QLatin1String("modbus-rtu")) {
    m_profile.transport = QStringLiteral("serial");
  }
  if (m_profile.protocol != v) {
    m_profile.protocol = v;
    if (v != QLatin1String("gear"))
      clearGearRows();
  }
  if (v == QLatin1String("gear") && m_profile.gearId.isEmpty()) {
    const auto all = GearLibrary::listAll();
    if (!all.isEmpty()) {
      const QVariantMap first = all.first().toMap();
      m_profile.gearId = first.value(QStringLiteral("storageId")).toString();
      m_profile.gearVersionCode = first.value(QStringLiteral("versionCode")).toInt();
    }
  }
  Q_EMIT profileChanged();
}
void WizardController::setUnitId(int v) { if (!m_acquiring && v >= 0 && v <= 247) { m_profile.unitId = v; Q_EMIT profileChanged(); } }
void WizardController::setPollIntervalMs(int v) { if (!m_acquiring && v >= 100) { m_profile.pollIntervalMs = v; Q_EMIT profileChanged(); } }

void WizardController::setCurvePointIndex(int v)
{
  if (v < 0 || v >= static_cast<int>(m_histories.size()) || v == m_curvePointIndex)
    return;
  m_curvePointIndex = v;
  rebuildCurveValues();
  Q_EMIT curvePointIndexChanged();
  Q_EMIT curveValuesChanged();
}

QVariantList WizardController::pointConfigs() const
{
  QVariantList out;
  if (m_profile.protocol == QLatin1String("gear")) {
    const int n = qMin(m_pointRows.size(), 256);
    for (int i = 0; i < n; ++i) {
      QVariantMap m;
      m.insert(QStringLiteral("name"), m_pointRows.at(i).toMap().value(QStringLiteral("name")).toString());
      out.append(m);
    }
    return out;
  }
  for (const auto& pt : m_profile.points)
    out.append(pt.toJson().toVariantMap());
  return out;
}

void WizardController::runProbe()
{
  if (m_busy || m_acquiring)
    return;
  const DeviceProfile prof = buildProfile();
  const QString vErr = prof.validate();
  if (!vErr.isEmpty()) {
    m_statusText = vErr;
    Q_EMIT statusChanged();
    return;
  }

  m_busy = true;
  m_statusText = QStringLiteral("正在只读试采...");
  Q_EMIT busyChanged();
  Q_EMIT statusChanged();

  std::thread([this, prof]() {
    const ProbeBundle b = (prof.protocol == QLatin1String("gear")) ? runGearProbeWorker(prof)
                          : ((prof.protocol == QLatin1String("serial-232") || prof.protocol == QLatin1String("serial-485"))
                             ? runRawSerialListenWorker(prof) : runModbusProbeWorker(prof));
    Q_EMIT internalProbeDone(b.ok, b.status, b.rows, b.txHex, b.rxHex);
    if (!b.logText.isEmpty())
      Q_EMIT rawTrafficLogged(b.logText);
  }).detach();
}

QVariantMap WizardController::probeOnceBlocking()
{
  QVariantMap outMap;
  if (m_acquiring) {
    outMap.insert(QStringLiteral("ok"), false);
    outMap.insert(QStringLiteral("status"), QStringLiteral("正在周期采集，请先停止采集再试采"));
    return outMap;
  }

  const DeviceProfile prof = buildProfile();
  const QString vErr = prof.validate();
  if (!vErr.isEmpty()) {
    outMap.insert(QStringLiteral("ok"), false);
    outMap.insert(QStringLiteral("status"), vErr);
    return outMap;
  }

  auto bundle = std::make_shared<ProbeBundle>();
  auto done = std::make_shared<std::atomic<bool>>(false);
  std::thread worker([prof, bundle, done]() {
    *bundle = (prof.protocol == QLatin1String("gear")) ? runGearProbeWorker(prof)
              : ((prof.protocol == QLatin1String("serial-232") || prof.protocol == QLatin1String("serial-485"))
                 ? runRawSerialListenWorker(prof) : runModbusProbeWorker(prof));
    done->store(true);
  });

  QEventLoop loop;
  QTimer pollTimer;
  pollTimer.setInterval(10);
  QTimer timeoutTimer;
  timeoutTimer.setSingleShot(true);
  timeoutTimer.setInterval(10000);
  QObject::connect(&pollTimer, &QTimer::timeout, &loop, [&]() { if (done->load()) loop.quit(); });
  QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
  pollTimer.start();
  timeoutTimer.start();
  loop.exec();

  if (!done->load()) {
    worker.detach(); // still bounded by per-point timeouts; do not block forever
    outMap.insert(QStringLiteral("ok"), false);
    outMap.insert(QStringLiteral("status"), QStringLiteral("试采整体超时"));
    return outMap;
  }
  worker.join();

  if (!bundle->logText.isEmpty())
    Q_EMIT rawTrafficLogged(bundle->logText);

  m_pointRows = bundle->rows;
  m_lastTxHex = bundle->txHex;
  m_lastRxHex = bundle->rxHex;
  m_statusText = bundle->status;
  if (!bundle->trace.isEmpty()) {
    m_lastGearTrace = bundle->trace;
    Q_EMIT gearTraceChanged();
  }
  if (m_histories.size() != static_cast<size_t>(prof.points.size()))
    m_histories.assign(prof.points.size(), {});
  Q_EMIT pointRowsChanged();
  Q_EMIT lastRawChanged();
  Q_EMIT statusChanged();

  outMap.insert(QStringLiteral("ok"), bundle->ok);
  outMap.insert(QStringLiteral("status"), bundle->status);
  outMap.insert(QStringLiteral("rows"), bundle->rows);
  outMap.insert(QStringLiteral("txHex"), bundle->txHex);
  outMap.insert(QStringLiteral("rxHex"), bundle->rxHex);
  return outMap;
}

void WizardController::startAcquisition()
{
  if (m_acquiring || m_busy)
    return;

  DeviceProfile prof = buildProfile();
  const QString vErr = prof.validate();
  if (!vErr.isEmpty()) {
    m_statusText = vErr;
    Q_EMIT statusChanged();
    return;
  }

  if (m_acqThread.joinable())
    m_acqThread.join();

  m_acqStop.store(false);
  m_acquiring = true;
  m_statusText = QStringLiteral("正在连接并启动周期采集...");
  if (prof.protocol != QLatin1String("gear"))
    m_histories.assign(prof.points.size(), {});
  rebuildCurveValues();
  Q_EMIT acquiringChanged();
  Q_EMIT curveValuesChanged();
  Q_EMIT statusChanged();

  if (prof.protocol == QLatin1String("gear")) {
    m_acqThread = std::thread([this, prof]() { runGearAcquisitionThread(prof); });
    return;
  }

  m_acqThread = std::thread([this, prof]() {
    ModbusSession session;
    QString openErr;
    if (!session.open(prof, &openErr, 2000)) {
      Q_EMIT internalAcquireEnded(QStringLiteral("采集连接失败：%1").arg(openErr));
      return;
    }
    Q_EMIT rawTrafficLogged(QStringLiteral("--- 采集会话已连接（分组合批轮询）---\n"));

    const int timeoutMs = qBound(250, prof.pollIntervalMs, 1500);
    while (!m_acqStop.load()) {
      QElapsedTimer cycleTimer;
      cycleTimer.start();
      const auto cycle = runModbusGroupedCycle(session, prof, timeoutMs, &m_acqStop);

      if (!cycle.logText.isEmpty())
        Q_EMIT rawTrafficLogged(cycle.logText);
      if (!m_acqStop.load() && !cycle.rows.isEmpty())
        Q_EMIT internalPollRows(cycle.rows, cycle.values, cycle.okCount, static_cast<int>(prof.points.size()));

      const int remaining = prof.pollIntervalMs - static_cast<int>(cycleTimer.elapsed());
      if (remaining > 0)
        sleepInterruptibleMs(remaining, &m_acqStop);
    }
    session.close();
    Q_EMIT internalAcquireEnded(QStringLiteral("已停止采集"));
  });
}

void WizardController::stopAcquisition()
{
  closeSerialPort();
  m_acqStop.store(true);
  if (m_acqThread.joinable())
    m_acqThread.join();
  if (m_acquiring) {
    m_acquiring = false;
    m_statusText = QStringLiteral("采集已停止（可修改参数后重新试采）");
    Q_EMIT acquiringChanged();
    Q_EMIT statusChanged();
  }
}

void WizardController::runGearAcquisitionThread(const DeviceProfile& prof)
{
  GearSession gs;
  const bool openHw = (prof.transport == QLatin1String("serial")) ? !prof.port.trimmed().isEmpty() : true;
  QString err;
  if (!gs.openGear(prof, openHw, &err)) {
    Q_EMIT internalAcquireEnded(QStringLiteral("Gear 启动失败：%1").arg(err));
    return;
  }

  const qint64 timerMsRaw = gs.gearTimerMs();
  const int pollPeriodMs = timerMsRaw >= 100 ? qMin<qint64>(timerMsRaw, 60000) : qBound(100, prof.pollIntervalMs, 60000);
  Q_EMIT rawTrafficLogged(QStringLiteral("--- Gear 会话已启动：%1 (v%2)，timer_interval=%3ms%4 ---\n")
                            .arg(gs.meta().value(QStringLiteral("name")).toString())
                            .arg(gs.resolvedVersionCode())
                            .arg(timerMsRaw)
                            .arg(openHw ? QStringLiteral("，已接硬件通道") : QStringLiteral("，纯定时模式（未接硬件）")));

  QElapsedTimer loopTimer;
  loopTimer.start();
  const qint64 epochAnchor = QDateTime::currentMSecsSinceEpoch();
  qint64 lastPollElapsed = 0;

  while (!m_acqStop.load()) {
    if (gs.hasChannel()) {
      QByteArray rx;
      if (gs.drainChannel(20, 10, rx)) {
        const GearCallOutput out = gs.feedBytes(rx);
        QVariantMap trace;
        trace.insert(QStringLiteral("inHex"), bytesToHex(reinterpret_cast<const uint8_t*>(rx.constData()), qMin(rx.size(), 96)));
        trace.insert(QStringLiteral("elapsedMs"), QString::number(out.elapsedMs, 'f', 2));
        if (out.ok) {
          if (!out.outBytes.isEmpty()) {
            gs.writeChannel(out.outBytes);
            trace.insert(QStringLiteral("outHex"), bytesToHex(reinterpret_cast<const uint8_t*>(out.outBytes.constData()), qMin(out.outBytes.size(), 96)));
          }
          QString status;
          bool hasSamples = false;
          QVariantList sigSamples;
          if (!out.json.isEmpty()) {
            const auto samples = GearSession::parsePointsFromJson(out.json);
            hasSamples = !samples.isEmpty();
            sigSamples = samplesToSignalList(samples);
            trace.insert(QStringLiteral("resText"), out.json.left(240));
            status = QStringLiteral("Gear 采集中：本次解析 %1 个点位").arg(samples.size());
            Q_EMIT rawTrafficLogged(QStringLiteral("RX %1\nTX %2\nGear JSON: %3\n")
                                      .arg(trace.value(QStringLiteral("inHex")).toString(),
                                           trace.value(QStringLiteral("outHex")).toString(),
                                           out.json.left(400)));
          } else {
            trace.insert(QStringLiteral("resText"), out.produced ? QStringLiteral("Gear 已执行（无 JSON）") : QStringLiteral("Gear 缓存帧中（未上报）"));
            Q_EMIT rawTrafficLogged(QStringLiteral("RX %1（Gear 内部缓存/未上报）\n").arg(trace.value(QStringLiteral("inHex")).toString()));
          }
          if (!status.isEmpty() || hasSamples || !trace.isEmpty())
            Q_EMIT internalGearUpdate(hasSamples, sigSamples, trace, status);
        } else {
          Q_EMIT internalGearUpdate(false, QVariantList(), trace, QStringLiteral("Gear 执行异常：%1").arg(out.error));
          Q_EMIT rawTrafficLogged(QStringLiteral("[Gear 异常] %1\n").arg(out.error));
        }
      }
    }

    const qint64 elapsed = loopTimer.elapsed();
    if (elapsed - lastPollElapsed >= pollPeriodMs) {
      lastPollElapsed = elapsed;
      const GearCallOutput pol = gs.pollTick(epochAnchor + elapsed);
      if (pol.ok) {
        if (!pol.rawPoll.isEmpty()) {
          QString log = QStringLiteral("Gear poll 非 JSON 输出 %1 字节\n").arg(pol.rawPoll.size());
          if (prof.gearPollWritesSerial && gs.hasChannel()) {
            gs.writeChannel(pol.rawPoll);
            log += QStringLiteral("TX %1（poll 写入串口）\n").arg(bytesToHex(reinterpret_cast<const uint8_t*>(pol.rawPoll.constData()), qMin(pol.rawPoll.size(), 96)));
          }
          Q_EMIT rawTrafficLogged(log);
        }
        if (!pol.json.isEmpty()) {
          const auto samples = GearSession::parsePointsFromJson(pol.json);
          if (!samples.isEmpty()) {
            QVariantMap trace;
            trace.insert(QStringLiteral("inHex"), QStringLiteral("（定时 poll_output）"));
            trace.insert(QStringLiteral("resText"), pol.json.left(240));
            trace.insert(QStringLiteral("elapsedMs"), QString::number(pol.elapsedMs, 'f', 2));
            Q_EMIT internalGearUpdate(true, samplesToSignalList(samples), trace,
                                      QStringLiteral("Gear 定时上报：解析 %1 个点位").arg(samples.size()));
          }
        }
      } else {
        Q_EMIT internalGearUpdate(false, QVariantList(), QVariantMap(), QStringLiteral("Gear poll 异常：%1").arg(pol.error));
        Q_EMIT rawTrafficLogged(QStringLiteral("[Gear poll 异常] %1\n").arg(pol.error));
      }
    }

    QThread::msleep(20);
  }
  gs.unload();
  Q_EMIT internalAcquireEnded(QStringLiteral("已停止采集"));
}

void WizardController::clearGearRows()
{
  m_gearTagOrder.clear();
  m_gearSampleByTag.clear();
  m_gearValuesByTag.clear();
  m_histories.clear();
  m_curveValues.clear();
  m_pointRows.clear();
  Q_EMIT pointRowsChanged();
  Q_EMIT curveValuesChanged();
}

QVariantList WizardController::gearLabels() const
{
  QVariantList out;
  for (const auto& v : m_gearLibrary) {
    const QVariantMap m = v.toMap();
    out.append(QStringLiteral("%1 [v%2] · id=%3")
                 .arg(m.value(QStringLiteral("name")).toString())
                 .arg(m.value(QStringLiteral("versionCode")).toInt())
                 .arg(m.value(QStringLiteral("storageId")).toString()));
  }
  return out;
}

int WizardController::selectedGearIndex() const
{
  for (int i = 0; i < m_gearLibrary.size(); ++i) {
    if (m_gearLibrary.at(i).toMap().value(QStringLiteral("storageId")).toString() == m_profile.gearId)
      return i;
  }
  return -1;
}

QString WizardController::selectedGearLabel() const
{
  const int idx = selectedGearIndex();
  const QVariantList labels = gearLabels();
  if (idx >= 0 && idx < labels.size())
    return labels.at(idx).toString();
  return QStringLiteral("（选择本地 Gear）");
}

QVariantList WizardController::gearVersionLabels() const
{
  QVariantList out;
  for (const auto& v : gearVersions())
    out.append(QString::number(v.toInt()));
  return out;
}

int WizardController::selectedGearVersionIndex() const
{
  const QVariantList vs = gearVersions();
  for (int i = 0; i < vs.size(); ++i) {
    if (vs.at(i).toInt() == m_profile.gearVersionCode)
      return i;
  }
  return vs.isEmpty() ? -1 : 0;
}

QString WizardController::selectedGearVersionLabel() const
{
  const QVariantList vs = gearVersions();
  const int idx = selectedGearVersionIndex();
  if (idx >= 0 && idx < vs.size())
    return QString::number(vs.at(idx).toInt());
  return m_profile.gearVersionCode > 0 ? QString::number(m_profile.gearVersionCode) : QStringLiteral("1");
}

bool WizardController::selectGearAtIndex(int index)
{
  if (index < 0 || index >= m_gearLibrary.size())
    return false;
  const QString storageId = m_gearLibrary.at(index).toMap().value(QStringLiteral("storageId")).toString();
  return selectGear(storageId, 0);
}

bool WizardController::selectGearVersionAt(int index)
{
  const QVariantList vs = gearVersions();
  if (index < 0 || index >= vs.size())
    return false;
  return selectGear(m_profile.gearId, vs.at(index).toInt());
}

QString WizardController::gearMetaText() const
{
  if (m_profile.gearId.isEmpty())
    return QStringLiteral("尚未选择 Gear 插件");
  const QVariantMap e = GearLibrary::findEntry(m_profile.gearId, m_profile.gearVersionCode);
  if (e.isEmpty())
    return QStringLiteral("本地库中未找到 Gear：%1").arg(m_profile.gearId);
  return QStringLiteral("%1（id=%2, v%3，类型 %4，timer %5ms，内存 %6 页）\n%7")
      .arg(e.value(QStringLiteral("name")).toString())
      .arg(e.value(QStringLiteral("storageId")).toString())
      .arg(e.value(QStringLiteral("versionCode")).toInt())
      .arg(e.value(QStringLiteral("type")).toString())
      .arg(e.value(QStringLiteral("timerMs")).toLongLong())
      .arg(e.value(QStringLiteral("memoryPages")).toInt())
      .arg(e.value(QStringLiteral("description")).toString());
}

QVariantList WizardController::gearVersions() const
{
  if (m_profile.gearId.isEmpty())
    return {};
  return GearLibrary::versionsFor(m_profile.gearId);
}

void WizardController::refreshGearLibrary()
{
  m_gearLibrary = GearLibrary::listAll();
  Q_EMIT gearLibraryChanged();
}

bool WizardController::selectGear(const QString& storageId, int versionCode)
{
  if (m_acquiring)
    return false;
  const QVariantMap entry = GearLibrary::findEntry(storageId, versionCode);
  if (entry.isEmpty()) {
    m_statusText = QStringLiteral("未找到该 Gear 版本：%1 (%2)").arg(storageId).arg(versionCode);
    Q_EMIT statusChanged();
    return false;
  }
  m_profile.gearId = storageId;
  m_profile.gearVersionCode = entry.value(QStringLiteral("versionCode")).toInt();
  m_profile.protocol = QStringLiteral("gear");
  refreshGearLibrary();
  clearGearRows();
  emitAllProfileSignals();
  return true;
}

QString WizardController::importGearWasm(const QString& pathOrUrl)
{
  QString err;
  const QString storageId = GearLibrary::importWasm(pathOrUrl, &err);
  if (storageId.isEmpty()) {
    m_statusText = err;
    Q_EMIT statusChanged();
    return {};
  }
  refreshGearLibrary();
  selectGear(storageId, 0);
  m_statusText = QStringLiteral("已导入并选中 Gear：%1").arg(gearMetaText().section(QLatin1Char('\n'), 0, 0));
  Q_EMIT statusChanged();
  return storageId;
}

bool WizardController::deleteGearVersion(const QString& storageId, int versionCode)
{
  const bool ok = GearLibrary::deleteVersion(storageId, versionCode);
  if (ok)
    refreshGearLibrary();
  return ok;
}

void WizardController::replayGearHex(const QString& hexText)
{
  if (m_acquiring || m_busy)
    return;
  if (m_profile.gearId.isEmpty()) {
    m_statusText = QStringLiteral("请先选择本地 Gear 插件");
    Q_EMIT statusChanged();
    return;
  }

  QString cleaned = hexText;
  cleaned.remove(QRegularExpression(QStringLiteral("0x"), QRegularExpression::CaseInsensitiveOption));
  cleaned.remove(QRegularExpression(QStringLiteral("[\\s,:\\-]")));
  static const QRegularExpression hexRe(QStringLiteral("^[0-9a-fA-F]+$"));
  if (cleaned.isEmpty() || (cleaned.size() % 2) != 0 || !hexRe.match(cleaned).hasMatch()) {
    m_statusText = QStringLiteral("十六进制输入格式不正确（请只填偶数位十六进制字节，如 AA 55 19 3C）");
    Q_EMIT statusChanged();
    return;
  }
  QByteArray bytes;
  for (int i = 0; i < cleaned.size(); i += 2)
    bytes.append(static_cast<char>(cleaned.mid(i, 2).toInt(nullptr, 16)));

  const DeviceProfile prof = m_profile;
  m_busy = true;
  m_statusText = QStringLiteral("正在离线回放喂给 Gear...");
  Q_EMIT busyChanged();
  Q_EMIT statusChanged();

  std::thread([this, prof, bytes]() {
    GearSession gs;
    QString err;
    bool ok = gs.openGear(prof, false, &err);
    GearCallOutput out;
    if (ok)
      out = gs.feedBytes(bytes);
    gs.unload();

    const QString inHex = bytesToHex(reinterpret_cast<const uint8_t*>(bytes.constData()), qMin(bytes.size(), 120));
    if (!ok || !out.ok) {
      const QString msg = ok ? out.error : err;
      Q_EMIT internalGearUpdate(false, QVariantList(), QVariantMap(), QStringLiteral("回放失败：%1").arg(msg));
    } else {
      QList<GearPointSample> samples = out.json.isEmpty() ? QList<GearPointSample>() : GearSession::parsePointsFromJson(out.json);
      QVariantMap trace;
      trace.insert(QStringLiteral("inHex"), inHex);
      trace.insert(QStringLiteral("outHex"), bytesToHex(reinterpret_cast<const uint8_t*>(out.outBytes.constData()), qMin(out.outBytes.size(), 120)));
      trace.insert(QStringLiteral("resText"), out.json.isEmpty() ? QStringLiteral("（Gear 本次未输出 JSON）") : out.json.left(400));
      trace.insert(QStringLiteral("elapsedMs"), QString::number(out.elapsedMs, 'f', 2));
      Q_EMIT internalGearUpdate(!samples.isEmpty(), samplesToSignalList(samples), trace,
                                QStringLiteral("回放完成：输入 %1 字节，解析出 %2 个点位，耗时 %3 ms")
                                  .arg(bytes.size()).arg(samples.size()).arg(out.elapsedMs, 0, 'f', 2));
    }
    Q_EMIT rawTrafficLogged(QStringLiteral("[Gear 离线回放] RX %1\n回写 %2\n结果 %3\n")
                              .arg(inHex,
                                   bytesToHex(reinterpret_cast<const uint8_t*>(out.outBytes.constData()), out.outBytes.size()),
                                   out.json));
  }).detach();
}

bool WizardController::importPointsFile(const QString& pathOrUrl)
{
  if (m_acquiring) {
    m_statusText = QStringLiteral("请先停止采集再导入点位表");
    Q_EMIT statusChanged();
    return false;
  }
  QVector<PointDef> next;
  QString err;
  if (!importPointsFromFile(pathOrUrl, next, &err)) {
    m_statusText = QStringLiteral("点位表导入失败：%1").arg(err);
    Q_EMIT statusChanged();
    return false;
  }
  m_profile.points = next;
  emitAllProfileSignals();
  m_statusText = QStringLiteral("已导入 %1 个点位").arg(next.size());
  Q_EMIT statusChanged();
  return true;
}

bool WizardController::exportPointsToFile(const QString& pathOrUrl)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QSaveFile f(localPath);
  if (!f.open(QIODevice::WriteOnly) || f.write(exportPointsCsv(m_profile.points)) < 0 || !f.commit()) {
    m_statusText = QStringLiteral("导出点位 CSV 失败：%1").arg(f.errorString());
    Q_EMIT statusChanged();
    return false;
  }
  m_statusText = QStringLiteral("点位表 CSV 已导出");
  Q_EMIT statusChanged();
  return true;
}

void WizardController::setGroupGap(int v) { if (!m_acquiring && v >= 0 && v <= 125) { m_profile.groupGap = v; Q_EMIT profileChanged(); } }
void WizardController::setInterFrameDelayMs(int v) { if (!m_acquiring && v >= -1 && v <= 5000) { m_profile.interFrameDelayMs = v; Q_EMIT profileChanged(); } }
void WizardController::setGearVersionCode(int v) { if (!m_acquiring && v >= 0) { m_profile.gearVersionCode = v; Q_EMIT profileChanged(); } }
void WizardController::setGearPollWritesSerial(bool v) { if (!m_acquiring) { m_profile.gearPollWritesSerial = v; Q_EMIT profileChanged(); } }

void WizardController::addDefaultPoint()
{
  if (m_acquiring) return;
  PointDef pt;
  int nextAddr = 0;
  if (!m_profile.points.isEmpty())
    nextAddr = m_profile.points.last().address + m_profile.points.last().registerCount();
  pt.address = nextAddr;
  pt.name = QStringLiteral("点位 %1").arg(m_profile.points.size() + 1);
  m_profile.points.append(pt);
  emitAllProfileSignals();
}

bool WizardController::updatePoint(int index, const QString& key, const QVariant& value)
{
  if (m_acquiring || index < 0 || index >= m_profile.points.size())
    return false;
  auto& pt = m_profile.points[index];
  if (key == QLatin1String("name")) pt.name = value.toString();
  else if (key == QLatin1String("function")) pt.functionCode = qBound(1, value.toInt(), 4);
  else if (key == QLatin1String("address")) pt.address = qBound(0, value.toInt(), 65535);
  else if (key == QLatin1String("dataType")) pt.dataType = value.toString();
  else if (key == QLatin1String("byteOrder")) pt.byteOrder = value.toString();
  else if (key == QLatin1String("scale")) pt.scale = value.toDouble();
  else if (key == QLatin1String("offset")) pt.offset = value.toDouble();
  else if (key == QLatin1String("unit")) pt.unit = value.toString();
  else if (key == QLatin1String("decimals")) pt.decimals = qBound(0, value.toInt(), 6);
  else return false;
  Q_EMIT profileChanged();
  return true;
}

bool WizardController::removePoint(int index)
{
  if (m_acquiring || m_profile.points.size() <= 1 || index < 0 || index >= m_profile.points.size())
    return false;
  m_profile.points.removeAt(index);
  if (m_curvePointIndex >= m_profile.points.size())
    m_curvePointIndex = 0;
  emitAllProfileSignals();
  return true;
}

bool WizardController::applyPointsFromJson(const QString& pointsJson, QString* errorOut)
{
  if (m_acquiring) {
    if (errorOut) *errorOut = QStringLiteral("请先停止采集再修改点位");
    return false;
  }
  const QJsonDocument doc = QJsonDocument::fromJson(pointsJson.toUtf8());
  if (!doc.isArray()) {
    if (errorOut) *errorOut = QStringLiteral("点位 JSON 须为数组");
    return false;
  }
  QVector<PointDef> next;
  for (const auto& v : doc.array()) {
    PointDef pt;
    if (!PointDef::fromJson(v.toObject(), pt)) {
      if (errorOut) *errorOut = QStringLiteral("存在无效点位定义（检查名称、功能码与地址）");
      return false;
    }
    next.append(pt);
  }
  if (next.isEmpty()) {
    if (errorOut) *errorOut = QStringLiteral("点位数组不能为空");
    return false;
  }
  m_profile.points = next;
  emitAllProfileSignals();
  return true;
}

QVariantList WizardController::refreshProfiles()
{
  refreshProfilesList();
  return m_profiles;
}

bool WizardController::saveCurrentProfile(const QString& name, QString* errorOut)
{
  DeviceProfile p = buildProfile();
  if (!name.trimmed().isEmpty())
    p.name = name.trimmed();
  QString savedId;
  const bool ok = DeviceProfileStore::saveProfile(p, &savedId, errorOut);
  if (ok) {
    m_profile.name = p.name;
    m_profile.id = savedId;
    refreshProfilesList();
    Q_EMIT profileChanged();
  }
  return ok;
}

bool WizardController::loadProfileById(const QString& id)
{
  DeviceProfile p;
  if (!DeviceProfileStore::loadProfileById(id, p))
    return false;
  applyProfile(p);
  return true;
}

bool WizardController::deleteProfileById(const QString& id)
{
  const bool ok = DeviceProfileStore::deleteProfile(id);
  if (ok)
    refreshProfilesList();
  return ok;
}

bool WizardController::exportProject(const QString& path, QString* errorOut)
{
  const QString localPath = path.startsWith(QStringLiteral("file:")) ? QUrl(path).toLocalFile() : path;
  return DeviceProfile::exportCompatibleProject(buildProfile(), localPath, errorOut);
}

QString WizardController::defaultExportPath() const
{
  const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                         + QStringLiteral("/exports");
  QDir().mkpath(dirPath);
  return dirPath + QStringLiteral("/") + m_profile.name + QStringLiteral(".ssproj.json");
}

bool WizardController::isMutatingWizardTool(const QString& toolName)
{
  static const QStringList mutating = {
    QStringLiteral("set_transport_params"), QStringLiteral("run_modbus_probe"),
    QStringLiteral("apply_point_list"), QStringLiteral("start_acquisition"),
    QStringLiteral("stop_acquisition"), QStringLiteral("load_device_profile"),
    QStringLiteral("open_serial_session"), QStringLiteral("close_serial_session"),
    QStringLiteral("send_serial_hex"), QStringLiteral("add_auto_reply_rule"),
  };
  return mutating.contains(toolName);
}

QVariantMap WizardController::callWizardTool(const QString& toolName, const QVariantMap& args, bool confirmedByUser)
{
  QVariantMap res;
  if (toolName == QLatin1String("get_wizard_state")) {
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("summary"), summaryForLlm());
    res.insert(QStringLiteral("stage"), m_stage);
    res.insert(QStringLiteral("acquiring"), m_acquiring);
    return res;
  }
  if (toolName == QLatin1String("list_serial_ports")) {
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("ports"), availableSerialPorts());
    return res;
  }

  if (toolName == QLatin1String("get_serial_session_state")) {
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("connected"), m_serialConnected);
    res.insert(QStringLiteral("protocol"), m_profile.protocol);
    res.insert(QStringLiteral("port"), m_profile.port);
    res.insert(QStringLiteral("baudRate"), m_profile.baudRate);
    res.insert(QStringLiteral("flowControl"), m_profile.flowControl);
    res.insert(QStringLiteral("stats"), m_serialStats);
    res.insert(QStringLiteral("recentHex"), recentSerialHexForAi());
    res.insert(QStringLiteral("summary"), m_serialConnected
               ? QStringLiteral("串口透传已连接（%1 @ %2），最近报文摘要已附上").arg(m_profile.port).arg(m_profile.baudRate)
               : QStringLiteral("串口透传当前未打开；最近记录：") + recentSerialHexForAi().left(200));
    return res;
  }

  if (isMutatingWizardTool(toolName) && !confirmedByUser) {
    res.insert(QStringLiteral("ok"), false);
    res.insert(QStringLiteral("needsConfirmation"), true);
    res.insert(QStringLiteral("error"), QStringLiteral("该操作需要用户在界面确认后才能执行"));
    return res;
  }

  if (toolName == QLatin1String("set_transport_params")) {
    if (args.contains(QStringLiteral("transport"))) {
      const QString t = args.value(QStringLiteral("transport")).toString();
      m_profile.transport = (t == QLatin1String("tcp")) ? QStringLiteral("tcp") : QStringLiteral("serial");
    }
    if (args.contains(QStringLiteral("port"))) m_profile.port = args.value(QStringLiteral("port")).toString();
    if (args.contains(QStringLiteral("baudRate"))) m_profile.baudRate = args.value(QStringLiteral("baudRate")).toInt();
    if (args.contains(QStringLiteral("parity"))) m_profile.parity = args.value(QStringLiteral("parity")).toString();
    if (args.contains(QStringLiteral("dataBits"))) m_profile.dataBits = args.value(QStringLiteral("dataBits")).toInt();
    if (args.contains(QStringLiteral("stopBits"))) m_profile.stopBits = args.value(QStringLiteral("stopBits")).toInt();
    if (args.contains(QStringLiteral("host"))) m_profile.host = args.value(QStringLiteral("host")).toString();
    if (args.contains(QStringLiteral("tcpPort"))) m_profile.tcpPort = args.value(QStringLiteral("tcpPort")).toInt();
    if (args.contains(QStringLiteral("protocol"))) m_profile.protocol = args.value(QStringLiteral("protocol")).toString();
    if (args.contains(QStringLiteral("unitId"))) m_profile.unitId = args.value(QStringLiteral("unitId")).toInt();
    if (args.contains(QStringLiteral("pollIntervalMs"))) m_profile.pollIntervalMs = args.value(QStringLiteral("pollIntervalMs")).toInt();
    emitAllProfileSignals();
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("summary"), summaryForLlm());
    return res;
  }
  if (toolName == QLatin1String("apply_point_list")) {
    QString err;
    const bool ok = applyPointsFromJson(QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(args.value(QStringLiteral("points")).toList())).toJson(QJsonDocument::Compact)), &err);
    res.insert(QStringLiteral("ok"), ok);
    if (!ok) res.insert(QStringLiteral("error"), err);
    return res;
  }
  if (toolName == QLatin1String("run_modbus_probe")) {
    return probeOnceBlocking();
  }
  if (toolName == QLatin1String("start_acquisition")) {
    startAcquisition();
    res.insert(QStringLiteral("ok"), m_acquiring);
    res.insert(QStringLiteral("status"), m_statusText);
    return res;
  }
  if (toolName == QLatin1String("stop_acquisition")) {
    stopAcquisition();
    res.insert(QStringLiteral("ok"), true);
    return res;
  }
  if (toolName == QLatin1String("open_serial_session")) {
    openSerialPort();
    const bool started = m_serialSession != nullptr;
    res.insert(QStringLiteral("ok"), started);
    res.insert(QStringLiteral("summary"), m_statusText);
    if (!started) res.insert(QStringLiteral("error"), m_statusText);
    return res;
  }
  if (toolName == QLatin1String("close_serial_session")) {
    closeSerialPort();
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("summary"), QStringLiteral("串口透传已关闭"));
    return res;
  }
  if (toolName == QLatin1String("send_serial_hex")) {
    const bool ok = sendSerialText(args.value(QStringLiteral("hex")).toString(), args.value(QStringLiteral("bare")).toBool());
    res.insert(QStringLiteral("ok"), ok);
    if (ok) res.insert(QStringLiteral("summary"), m_statusText);
    else res.insert(QStringLiteral("error"), m_statusText);
    return res;
  }
  if (toolName == QLatin1String("add_auto_reply_rule")) {
    QVariantMap rule;
    rule.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces).left(8));
    rule.insert(QStringLiteral("enabled"), true);
    rule.insert(QStringLiteral("matchType"), (args.value(QStringLiteral("matchType")).isValid() ? args.value(QStringLiteral("matchType")).toString() : QStringLiteral("prefix")));
    rule.insert(QStringLiteral("matchHex"), args.value(QStringLiteral("matchHex")).toString());
    rule.insert(QStringLiteral("replyHex"), args.value(QStringLiteral("replyHex")).toString());
    rule.insert(QStringLiteral("appendCrc16"), args.value(QStringLiteral("appendCrc16")).toBool());
    rule.insert(QStringLiteral("delayMs"), qBound(0, args.value(QStringLiteral("delayMs")).toInt(), 5000));
    QByteArray chk;
    QString hexErr;
    if (!parseHexInput(rule.value(QStringLiteral("matchHex")).toString(), chk, &hexErr) || chk.isEmpty()
        || !parseHexInput(rule.value(QStringLiteral("replyHex")).toString(), chk, &hexErr)) {
      res.insert(QStringLiteral("ok"), false);
      res.insert(QStringLiteral("error"), QStringLiteral("自动应答匹配或回复 hex 无效：%1").arg(hexErr));
      return res;
    }
    m_profile.autoReplyRules.append(rule);
    Q_EMIT autoReplyRulesChanged();
    if (m_serialSession) m_serialSession->setAutoReplyRules(m_profile.autoReplyRules);
    res.insert(QStringLiteral("ok"), true);
    res.insert(QStringLiteral("summary"), QStringLiteral("已添加自动应答规则（命中计数 0）"));
    return res;
  }
  if (toolName == QLatin1String("load_device_profile")) {
    const bool ok = loadProfileById(args.value(QStringLiteral("id")).toString());
    res.insert(QStringLiteral("ok"), ok);
    return res;
  }

  res.insert(QStringLiteral("ok"), false);
  res.insert(QStringLiteral("error"), QStringLiteral("未知工具: %1").arg(toolName));
  return res;
}

QString WizardController::summaryForLlm() const
{
  QStringList pts;
  for (const auto& p : m_profile.points)
    pts.append(QStringLiteral("%1@功能码%2地址%3(%4)").arg(p.name).arg(p.functionCode).arg(p.address).arg(p.dataType));
  return QStringLiteral("当前阶段:%1(%2)，接口:%3，串口:%4@%5，协议:%6，站号:%7，TCP:%8:%9，周期:%10ms，采集状态:%11，点位[%12]，状态信息:%13")
    .arg(m_stage).arg(stageLabel())
    .arg(m_profile.transport).arg(m_profile.port).arg(m_profile.baudRate)
    .arg(m_profile.protocol).arg(m_profile.unitId)
    .arg(m_profile.host).arg(m_profile.tcpPort)
    .arg(m_profile.pollIntervalMs)
    .arg(m_acquiring ? QStringLiteral("采集中") : QStringLiteral("未采集"))
    .arg(pts.join(QStringLiteral(", "))).arg(m_statusText);
}

DeviceProfile WizardController::buildProfile() const
{
  return m_profile;
}

void WizardController::applyProfile(const DeviceProfile& p)
{
  stopAcquisition();
  m_profile = p;
  m_histories.assign(m_profile.points.size(), {});
  m_pointRows.clear();
  rebuildCurveValues();
  emitAllProfileSignals();
  Q_EMIT pointRowsChanged();
}

void WizardController::emitAllProfileSignals()
{
  m_stage = 1;
  Q_EMIT stageChanged();
  Q_EMIT profileChanged();
  Q_EMIT curvePointIndexChanged();
}

void WizardController::pushRowsToHistory(const QVariantList& rows, const QVariantList& values)
{
  if (m_profile.protocol == QLatin1String("gear")) {
    const size_t want = static_cast<size_t>(qMin(rows.size(), 256));
    if (m_histories.size() != want) {
      auto old = m_histories;
      m_histories.assign(want, {});
      for (size_t i = 0; i < qMin(old.size(), want); ++i)
        m_histories[i] = std::move(old[i]);
    }
  } else if (m_histories.size() != static_cast<size_t>(m_profile.points.size())) {
    m_histories.assign(m_profile.points.size(), {});
  }
  if (m_csvLogging && (!m_csvFile || !m_csvFile->isOpen()))
    openCsvLog();

  const int n = qMin(rows.size(), values.size());
  for (int i = 0; i < n; ++i) {
    if (i < 0 || i >= static_cast<int>(m_histories.size()))
      continue;
    if (!values.at(i).isValid() || !values.at(i).canConvert<double>())
      continue;
    auto& dq = m_histories[static_cast<size_t>(i)];
    dq.push_back(values.at(i).toDouble());
    while (dq.size() > 300)
      dq.pop_front();
  }

  if (m_csvLogging && m_csvFile && m_csvFile->isOpen()) {
    const qint64 ms = QDateTime::currentMSecsSinceEpoch();
    QString line = QString::number(ms) + QLatin1Char(',') + QDateTime::fromMSecsSinceEpoch(ms).toString(Qt::ISODate) + QLatin1Char(',');
    QStringList vals;
    for (int i = 0; i < n; ++i)
      vals.append((values.at(i).isValid() && values.at(i).canConvert<double>()) ? QString::number(values.at(i).toDouble(), 'g', 10) : QString());
    line += vals.join(QLatin1Char(',')) + QLatin1Char('\n');
    m_csvFile->write(line.toUtf8());
  }

  m_pointRows = rows;
  rebuildCurveValues();
  Q_EMIT curveValuesChanged();
}

void WizardController::rebuildCurveValues()
{
  m_curveValues.clear();
  if (m_curvePointIndex < 0 || m_curvePointIndex >= static_cast<int>(m_histories.size()))
    return;
  for (const double v : m_histories[static_cast<size_t>(m_curvePointIndex)])
    m_curveValues.append(v);
}

void WizardController::setCsvLogging(bool v)
{
  if (m_csvLogging == v)
    return;
  m_csvLogging = v;
  if (v) {
    if (m_acquiring && !m_csvFile)
      openCsvLog();
  } else {
    closeCsvLog();
  }
  Q_EMIT csvLoggingChanged();
}

bool WizardController::openCsvLog()
{
  closeCsvLog();
  const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                          + QStringLiteral("/SerialAgent/csv");
  if (!QDir().mkpath(dirPath))
    return false;
  m_csvFilePath = dirPath + QStringLiteral("/session-%1.csv").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  auto f = std::make_unique<QFile>(m_csvFilePath);
  if (!f->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    m_csvFilePath.clear();
    return false;
  }
  QStringList header = {QStringLiteral("epoch_ms"), QStringLiteral("time")};
  QStringList headerNames;
  for (const auto& p : m_profile.points) headerNames << p.name;
  if (headerNames.isEmpty()) {
    for (const auto& rv : m_pointRows) headerNames << rv.toMap().value(QStringLiteral("name")).toString();
  }
  for (const auto& nameIn : headerNames) {
    QString name = nameIn;
    name.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    header.append(QStringLiteral("\"%1\"").arg(name));
  }
  QByteArray bytes = "\xEF\xBB\xBF" + (header.join(QLatin1Char(',')) + QLatin1Char('\n')).toUtf8();
  f->write(bytes);
  m_csvFile = std::move(f);
  Q_EMIT csvLoggingChanged();
  return true;
}

void WizardController::closeCsvLog()
{
  if (m_csvFile) {
    m_csvFile->flush();
    m_csvFile->close();
    m_csvFile.reset();
  }
}

void WizardController::refreshProfilesList()
{
  m_profiles = DeviceProfileStore::listProfiles();
  Q_EMIT profilesChanged();
}


void WizardController::setFlowControl(const QString& v)
{
  if (m_acquiring || m_serialConnected)
    return;
  if (v == QLatin1String("none") || v == QLatin1String("rtscts") || v == QLatin1String("xonxoff")) {
    m_profile.flowControl = v;
    Q_EMIT profileChanged();
  }
}

bool WizardController::setRawValue(const QString& key, const QVariant& value)
{
  if (key.isEmpty())
    return false;
  static const QStringList sessionKeys = {
    QStringLiteral("rxFrameGapMs"), QStringLiteral("echoFilterEnabled"), QStringLiteral("minBusIdleMs"),
    QStringLiteral("rs485Direction"), QStringLiteral("echoWindowMs"), QStringLiteral("rtsLeadMs"), QStringLiteral("rtsTrailMs")
  };
  if (m_serialConnected && sessionKeys.contains(key))
    return false; // bus timing/session params apply on next open; display & TX framing stay live
  m_profile.rawConfig.insert(key, value);
  Q_EMIT profileChanged();
  return true;
}

void WizardController::refreshSerialPorts()
{
  m_serialPortNames = availableSerialPorts();
  Q_EMIT serialPortsChanged();
}

void WizardController::addQuickPreset()
{
  QVariantMap p;
  p.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces).left(8));
  p.insert(QStringLiteral("name"), QStringLiteral("指令 %1").arg(m_profile.quickPresets.size() + 1));
  p.insert(QStringLiteral("text"), QStringLiteral("AA 55 00 00"));
  p.insert(QStringLiteral("inputMode"), m_profile.effectiveRawConfig().value(QStringLiteral("txInputMode")).toString());
  p.insert(QStringLiteral("enabled"), true);
  p.insert(QStringLiteral("bareSend"), false);
  m_profile.quickPresets.append(p);
  Q_EMIT quickPresetsChanged();
}

bool WizardController::updateQuickPreset(int index, const QString& key, const QVariant& value)
{
  if (index < 0 || index >= m_profile.quickPresets.size())
    return false;
  QVariantMap p = m_profile.quickPresets.at(index).toMap();
  p.insert(key, value);
  m_profile.quickPresets[index] = p;
  Q_EMIT quickPresetsChanged();
  return true;
}

bool WizardController::removeQuickPreset(int index)
{
  if (index < 0 || index >= m_profile.quickPresets.size())
    return false;
  m_profile.quickPresets.removeAt(index);
  Q_EMIT quickPresetsChanged();
  return true;
}

bool WizardController::moveQuickPreset(int from, int to)
{
  const int n = m_profile.quickPresets.size();
  if (from < 0 || from >= n || to < 0 || to >= n || from == to)
    return false;
  m_profile.quickPresets.move(from, to);
  Q_EMIT quickPresetsChanged();
  return true;
}

bool WizardController::importQuickPresets(const QString& pathOrUrl)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QFile f(localPath);
  if (!f.open(QIODevice::ReadOnly)) {
    m_statusText = QStringLiteral("无法读取指令库文件");
    Q_EMIT statusChanged();
    return false;
  }
  const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
  f.close();
  if (!doc.isArray()) {
    m_statusText = QStringLiteral("指令库文件须为 JSON 数组");
    Q_EMIT statusChanged();
    return false;
  }
  QVariantList next;
  for (const auto& v : doc.array()) {
    if (!v.isObject()) continue;
    QVariantMap p = v.toObject().toVariantMap();
    if (!p.contains(QStringLiteral("text")))
      continue;
    if (!p.contains(QStringLiteral("name")))
      p.insert(QStringLiteral("name"), QStringLiteral("导入指令"));
    if (!p.contains(QStringLiteral("inputMode")))
      p.insert(QStringLiteral("inputMode"), QStringLiteral("hex"));
    if (!p.contains(QStringLiteral("enabled")))
      p.insert(QStringLiteral("enabled"), true);
    next.append(p);
  }
  if (next.isEmpty()) {
    m_statusText = QStringLiteral("指令库文件中没有有效指令");
    Q_EMIT statusChanged();
    return false;
  }
  m_profile.quickPresets = next;
  Q_EMIT quickPresetsChanged();
  m_statusText = QStringLiteral("已导入 %1 条快捷指令").arg(next.size());
  Q_EMIT statusChanged();
  return true;
}

bool WizardController::exportQuickPresets(const QString& pathOrUrl)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QSaveFile f(localPath);
  if (!f.open(QIODevice::WriteOnly))
    return false;
  const QByteArray bytes = QJsonDocument(QJsonArray::fromVariantList(m_profile.quickPresets)).toJson(QJsonDocument::Indented);
  const bool ok = f.write(bytes) == bytes.size() && f.commit();
  m_statusText = ok ? QStringLiteral("快捷指令库已导出") : QStringLiteral("导出快捷指令失败");
  Q_EMIT statusChanged();
  return ok;
}

QByteArray WizardController::buildSerialFrameBytes(const QString& input, bool bareSend, QString* errorOut) const
{
  if (errorOut) errorOut->clear();
  const QVariantMap rc = m_profile.effectiveRawConfig();
  const QString mode = rc.value(QStringLiteral("txInputMode")).toString();
  QString err;
  const QByteArray payload = encodePayloadForMode(input, mode, rc.value(QStringLiteral("txEncoding")).toString(), &err);
  if (!err.isEmpty()) {
    if (errorOut) *errorOut = err;
    return {};
  }
  if (bareSend || (payload.isEmpty() && input.trimmed().isEmpty()))
    return payload;

  QByteArray header, tail;
  if (!parseHexInput(rc.value(QStringLiteral("txHeaderHex")).toString(), header, &err)
      || !parseHexInput(rc.value(QStringLiteral("txTailHex")).toString(), tail, &err)) {
    if (errorOut) *errorOut = QStringLiteral("组帧帧头或帧尾 hex 格式错误");
    return {};
  }
  const int ck = checksumTypeFromName(rc.value(QStringLiteral("txChecksum")).toString());
  return applySerialFraming(payload, header, tail, ck,
                            rc.value(QStringLiteral("txChecksumIncludeHeader")).toBool(),
                            rc.value(QStringLiteral("txCrcHiFirst")).toBool());
}

QString WizardController::buildFramePreview(const QString& input, bool bareSend)
{
  QString err;
  const QByteArray bytes = buildSerialFrameBytes(input, bareSend, &err);
  if (!err.isEmpty())
    return QStringLiteral("格式错误：%1").arg(err);
  return bytes.isEmpty() ? QStringLiteral("（空帧）") : QStringLiteral("%1（共 %2 字节）").arg(bytesToHexSpaced(bytes)).arg(bytes.size());
}

void WizardController::sendQuickPreset(int index)
{
  if (index < 0 || index >= m_profile.quickPresets.size())
    return;
  const QVariantMap p = m_profile.quickPresets.at(index).toMap();
  if (!m_serialSession || !m_serialConnected) {
    m_statusText = QStringLiteral("请先打开串口再发送快捷指令");
    Q_EMIT statusChanged();
    return;
  }
  QString err;
  const QVariantMap rc = m_profile.effectiveRawConfig();
  QByteArray payload = encodePayloadForMode(p.value(QStringLiteral("text")).toString(),
                                            p.value(QStringLiteral("inputMode")).toString(),
                                            rc.value(QStringLiteral("txEncoding")).toString(), &err);
  if (!err.isEmpty()) {
    m_statusText = QStringLiteral("指令「%1」编码失败：%2").arg(p.value(QStringLiteral("name")).toString(), err);
    Q_EMIT statusChanged();
    return;
  }
  QByteArray framed = payload;
  if (!p.value(QStringLiteral("bareSend")).toBool()) {
    QByteArray header, tail;
    parseHexInput(rc.value(QStringLiteral("txHeaderHex")).toString(), header, nullptr);
    parseHexInput(rc.value(QStringLiteral("txTailHex")).toString(), tail, nullptr);
    framed = applySerialFraming(payload, header, tail, checksumTypeFromName(rc.value(QStringLiteral("txChecksum")).toString()),
                                rc.value(QStringLiteral("txChecksumIncludeHeader")).toBool(),
                                rc.value(QStringLiteral("txCrcHiFirst")).toBool());
  }
  m_serialSession->postWrite(framed, QStringLiteral("preset"));
  m_statusText = QStringLiteral("已发送指令「%1」（%2 字节）").arg(p.value(QStringLiteral("name")).toString()).arg(framed.size());
  Q_EMIT statusChanged();
}

void WizardController::startBatchPresets(const QVariantList& indices)
{
  startSerialBatch(indices, m_profile.effectiveRawConfig().value(QStringLiteral("batchGapMs")).toInt());
}

void WizardController::addAutoReplyRule()
{
  QVariantMap r;
  r.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces).left(8));
  r.insert(QStringLiteral("enabled"), true);
  r.insert(QStringLiteral("matchType"), QStringLiteral("prefix"));
  r.insert(QStringLiteral("matchHex"), QStringLiteral("AA 01"));
  r.insert(QStringLiteral("replyHex"), QStringLiteral("AA 02"));
  r.insert(QStringLiteral("appendCrc16"), false);
  r.insert(QStringLiteral("delayMs"), 0);
  r.insert(QStringLiteral("hitCount"), 0);
  m_profile.autoReplyRules.append(r);
  Q_EMIT autoReplyRulesChanged();
  if (m_serialSession) m_serialSession->setAutoReplyRules(m_profile.autoReplyRules);
}

bool WizardController::updateAutoReplyRule(int index, const QString& key, const QVariant& value)
{
  if (index < 0 || index >= m_profile.autoReplyRules.size())
    return false;
  QVariantMap r = m_profile.autoReplyRules.at(index).toMap();
  r.insert(key, value);
  m_profile.autoReplyRules[index] = r;
  Q_EMIT autoReplyRulesChanged();
  if (m_serialSession) m_serialSession->setAutoReplyRules(m_profile.autoReplyRules);
  return true;
}

bool WizardController::removeAutoReplyRule(int index)
{
  if (index < 0 || index >= m_profile.autoReplyRules.size())
    return false;
  m_profile.autoReplyRules.removeAt(index);
  Q_EMIT autoReplyRulesChanged();
  if (m_serialSession) m_serialSession->setAutoReplyRules(m_profile.autoReplyRules);
  return true;
}

void WizardController::clearAutoReplyHits()
{
  QVariantList updated = m_profile.autoReplyRules;
  for (int i = 0; i < updated.size(); ++i) {
    QVariantMap r = updated.at(i).toMap();
    r.insert(QStringLiteral("hitCount"), 0);
    updated[i] = r;
  }
  m_profile.autoReplyRules = updated;
  if (m_serialSession) m_serialSession->clearRuleHits();
  Q_EMIT autoReplyRulesChanged();
}

void WizardController::teardownSerialSession()
{
  if (m_serialSession) {
    m_serialSession->stop();
    m_serialSession.reset();
  }
  m_serialConnected = false;
}

void WizardController::openSerialPort()
{
  if (m_acquiring) {
    m_statusText = QStringLiteral("请先停止周期采集再打开串口透传");
    Q_EMIT statusChanged();
    return;
  }
  const DeviceProfile prof = buildProfile();
  const QString vErr = prof.validate();
  if (!vErr.isEmpty()) {
    m_statusText = vErr;
    Q_EMIT statusChanged();
    return;
  }
  teardownSerialSession();
  m_serialRxRaw.clear();
  m_serialAllRaw.clear();
  m_serialRecentFrames.clear();
  m_serialLogLines.clear();

  auto sess = std::make_shared<SerialRawSession>();
  SerialRawCallbacks cbs;
  cbs.onOpened = [this](bool ok, const QString& m) { Q_EMIT internalSerialOpened(ok, m); };
  cbs.onClosed = [this](const QString& m) { Q_EMIT internalSerialClosed(m); };
  cbs.onRxFrame = [this](const QByteArray& f) { Q_EMIT internalSerialRx(f); };
  cbs.onTxSent = [this](const QByteArray& b, const QString& t) { Q_EMIT internalSerialTx(b, t); };
  cbs.onStats = [this](const QVariantMap& s) { Q_EMIT internalSerialStats(s); };

  sess->setAutoReplyRules(prof.autoReplyRules);
  m_serialSession = sess;
  sess->start(prof, cbs);
  m_statusText = QStringLiteral("正在打开串口 %1...").arg(prof.port);
  Q_EMIT statusChanged();
}

void WizardController::closeSerialPort()
{
  const bool had = m_serialSession != nullptr;
  teardownSerialSession();
  flushSerialConsoleLines();
  if (had || m_serialConnected) {
    m_statusText = QStringLiteral("串口透传已关闭");
    Q_EMIT statusChanged();
  }
  m_serialConnected = false;
  Q_EMIT serialStateChanged();
}

void WizardController::postRtsDtr(bool rtsOn, bool dtrOn)
{
  m_profile.rawConfig.insert(QStringLiteral("rtsOn"), rtsOn);
  m_profile.rawConfig.insert(QStringLiteral("dtrOn"), dtrOn);
  Q_EMIT profileChanged();
  if (m_serialSession)
    m_serialSession->postSetPins(rtsOn, dtrOn);
}

bool WizardController::sendSerialText(const QString& input, bool bareSend)
{
  if (!m_serialSession || !m_serialConnected) {
    m_statusText = QStringLiteral("请先打开串口再发送数据");
    Q_EMIT statusChanged();
    return false;
  }
  QString err;
  const QByteArray bytes = buildSerialFrameBytes(input, bareSend, &err);
  if (!err.isEmpty() || bytes.isEmpty()) {
    m_statusText = !err.isEmpty() ? QStringLiteral("发送取消：%1").arg(err) : QStringLiteral("发送内容为空，未发送");
    Q_EMIT statusChanged();
    return false;
  }
  m_serialSession->postWrite(bytes);
  m_statusText = QStringLiteral("已投递发送 %1 字节").arg(bytes.size());
  Q_EMIT statusChanged();
  return true;
}

void WizardController::startSerialTimer(const QString& input, int intervalMs, int count, bool bareSend)
{
  if (!m_serialSession || !m_serialConnected) {
    m_statusText = QStringLiteral("请先打开串口再开启定时发送");
    Q_EMIT statusChanged();
    return;
  }
  QString err;
  const QByteArray bytes = buildSerialFrameBytes(input, bareSend, &err);
  if (!err.isEmpty() || bytes.isEmpty()) {
    m_statusText = QStringLiteral("定时帧内容无效：%1").arg(err.isEmpty() ? QStringLiteral("内容为空") : err);
    Q_EMIT statusChanged();
    return;
  }
  m_serialSession->startTimer(bytes, qMax(10, intervalMs), qMax(0, count));
  m_statusText = QStringLiteral("已开启定时发送（周期 %1 ms）").arg(qMax(10, intervalMs));
  Q_EMIT statusChanged();
}

void WizardController::stopSerialTimer()
{
  if (m_serialSession) m_serialSession->stopTimer();
  m_statusText = QStringLiteral("已停止定时发送");
  Q_EMIT statusChanged();
}

void WizardController::startSerialBatch(const QVariantList& indices, int gapMs)
{
  if (!m_serialSession || !m_serialConnected) {
    m_statusText = QStringLiteral("请先打开串口再执行批量发送");
    Q_EMIT statusChanged();
    return;
  }
  QVariantList targets;
  if (indices.isEmpty()) {
    for (int i = 0; i < m_profile.quickPresets.size(); ++i) {
      if (m_profile.quickPresets.at(i).toMap().value(QStringLiteral("enabled")).toBool())
        targets.append(i);
    }
  } else {
    targets = indices;
  }
  const QVariantMap rc = m_profile.effectiveRawConfig();
  QVector<QByteArray> frames;
  for (const auto& tv : targets) {
    const int idx = tv.toInt();
    if (idx < 0 || idx >= m_profile.quickPresets.size())
      continue;
    const QVariantMap p = m_profile.quickPresets.at(idx).toMap();
    QString err;
    const QByteArray payload = encodePayloadForMode(p.value(QStringLiteral("text")).toString(),
                                                    p.value(QStringLiteral("inputMode")).toString(),
                                                    rc.value(QStringLiteral("txEncoding")).toString(), &err);
    if (!err.isEmpty() || payload.isEmpty()) {
      m_statusText = QStringLiteral("批量发送中止：指令「%1」内容无效或为空").arg(p.value(QStringLiteral("name")).toString());
      Q_EMIT statusChanged();
      return;
    }
    QByteArray framed = payload;
    if (!p.value(QStringLiteral("bareSend")).toBool()) {
      QByteArray header, tail;
      parseHexInput(rc.value(QStringLiteral("txHeaderHex")).toString(), header, nullptr);
      parseHexInput(rc.value(QStringLiteral("txTailHex")).toString(), tail, nullptr);
      framed = applySerialFraming(payload, header, tail, checksumTypeFromName(rc.value(QStringLiteral("txChecksum")).toString()),
                                  rc.value(QStringLiteral("txChecksumIncludeHeader")).toBool(),
                                  rc.value(QStringLiteral("txCrcHiFirst")).toBool());
    }
    frames.append(framed);
  }
  if (frames.isEmpty()) {
    m_statusText = QStringLiteral("没有可批量发送的启用指令");
    Q_EMIT statusChanged();
    return;
  }
  m_serialSession->startBatch(frames, qBound(0, gapMs, 60000));
  m_statusText = QStringLiteral("已开始批量发送 %1 条指令（间隔 %2 ms）").arg(frames.size()).arg(gapMs);
  Q_EMIT statusChanged();
}

void WizardController::stopSerialBatch()
{
  if (m_serialSession) m_serialSession->stopBatch();
  m_statusText = QStringLiteral("已停止批量发送");
  Q_EMIT statusChanged();
}

void WizardController::queueSerialConsoleLine(const QString& line)
{
  m_pendingConsoleLines.append(line);
  m_serialLogLines.append(line);
  while (m_serialLogLines.size() > 5000)
    m_serialLogLines.removeFirst();
  if (m_serialFlushTimer && !m_serialFlushTimer->isActive())
    m_serialFlushTimer->start();
}

void WizardController::flushSerialConsoleLines()
{
  if (m_pendingConsoleLines.isEmpty())
    return;
  const QString batch = m_pendingConsoleLines.join(QLatin1Char('\n')) + QLatin1Char('\n');
  m_pendingConsoleLines.clear();
  Q_EMIT rawTrafficLogged(batch);
}

void WizardController::handleSerialFrameRecord(const QByteArray& bytes, bool isTx, const QString& tag)
{
  if (bytes.isEmpty())
    return;
  m_serialAllRaw.append(bytes);
  if (!isTx)
    m_serialRxRaw.append(bytes);
  constexpr int kMaxRawBuf = 1024 * 1024;
  while (m_serialAllRaw.size() > kMaxRawBuf) m_serialAllRaw.remove(0, qMin(4096, m_serialAllRaw.size()));
  while (m_serialRxRaw.size() > kMaxRawBuf) m_serialRxRaw.remove(0, qMin(4096, m_serialRxRaw.size()));

  const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
  QVariantMap rec;
  rec.insert(QStringLiteral("time"), ts);
  rec.insert(QStringLiteral("dir"), isTx ? QStringLiteral("TX") : QStringLiteral("RX"));
  rec.insert(QStringLiteral("hex"), bytesToHexSpaced(bytes.left(256)));
  m_serialRecentFrames.append(rec);
  while (m_serialRecentFrames.size() > 80)
    m_serialRecentFrames.removeFirst();

  const QVariantMap rc = m_profile.effectiveRawConfig();
  const bool hexMode = rc.value(QStringLiteral("rxHex")).toBool();
  const QString enc = rc.value(QStringLiteral("rxEncoding")).toString();
  const QString body = decodeBytesForDisplay(bytes, enc, isTx ? true : hexMode);
  QString tagLabel = isTx ? QStringLiteral("TX ›") : QStringLiteral("RX ‹");
  if (isTx && tag == QLatin1String("timer")) tagLabel = QStringLiteral("TX › [定时]");
  else if (isTx && tag == QLatin1String("batch")) tagLabel = QStringLiteral("TX › [批量]");
  else if (isTx && tag == QLatin1String("reply")) tagLabel = QStringLiteral("TX › [自动应答]");
  else if (isTx && tag == QLatin1String("preset")) tagLabel = QStringLiteral("TX › [指令库]");
  queueSerialConsoleLine(QStringLiteral("[%1] %2 %3").arg(ts, tagLabel, body));
}

bool WizardController::saveSerialRawBin(const QString& pathOrUrl, bool includeTx)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QSaveFile f(localPath);
  const QByteArray& data = includeTx ? m_serialAllRaw : m_serialRxRaw;
  if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
    m_statusText = QStringLiteral("保存原始二进制失败：%1").arg(f.errorString());
    Q_EMIT statusChanged();
    return false;
  }
  m_statusText = QStringLiteral("已保存原始字节文件（%1 字节）").arg(data.size());
  Q_EMIT statusChanged();
  return true;
}

bool WizardController::exportSerialLogText(const QString& pathOrUrl)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QSaveFile f(localPath);
  const QByteArray data = (m_serialLogLines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
  if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
    m_statusText = QStringLiteral("导出日志失败：%1").arg(f.errorString());
    Q_EMIT statusChanged();
    return false;
  }
  m_statusText = QStringLiteral("已导出带时间戳日志");
  Q_EMIT statusChanged();
  return true;
}

QString WizardController::recentSerialHexForAi() const
{
  QStringList lines;
  const int start = qMax(0, m_serialRecentFrames.size() - 20);
  for (int i = start; i < m_serialRecentFrames.size(); ++i) {
    const QVariantMap m = m_serialRecentFrames.at(i).toMap();
    lines.append(QStringLiteral("[%1] %2 %3").arg(m.value(QStringLiteral("time")).toString(),
                                                  m.value(QStringLiteral("dir")).toString(),
                                                  m.value(QStringLiteral("hex")).toString()));
  }
  return lines.join(QLatin1Char('\n')).left(2400);
}

} // namespace Sa
