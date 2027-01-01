/*
 * SerialAgent — Gear worker session implementation (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "GearSession.h"
#include "GearFfi.h"
#include "GearLibrary.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace Sa {

GearSession::GearSession()
  : m_threadId(std::this_thread::get_id()),
    m_outBuf(256 * 1024),
    m_resBuf(2 * 1024 * 1024),
    m_pollBuf(256 * 1024)
{
}

GearSession::~GearSession()
{
  unload();
}

bool GearSession::checkThread(QString* err) const
{
  if (std::this_thread::get_id() != m_threadId) {
    if (err) *err = QStringLiteral("Gear 沙箱实例跨线程调用被拒绝（违反单线程宿主契约）");
    return false;
  }
  return true;
}

qint64 GearSession::nowUnixMs() const
{
  return QDateTime::currentMSecsSinceEpoch();
}

bool GearSession::openGear(const DeviceProfile& prof, bool openHardware, QString* errorOut)
{
  unload();
  m_threadId = std::this_thread::get_id();
  m_prof = prof;

  QByteArray wasm;
  int resolvedVer = 0;
  QString err;
  if (!GearLibrary::loadWasmBytes(prof.gearId, prof.gearVersionCode, wasm, resolvedVer, &err)) {
    if (errorOut) *errorOut = err;
    return false;
  }

  m_outBuf.assign(256 * 1024, 0);
  m_resBuf.assign(2 * 1024 * 1024, 0);
  m_pollBuf.assign(256 * 1024, 0);

  uint8_t metaBuf[8192];
  uint32_t metaNeeded = 0;
  const int64_t h = sa_gear_load(reinterpret_cast<const uint8_t*>(wasm.constData()),
                                 static_cast<uint32_t>(wasm.size()),
                                 metaBuf, sizeof(metaBuf) - 1, &metaNeeded);
  if (h <= 0) {
    const char* e = sa_gear_last_error();
    if (errorOut) *errorOut = QStringLiteral("Gear 沙箱加载失败：%1").arg(e ? QString::fromUtf8(e) : QStringLiteral("未知错误"));
    return false;
  }

  m_handle = h;
  m_resolvedVersion = resolvedVer;
  const int mlen = static_cast<int>(qMin<uint32_t>(metaNeeded, sizeof(metaBuf) - 1));
  m_meta = QJsonDocument::fromJson(QByteArray(reinterpret_cast<const char*>(metaBuf), mlen)).object().toVariantMap();
  m_gearTimerMs = m_meta.value(QStringLiteral("timerMs")).toLongLong(0);

  m_hardwareOpen = false;
  if (openHardware) {
    if (prof.transport == QLatin1String("serial") && prof.port.trimmed().isEmpty()) {
      if (errorOut) *errorOut = QStringLiteral("未选择串口（离线模式请关闭硬件连接或使用回放试采）");
      unload();
      return false;
    }
    if (!m_channel.open(prof, &err, 1500)) {
      if (errorOut) *errorOut = QStringLiteral("Gear 数据源通道打开失败：%1").arg(err);
      unload();
      return false;
    }
    m_hardwareOpen = true;
  }
  return true;
}

void GearSession::unload()
{
  if (m_handle != 0) {
    sa_gear_unload(m_handle);
    m_handle = 0;
  }
  m_channel.close();
  m_hardwareOpen = false;
  m_meta.clear();
}

GearCallOutput GearSession::feedBytes(const QByteArray& rx)
{
  GearCallOutput out;
  QString terr;
  if (!checkThread(&terr)) {
    out.error = terr;
    return out;
  }
  if (m_handle == 0) {
    out.error = QStringLiteral("Gear 沙箱未加载");
    return out;
  }

  QElapsedTimer t;
  t.start();
  uint32_t outLen = 0, resLen = 0;
  const int32_t rc = sa_gear_feed(m_handle,
                                  reinterpret_cast<const uint8_t*>(rx.constData()),
                                  static_cast<uint32_t>(rx.size()),
                                  m_outBuf.data(), static_cast<uint32_t>(m_outBuf.size()), &outLen,
                                  m_resBuf.data(), static_cast<uint32_t>(m_resBuf.size()), &resLen);
  out.elapsedMs = t.nsecsElapsed() / 1000000.0;

  if (rc < 0) {
    const char* e = sa_gear_last_error();
    out.error = e ? QString::fromUtf8(e) : QStringLiteral("Gear 执行异常");
    return out;
  }

  out.ok = true;
  out.produced = (rc > 0);
  if (outLen > 0 && outLen <= m_outBuf.size())
    out.outBytes = QByteArray(reinterpret_cast<const char*>(m_outBuf.data()), static_cast<int>(outLen));
  if (resLen > 0 && resLen <= m_resBuf.size())
    out.json = QString::fromUtf8(reinterpret_cast<const char*>(m_resBuf.data()), static_cast<int>(resLen));
  return out;
}

GearCallOutput GearSession::pollTick(qint64 nowMs)
{
  GearCallOutput out;
  QString terr;
  if (!checkThread(&terr)) {
    out.error = terr;
    return out;
  }
  if (m_handle == 0) {
    out.error = QStringLiteral("Gear 沙箱未加载");
    return out;
  }

  QElapsedTimer t;
  t.start();
  uint32_t len = 0;
  const int32_t rc = sa_gear_poll(m_handle, nowMs, m_pollBuf.data(),
                                  static_cast<uint32_t>(m_pollBuf.size()), &len);
  out.elapsedMs = t.nsecsElapsed() / 1000000.0;
  if (rc < 0) {
    const char* e = sa_gear_last_error();
    out.error = e ? QString::fromUtf8(e) : QStringLiteral("Gear poll 执行异常");
    return out;
  }

  out.ok = true;
  out.produced = (rc > 0 && len > 0 && len <= m_pollBuf.size());
  if (out.produced) {
    QByteArray bytes(reinterpret_cast<const char*>(m_pollBuf.data()), static_cast<int>(len));
    const QByteArray trimmed = bytes.trimmed();
    if (trimmed.startsWith('{') || trimmed.startsWith('[')) {
      out.json = QString::fromUtf8(bytes);
    } else {
      out.rawPoll = bytes;
      out.outBytes = bytes;
    }
  }
  return out;
}

bool GearSession::drainChannel(int firstByteWaitMs, int quietMs, QByteArray& rxOut)
{
  rxOut.clear();
  if (!hasChannel())
    return false;
  QByteArray first = m_channel.readRaw(65536, firstByteWaitMs);
  if (first.isEmpty())
    return false;
  rxOut.append(first);
  while (rxOut.size() < 65536) {
    QByteArray more = m_channel.readRaw(qMin(65536, 65536 - rxOut.size()), quietMs);
    if (more.isEmpty())
      break;
    rxOut.append(more);
  }
  return true;
}

bool GearSession::writeChannel(const QByteArray& data)
{
  if (data.isEmpty() || !hasChannel())
    return true;
  QString err;
  return m_channel.writeRaw(data, &err);
}

namespace {

void appendSampleFromObject(const QJsonObject& o, QList<GearPointSample>& list)
{
  QString tag = o.value(QStringLiteral("tag")).toString();
  if (tag.isEmpty())
    tag = o.value(QStringLiteral("name")).toString();
  if (tag.isEmpty())
    return;
  QVariant v = o.value(QStringLiteral("v")).toVariant();
  if (!v.isValid() || o.value(QStringLiteral("v")).isUndefined())
    v = o.value(QStringLiteral("value")).toVariant();
  GearPointSample s;
  s.tag = tag;
  s.unit = o.value(QStringLiteral("unit")).toString();
  s.isNumeric = v.canConvert<double>() && !v.toString().isEmpty() && v.userType() != QMetaType::Bool;
  if (v.userType() == QMetaType::Bool) {
    s.isNumeric = true;
    s.numeric = v.toBool() ? 1.0 : 0.0;
    s.value = v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
  } else if (s.isNumeric) {
    s.numeric = v.toDouble();
    s.value = QString::number(s.numeric, 'f', o.contains(QStringLiteral("decimals")) ? o.value(QStringLiteral("decimals")).toInt(2) : 2);
  } else {
    s.value = v.toString();
  }
  list.append(s);
}

} // namespace

QList<GearPointSample> GearSession::parsePointsFromJson(const QString& jsonText)
{
  QList<GearPointSample> list;
  const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8());
  if (doc.isNull())
    return list;

  if (doc.isArray()) {
    for (const auto& v : doc.array()) {
      if (v.isObject())
        appendSampleFromObject(v.toObject(), list);
    }
    return list;
  }

  const QJsonObject root = doc.object();
  const QJsonArray values = root.value(QStringLiteral("values")).toArray();
  const QJsonArray bits = root.value(QStringLiteral("bits")).toArray();
  if (!values.isEmpty() || !bits.isEmpty() || root.contains(QStringLiteral("values")) || root.contains(QStringLiteral("bits"))) {
    for (const auto& v : values) {
      if (v.isObject()) appendSampleFromObject(v.toObject(), list);
    }
    for (const auto& v : bits) {
      if (v.isObject()) appendSampleFromObject(v.toObject(), list);
    }
    return list;
  }

  for (auto it = root.begin(); it != root.end(); ++it) {
    if (it.value().isObject() || it.value().isArray() || it.value().isNull())
      continue;
    QJsonObject wrap;
    wrap.insert(QStringLiteral("tag"), it.key());
    wrap.insert(QStringLiteral("v"), it.value());
    appendSampleFromObject(wrap, list);
  }
  return list;
}

} // namespace Sa
