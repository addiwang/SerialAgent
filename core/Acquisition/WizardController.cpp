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
#include <QUrl>
#include <QTimer>

#include "ModbusSession.h"

namespace Sa {

namespace {

struct ProbeBundle {
  bool ok = false;
  QString status;
  QVariantList rows;
  QString txHex;
  QString rxHex;
  QString logText;
};

ProbeBundle runProbeWorker(const DeviceProfile& prof)
{
  ProbeBundle b;
  ModbusSession session;
  QString openErr;
  if (!session.open(prof, &openErr, 1800)) {
    b.status = QStringLiteral("连接失败：%1").arg(openErr);
    b.logText = QStringLiteral("[连接失败] %1\n").arg(openErr);
    return b;
  }

  QStringList errs;
  const int timeoutMs = qBound(250, prof.pollIntervalMs * 2, 1500);
  for (const auto& pt : prof.points) {
    const auto r = session.readPoint(pt, prof.unitId, timeoutMs);
    QVariantMap row;
    row.insert(QStringLiteral("name"), pt.name);
    row.insert(QStringLiteral("address"), pt.address);
    row.insert(QStringLiteral("unit"), pt.unit);
    if (r.ok) {
      row.insert(QStringLiteral("value"), r.text);
      row.insert(QStringLiteral("raw"), r.rawHex);
      row.insert(QStringLiteral("status"), QStringLiteral("正常"));
    } else {
      row.insert(QStringLiteral("value"), QStringLiteral("—"));
      row.insert(QStringLiteral("raw"), QString());
      row.insert(QStringLiteral("status"), r.error);
      errs.append(QStringLiteral("%1: %2").arg(pt.name, r.error));
    }
    b.txHex = r.txHex;
    b.rxHex = r.rxHex;
    b.logText += QStringLiteral("TX %1\n").arg(r.txHex);
    b.logText += QStringLiteral("RX %1 (%2)\n").arg(r.rxHex, r.ok ? r.text : r.error);
    b.rows.append(row);
  }
  session.close();

  const int okCount = prof.points.size() - errs.size();
  b.ok = okCount > 0;
  if (b.ok) {
    b.status = errs.isEmpty() ? QStringLiteral("试采成功：%1 个点位读取正常").arg(okCount)
                              : QStringLiteral("部分点位成功（%1/%2）").arg(okCount).arg(prof.points.size());
  } else {
    b.status = errs.isEmpty() ? QStringLiteral("试采失败") : errs.join(QStringLiteral("；"));
  }
  return b;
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

  if (qApp) {
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
      stopAcquisition();
    });
  }

  refreshProfilesList();
}

WizardController::~WizardController()
{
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
  m_profile.protocol = (t == 1) ? QStringLiteral("modbus-tcp") : QStringLiteral("modbus-rtu");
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
void WizardController::setProtocol(const QString& v) { if (!m_acquiring && (v == QLatin1String("modbus-rtu") || v == QLatin1String("modbus-tcp"))) { m_profile.protocol = v; Q_EMIT profileChanged(); } }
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
    const ProbeBundle b = runProbeWorker(prof);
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
    *bundle = runProbeWorker(prof);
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

  if (m_csvLogging)
    openCsvLog();

  m_acqStop.store(false);
  m_acquiring = true;
  m_statusText = QStringLiteral("正在连接并启动周期采集...");
  m_histories.assign(prof.points.size(), {});
  rebuildCurveValues();
  Q_EMIT acquiringChanged();
  Q_EMIT curveValuesChanged();
  Q_EMIT statusChanged();

  m_acqThread = std::thread([this, prof]() {
    ModbusSession session;
    QString openErr;
    if (!session.open(prof, &openErr, 2000)) {
      Q_EMIT internalAcquireEnded(QStringLiteral("采集连接失败：%1").arg(openErr));
      return;
    }
    Q_EMIT rawTrafficLogged(QStringLiteral("--- 采集会话已连接 ---\n"));

    const int timeoutMs = qBound(250, prof.pollIntervalMs, 1500);
    while (!m_acqStop.load()) {
      QElapsedTimer cycleTimer;
      cycleTimer.start();
      QVariantList rows;
      QVariantList values;
      int okCount = 0;
      QString logBuf;

      for (const auto& pt : prof.points) {
        if (m_acqStop.load())
          break;
        const auto r = session.readPoint(pt, prof.unitId, timeoutMs);
        QVariantMap m;
        m.insert(QStringLiteral("name"), pt.name);
        m.insert(QStringLiteral("unit"), pt.unit);
        m.insert(QStringLiteral("address"), pt.address);
        if (r.ok) {
          m.insert(QStringLiteral("value"), r.text);
          m.insert(QStringLiteral("raw"), r.rawHex);
          m.insert(QStringLiteral("status"), QStringLiteral("正常"));
          ++okCount;
        } else {
          m.insert(QStringLiteral("value"), QStringLiteral("—"));
          m.insert(QStringLiteral("raw"), QString());
          m.insert(QStringLiteral("status"), r.error);
        }
        values.append(r.ok ? QVariant(r.value) : QVariant());
        rows.append(m);
        logBuf += QStringLiteral("TX %1 | RX %2 (%3)\n").arg(r.txHex, r.rxHex, r.ok ? r.text : r.error);
      }

      if (!logBuf.isEmpty())
        Q_EMIT rawTrafficLogged(logBuf);
      if (!m_acqStop.load() && !rows.isEmpty())
        Q_EMIT internalPollRows(rows, values, okCount, static_cast<int>(prof.points.size()));

      const int remaining = prof.pollIntervalMs - static_cast<int>(cycleTimer.elapsed());
      int slept = 0;
      while (slept < remaining && !m_acqStop.load()) {
        const int slice = (remaining - slept) > 20 ? 20 : (remaining - slept);
        QThread::msleep(static_cast<unsigned long>(slice > 0 ? slice : 1));
        slept += slice;
      }
    }
    session.close();
    Q_EMIT internalAcquireEnded(QStringLiteral("已停止采集"));
  });
}

void WizardController::stopAcquisition()
{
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
  if (m_histories.size() != static_cast<size_t>(m_profile.points.size()))
    m_histories.assign(m_profile.points.size(), {});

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
  for (const auto& p : m_profile.points) {
    QString name = p.name;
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

} // namespace Sa
