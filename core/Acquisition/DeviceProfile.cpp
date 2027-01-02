/*
 * SerialAgent — Two-layer asset model (DeviceProfile) (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "DeviceProfile.h"
#include "SerialFrameCodec.h"

#include <cmath>
#include <cstring>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include "Core/DataModel/Frame.h"

namespace Sa {

int PointDef::registerCount() const
{
  if (functionCode == 1 || functionCode == 2)
    return 1;
  if (dataType == QLatin1String("UINT32") || dataType == QLatin1String("INT32")
      || dataType == QLatin1String("FLOAT32"))
    return 2;
  return 1;
}

QJsonObject PointDef::toJson() const
{
  QJsonObject o;
  o.insert(QStringLiteral("name"), name);
  o.insert(QStringLiteral("function"), functionCode);
  o.insert(QStringLiteral("address"), address);
  o.insert(QStringLiteral("dataType"), dataType);
  o.insert(QStringLiteral("byteOrder"), byteOrder);
  o.insert(QStringLiteral("scale"), scale);
  o.insert(QStringLiteral("offset"), offset);
  o.insert(QStringLiteral("unit"), unit);
  o.insert(QStringLiteral("decimals"), decimals);
  return o;
}

bool PointDef::fromJson(const QJsonObject& o, PointDef& out)
{
  if (o.isEmpty())
    return false;
  PointDef p;
  p.name        = o.value(QStringLiteral("name")).toString(p.name);
  p.functionCode = o.value(QStringLiteral("function")).toInt(p.functionCode);
  p.address     = o.value(QStringLiteral("address")).toInt(p.address);
  p.dataType    = o.value(QStringLiteral("dataType")).toString(p.dataType);
  p.byteOrder   = o.value(QStringLiteral("byteOrder")).toString(p.byteOrder);
  p.scale       = o.value(QStringLiteral("scale")).toDouble(p.scale);
  p.offset      = o.value(QStringLiteral("offset")).toDouble(p.offset);
  p.unit        = o.value(QStringLiteral("unit")).toString(p.unit);
  p.decimals    = o.value(QStringLiteral("decimals")).toInt(p.decimals);
  if (!validatePointDef(p, nullptr))
    return false;
  out = p;
  return true;
}

bool validatePointDef(const PointDef& p, QString* err)
{
  auto fail = [&](const QString& m) { if (err) *err = m; return false; };
  if (p.name.trimmed().isEmpty())
    return fail(QStringLiteral("点位名称不能为空"));
  if (p.functionCode < 1 || p.functionCode > 4)
    return fail(QStringLiteral("点位「%1」功能码须为 1–4").arg(p.name));
  if (p.address < 0 || p.address > 65535)
    return fail(QStringLiteral("点位「%1」地址须在 0–65535").arg(p.name));
  const QString dt = p.dataType.toUpper();
  if (dt != QLatin1String("UINT16") && dt != QLatin1String("INT16") && dt != QLatin1String("UINT32")
      && dt != QLatin1String("INT32") && dt != QLatin1String("FLOAT32"))
    return fail(QStringLiteral("点位「%1」数据类型不支持：%2").arg(p.name, p.dataType));
  const QString bo = p.byteOrder.toUpper();
  if (bo != QLatin1String("ABCD") && bo != QLatin1String("CDAB") && bo != QLatin1String("BADC") && bo != QLatin1String("DCBA"))
    return fail(QStringLiteral("点位「%1」字节序不支持：%2").arg(p.name, p.byteOrder));
  if (p.address + p.registerCount() - 1 > 65535)
    return fail(QStringLiteral("点位「%1」地址区间超出 65535").arg(p.name));
  if (p.decimals < 0 || p.decimals > 6)
    return fail(QStringLiteral("点位「%1」小数位须在 0–6").arg(p.name));
  return true;
}

QJsonObject DeviceProfile::toJson() const
{
  QJsonObject o;
  o.insert(QStringLiteral("schemaVersion"), schemaVersion);
  o.insert(QStringLiteral("id"), id);
  o.insert(QStringLiteral("name"), name);
  o.insert(QStringLiteral("transport"), transport);
  QJsonObject s;
  s.insert(QStringLiteral("port"), port);
  s.insert(QStringLiteral("baudRate"), baudRate);
  s.insert(QStringLiteral("dataBits"), dataBits);
  s.insert(QStringLiteral("parity"), parity);
  s.insert(QStringLiteral("stopBits"), stopBits);
  s.insert(QStringLiteral("rs485HalfDuplex"), rs485HalfDuplex);
  o.insert(QStringLiteral("serial"), s);
  QJsonObject n;
  n.insert(QStringLiteral("host"), host);
  n.insert(QStringLiteral("port"), tcpPort);
  o.insert(QStringLiteral("network"), n);
  o.insert(QStringLiteral("protocol"), protocol);
  o.insert(QStringLiteral("unitId"), unitId);
  o.insert(QStringLiteral("pollIntervalMs"), pollIntervalMs);
  o.insert(QStringLiteral("gearId"), gearId);
  o.insert(QStringLiteral("gearVersionCode"), gearVersionCode);
  o.insert(QStringLiteral("gearPollWritesSerial"), gearPollWritesSerial);
  o.insert(QStringLiteral("groupGap"), groupGap);
  o.insert(QStringLiteral("interFrameDelayMs"), interFrameDelayMs);
  o.insert(QStringLiteral("flowControl"), flowControl);
  o.insert(QStringLiteral("rawConfig"), QJsonObject::fromVariantMap(rawConfig));
  QJsonArray qp, ar;
  for (const auto& v : quickPresets) qp.append(QJsonObject::fromVariantMap(v.toMap()));
  for (const auto& v : autoReplyRules) ar.append(QJsonObject::fromVariantMap(v.toMap()));
  o.insert(QStringLiteral("quickPresets"), qp);
  o.insert(QStringLiteral("autoReplyRules"), ar);
  QJsonArray arr;
  for (const auto& pt : points)
    arr.append(pt.toJson());
  o.insert(QStringLiteral("points"), arr);
  return o;
}

bool DeviceProfile::fromJson(const QJsonObject& o, DeviceProfile& out)
{
  if (o.isEmpty())
    return false;
  DeviceProfile p;
  p.schemaVersion = o.value(QStringLiteral("schemaVersion")).toString(p.schemaVersion);
  p.id            = o.value(QStringLiteral("id")).toString();
  p.name          = o.value(QStringLiteral("name")).toString(p.name);
  p.transport     = o.value(QStringLiteral("transport")).toString(p.transport);
  const auto s    = o.value(QStringLiteral("serial")).toObject();
  p.port          = s.value(QStringLiteral("port")).toString();
  p.baudRate      = s.value(QStringLiteral("baudRate")).toInt(9600);
  p.dataBits      = s.value(QStringLiteral("dataBits")).toInt(8);
  p.parity        = s.value(QStringLiteral("parity")).toString(QStringLiteral("None"));
  p.stopBits      = s.value(QStringLiteral("stopBits")).toInt(1);
  p.rs485HalfDuplex = s.value(QStringLiteral("rs485HalfDuplex")).toBool(true);
  const auto n    = o.value(QStringLiteral("network")).toObject();
  p.host          = n.value(QStringLiteral("host")).toString(p.host);
  p.tcpPort       = n.value(QStringLiteral("port")).toInt(502);
  p.protocol      = o.value(QStringLiteral("protocol")).toString(p.protocol);
  p.unitId        = o.value(QStringLiteral("unitId")).toInt(1);
  p.pollIntervalMs = o.value(QStringLiteral("pollIntervalMs")).toInt(500);
  p.gearId        = o.value(QStringLiteral("gearId")).toString();
  p.gearVersionCode = o.value(QStringLiteral("gearVersionCode")).toInt(0);
  p.gearPollWritesSerial = o.value(QStringLiteral("gearPollWritesSerial")).toBool(false);
  p.groupGap      = o.value(QStringLiteral("groupGap")).toInt(16);
  p.interFrameDelayMs = o.value(QStringLiteral("interFrameDelayMs")).toInt(-1);
  p.flowControl   = o.value(QStringLiteral("flowControl")).toString(QStringLiteral("none"));
  p.rawConfig     = o.value(QStringLiteral("rawConfig")).toObject().toVariantMap();
  p.quickPresets.clear();
  for (const auto& v : o.value(QStringLiteral("quickPresets")).toArray())
    p.quickPresets.append(v.toObject().toVariantMap());
  p.autoReplyRules.clear();
  for (const auto& v : o.value(QStringLiteral("autoReplyRules")).toArray())
    p.autoReplyRules.append(v.toObject().toVariantMap());
  p.points.clear();
  const auto arr = o.value(QStringLiteral("points")).toArray();
  for (const auto& v : arr) {
    PointDef pt;
    if (PointDef::fromJson(v.toObject(), pt))
      p.points.append(pt);
  }
  if (p.transport != QLatin1String("serial") && p.transport != QLatin1String("tcp"))
    return false;
  out = p;
  return true;
}

QVariantMap DeviceProfile::effectiveRawConfig() const
{
  QVariantMap m;
  m.insert(QStringLiteral("rxHex"), true);
  m.insert(QStringLiteral("rxEncoding"), QStringLiteral("UTF-8"));
  m.insert(QStringLiteral("rxFrameGapMs"), -1);
  m.insert(QStringLiteral("txInputMode"), QStringLiteral("hex"));
  m.insert(QStringLiteral("txEncoding"), QStringLiteral("UTF-8"));
  m.insert(QStringLiteral("txHeaderHex"), QString());
  m.insert(QStringLiteral("txTailHex"), QString());
  m.insert(QStringLiteral("txChecksum"), QStringLiteral("none"));
  m.insert(QStringLiteral("txChecksumIncludeHeader"), true);
  m.insert(QStringLiteral("txCrcHiFirst"), false);
  m.insert(QStringLiteral("timerIntervalMs"), 1000);
  m.insert(QStringLiteral("timerCount"), 0);
  m.insert(QStringLiteral("batchGapMs"), 50);
  m.insert(QStringLiteral("echoFilterEnabled"), protocol == QLatin1String("serial-485"));
  m.insert(QStringLiteral("echoWindowMs"), 50);
  m.insert(QStringLiteral("minBusIdleMs"), -1);
  m.insert(QStringLiteral("rs485Direction"), QStringLiteral("auto"));
  m.insert(QStringLiteral("rtsLeadMs"), 2);
  m.insert(QStringLiteral("rtsTrailMs"), 2);
  m.insert(QStringLiteral("rtsOn"), false);
  m.insert(QStringLiteral("dtrOn"), false);
  for (auto it = rawConfig.begin(); it != rawConfig.end(); ++it)
    m.insert(it.key(), it.value());
  return m;
}

int DeviceProfile::effectiveInterFrameDelayMs() const
{
  if (interFrameDelayMs >= 0)
    return interFrameDelayMs;
  if (transport == QLatin1String("serial") && baudRate > 0)
    return qMax(2, static_cast<int>(std::ceil(3.5 * 11.0 * 1000.0 / static_cast<double>(baudRate))));
  return 0;
}

QString DeviceProfile::validate() const
{
  if (transport != QLatin1String("serial") && transport != QLatin1String("tcp"))
    return QStringLiteral("不支持的物理连接类型: %1").arg(transport);
  if (transport == QLatin1String("serial") && port.trimmed().isEmpty()
      && protocol != QLatin1String("gear"))
    return QStringLiteral("请选择串口设备");
  if (transport == QLatin1String("tcp") && host.trimmed().isEmpty() && protocol != QLatin1String("gear"))
    return QStringLiteral("请填写 TCP 主机地址");
  if (transport == QLatin1String("tcp") && (tcpPort <= 0 || tcpPort > 65535) && protocol != QLatin1String("gear"))
    return QStringLiteral("TCP 端口超出范围");
  if (baudRate <= 0)
    return QStringLiteral("波特率超出范围");
  if (unitId < 0 || unitId > 247)
    return QStringLiteral("Modbus 站号须在 0–247 之间");
  if (groupGap < 0 || groupGap > 125)
    return QStringLiteral("合批跨洞上限须在 0–125 之间");
  if (interFrameDelayMs < -1 || interFrameDelayMs > 5000)
    return QStringLiteral("帧间延迟须在 -1（自动）到 5000 ms 之间");
  if (pollIntervalMs < 100)
    return QStringLiteral("采集周期不能小于 100 ms");

  if (protocol == QLatin1String("serial-232") || protocol == QLatin1String("serial-485")) {
    if (transport != QLatin1String("serial") || port.trimmed().isEmpty())
      return QStringLiteral("串口透传模式需要选择串口设备（transport 须为 serial）");
    if (flowControl != QLatin1String("none") && flowControl != QLatin1String("rtscts") && flowControl != QLatin1String("xonxoff"))
      return QStringLiteral("不支持的流控方式：%1").arg(flowControl);
    const QVariantMap rc = effectiveRawConfig();
    QByteArray tmp;
    QString hexErr;
    if (!parseHexInput(rc.value(QStringLiteral("txHeaderHex")).toString(), tmp, &hexErr))
      return QStringLiteral("组帧帧头 hex 无效：%1").arg(hexErr);
    if (!parseHexInput(rc.value(QStringLiteral("txTailHex")).toString(), tmp, &hexErr))
      return QStringLiteral("组帧帧尾 hex 无效：%1").arg(hexErr);
    const int ck = checksumTypeFromName(rc.value(QStringLiteral("txChecksum")).toString());
    const QString ckName = rc.value(QStringLiteral("txChecksum")).toString();
    if (checksumTypeName(ck) != ckName)
      return QStringLiteral("未知组帧校验类型：%1").arg(ckName);
    const int gap = rc.value(QStringLiteral("rxFrameGapMs")).toInt();
    if (gap < -1 || gap > 2000)
      return QStringLiteral("静默切帧间隔须在 -1（自动）、0（流式）或 1–2000 ms 之间");
    if (rc.value(QStringLiteral("timerIntervalMs")).toInt() < 10)
      return QStringLiteral("定时发送周期不能小于 10 ms");
    if (rc.value(QStringLiteral("batchGapMs")).toInt() < 0)
      return QStringLiteral("批量发送间隔不能为负数");
    return QString();
  }

  if (protocol == QLatin1String("gear")) {
    if (gearId.trimmed().isEmpty())
      return QStringLiteral("请先选择或导入一个本地 Gear 插件");
    return QString();
  }

  if (protocol != QLatin1String("modbus-rtu") && protocol != QLatin1String("modbus-tcp"))
    return QStringLiteral("当前支持的协议为 Modbus RTU、Modbus TCP 或 Gear 插件");
  if (points.isEmpty())
    return QStringLiteral("点位列表不能为空，请至少添加一个点位");
  for (const auto& pt : points) {
    QString err;
    if (!validatePointDef(pt, &err))
      return err;
  }
  return QString();
}

QJsonObject DeviceProfile::toCompatibleProjectJson() const
{
  DataModel::Group group;
  group.title  = name;
  group.widget = QString();
  group.groupId = 0;
  group.uniqueId = 1;

  int idx = 0;
  for (const auto& pt : points) {
    DataModel::Dataset d;
    d.index     = idx;
    d.datasetId = idx + 1;
    d.groupId   = 0;
    d.uniqueId  = idx + 1;
    d.title     = pt.name;
    d.units     = pt.unit;
    group.datasets.push_back(d);
    ++idx;
  }

  if (group.datasets.empty()) {
    DataModel::Dataset d;
    d.index = 0;
    d.datasetId = 1;
    d.groupId = 0;
    d.uniqueId = 1;
    d.title = gearId.isEmpty() ? QStringLiteral("Gear 数据") : gearId;
    group.datasets.push_back(d);
  }

  QJsonObject root;
  root.insert(QStringLiteral("title"), name);
  root.insert(QStringLiteral("pointCount"), 200);
  root.insert(QStringLiteral("plotTimeRange"), 60.0);
  root.insert(QStringLiteral("frozen"), false);
  root.insert(QStringLiteral("changeDrivenTransforms"), false);
  root.insert(QStringLiteral("luaFastMode"), false);
  root.insert(QStringLiteral("hexadecimalDelimiters"), false);
  root.insert(QStringLiteral("schemaVersion"), DataModel::kSchemaVersion);
  root.insert(QStringLiteral("writerVersion"), QStringLiteral("SerialAgent 0.0.1"));
  root.insert(QStringLiteral("writerVersionAtCreation"), QStringLiteral("SerialAgent 0.0.1"));
  root.insert(QStringLiteral("nextUniqueId"), points.size() + 10);
  root.insert(QStringLiteral("groups"), QJsonArray{DataModel::serialize(group)});
  root.insert(QStringLiteral("groupFolders"), QJsonArray());
  root.insert(QStringLiteral("sources"), QJsonArray());
  root.insert(QStringLiteral("actions"), QJsonArray());
  return root;
}

QByteArray DeviceProfile::serializeCompatibleProject(const DeviceProfile& p)
{
  return QJsonDocument(p.toCompatibleProjectJson()).toJson(QJsonDocument::Indented);
}

bool DeviceProfile::exportCompatibleProject(const DeviceProfile& p, const QString& path, QString* errorOut)
{
  const auto vErr = p.validate();
  if (!vErr.isEmpty()) {
    if (errorOut) *errorOut = vErr;
    return false;
  }
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (errorOut) *errorOut = f.errorString();
    return false;
  }
  f.write(serializeCompatibleProject(p));
  f.close();
  return true;
}

double decodePointValue(const PointDef& def, const uint8_t* data, int len, bool* ok)
{
  auto setOk = [&](bool v) { if (ok) *ok = v; };
  if (!data || len <= 0) {
    setOk(false);
    return 0.0;
  }

  if (def.functionCode == 1 || def.functionCode == 2) {
    setOk(true);
    return (data[0] & 1) ? (def.scale + def.offset) : def.offset;
  }

  const QString dt = def.dataType.toUpper();
  if (dt == QLatin1String("UINT16") || dt == QLatin1String("INT16")) {
    if (len < 2) { setOk(false); return 0.0; }
    uint16_t raw = static_cast<uint16_t>((data[0] << 8) | data[1]);
    if (def.byteOrder == QLatin1String("BADC") || def.byteOrder == QLatin1String("DCBA"))
      raw = static_cast<uint16_t>((data[1] << 8) | data[0]);
    double v = (dt == QLatin1String("INT16")) ? static_cast<double>(static_cast<int16_t>(raw))
                                              : static_cast<double>(raw);
    setOk(true);
    return v * def.scale + def.offset;
  }

  if (len < 4) {
    setOk(false);
    return 0.0;
  }
  uint8_t b[4] = {data[0], data[1], data[2], data[3]};
  const QString bo = def.byteOrder.toUpper();
  uint8_t be[4];
  if (bo == QLatin1String("CDAB")) {
    be[0] = b[2]; be[1] = b[3]; be[2] = b[0]; be[3] = b[1];
  } else if (bo == QLatin1String("BADC")) {
    be[0] = b[1]; be[1] = b[0]; be[2] = b[3]; be[3] = b[2];
  } else if (bo == QLatin1String("DCBA")) {
    be[0] = b[3]; be[1] = b[2]; be[2] = b[1]; be[3] = b[0];
  } else { // ABCD
    be[0] = b[0]; be[1] = b[1]; be[2] = b[2]; be[3] = b[3];
  }

  const uint32_t u = (static_cast<uint32_t>(be[0]) << 24) | (static_cast<uint32_t>(be[1]) << 16)
                     | (static_cast<uint32_t>(be[2]) << 8) | static_cast<uint32_t>(be[3]);
  double v = 0.0;
  if (dt == QLatin1String("UINT32")) {
    v = static_cast<double>(u);
  } else if (dt == QLatin1String("INT32")) {
    int32_t si = 0;
    std::memcpy(&si, &u, sizeof(si));
    v = static_cast<double>(si);
  } else { // FLOAT32
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(f));
    if (!std::isfinite(f)) {
      setOk(false);
      return 0.0;
    }
    v = static_cast<double>(f);
  }
  setOk(true);
  return v * def.scale + def.offset;
}

QString bytesToHex(const uint8_t* data, int len)
{
  if (!data || len <= 0)
    return QString();
  QString out;
  out.reserve(len * 3);
  for (int i = 0; i < len; ++i) {
    if (i > 0) out.append(QLatin1Char(' '));
    const QString h = QString::number(data[i], 16).toUpper();
    if (h.size() < 2) out.append(QLatin1Char('0'));
    out.append(h);
  }
  return out;
}

namespace {

QVector<QStringList> splitCsvRows(const QString& text, QChar sep)
{
  QVector<QStringList> rows;
  QStringList row;
  QString cur;
  bool inQuotes = false;
  for (int i = 0; i < text.size(); ++i) {
    const QChar c = text.at(i);
    if (inQuotes) {
      if (c == QLatin1Char('"')) {
        if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('"')) {
          cur.append(QLatin1Char('"'));
          ++i;
        } else {
          inQuotes = false;
        }
      } else {
        cur.append(c);
      }
      continue;
    }
    if (c == QLatin1Char('"') && cur.trimmed().isEmpty()) {
      cur.clear();
      inQuotes = true;
    } else if (c == sep) {
      row.append(cur.trimmed());
      cur.clear();
    } else if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
      if (c == QLatin1Char('\r') && i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n'))
        ++i;
      row.append(cur.trimmed());
      cur.clear();
      rows.append(row);
      row.clear();
    } else {
      cur.append(c);
    }
  }
  if (!cur.isEmpty() || !row.isEmpty()) {
    row.append(cur.trimmed());
    rows.append(row);
  }
  return rows;
}

QChar detectCsvSeparator(const QString& text)
{
  const QString first = text.section(QLatin1Char('\n'), 0, 0);
  const int commas = first.count(QLatin1Char(','));
  const int semis = first.count(QLatin1Char(';'));
  const int tabs = first.count(QLatin1Char('\t'));
  if (semis > commas && semis >= tabs) return QChar(';');
  if (tabs > commas && tabs > semis) return QChar('\t');
  return QChar(',');
}

int csvColumnIndex(const QStringList& header, const QStringList& aliases)
{
  for (int i = 0; i < header.size(); ++i) {
    const QString h = header.at(i).trimmed().toLower();
    for (const auto& a : aliases) {
      if (h == a.toLower())
        return i;
    }
  }
  return -1;
}

bool parseCsvInt(const QString& s, int* out)
{
  const QString t = s.trimmed();
  if (t.isEmpty()) return false;
  bool ok = false;
  int v = 0;
  if (t.startsWith(QLatin1String("0x"), Qt::CaseInsensitive))
    v = t.mid(2).toInt(&ok, 16);
  else
    v = t.toInt(&ok, 10);
  if (!ok) return false;
  *out = v;
  return true;
}

int parseFunctionCode(const QString& s, bool* ok)
{
  int v = 0;
  if (parseCsvInt(s, &v)) {
    *ok = (v >= 1 && v <= 4);
    return v;
  }
  const QString t = s.trimmed().toLower();
  if (t.contains(QStringLiteral("线圈")) || t.contains(QStringLiteral("coil"))) v = 1;
  else if (t.contains(QStringLiteral("离散")) || t.contains(QStringLiteral("discrete"))) v = 2;
  else if (t.contains(QStringLiteral("输入寄存器")) || t == QLatin1String("input") || t == QLatin1String("input register")) v = 4;
  else if (t.contains(QStringLiteral("保持")) || t.contains(QStringLiteral("holding"))) v = 3;
  else { *ok = false; return 0; }
  *ok = true;
  return v;
}

} // namespace

bool parsePointsCsv(const QString& rawText, QVector<PointDef>& out, QString* errorOut)
{
  QString text = rawText;
  if (text.startsWith(QChar(0xFEFF)))
    text.remove(0, 1);
  const QChar sep = detectCsvSeparator(text);
  const auto rawRows = splitCsvRows(text, sep);
  QVector<QStringList> rows;
  for (const auto& r : rawRows) {
    bool allBlank = true;
    for (const auto& c : r) {
      if (!c.trimmed().isEmpty()) { allBlank = false; break; }
    }
    if (!allBlank && !(r.size() == 1 && r.first().startsWith(QLatin1Char('#'))))
      rows.append(r);
  }
  if (rows.size() < 2) {
    if (errorOut) *errorOut = QStringLiteral("CSV 须包含表头行和至少一行点位数据");
    return false;
  }

  const QStringList header = rows.first();
  const int ciName = csvColumnIndex(header, {QStringLiteral("name"), QStringLiteral("名称"), QStringLiteral("点位名称")});
  const int ciFunc = csvColumnIndex(header, {QStringLiteral("function"), QStringLiteral("func"), QStringLiteral("功能码"), QStringLiteral("功能码/类型")});
  const int ciAddr = csvColumnIndex(header, {QStringLiteral("address"), QStringLiteral("addr"), QStringLiteral("地址"), QStringLiteral("起始地址")});
  const int ciType = csvColumnIndex(header, {QStringLiteral("datatype"), QStringLiteral("数据类型"), QStringLiteral("类型")});
  const int ciByte = csvColumnIndex(header, {QStringLiteral("byteorder"), QStringLiteral("字节序")});
  const int ciScale = csvColumnIndex(header, {QStringLiteral("scale"), QStringLiteral("缩放"), QStringLiteral("系数"), QStringLiteral("倍率")});
  const int ciOff = csvColumnIndex(header, {QStringLiteral("offset"), QStringLiteral("偏移")});
  const int ciUnit = csvColumnIndex(header, {QStringLiteral("unit"), QStringLiteral("单位")});
  const int ciDec = csvColumnIndex(header, {QStringLiteral("decimals"), QStringLiteral("小数位"), QStringLiteral("小数位数")});

  if (ciAddr < 0) {
    if (errorOut) *errorOut = QStringLiteral("CSV 缺少地址列（address / 地址）");
    return false;
  }

  QVector<PointDef> next;
  for (int r = 1; r < rows.size(); ++r) {
    const QStringList& row = rows.at(r);
    auto cell = [&](int idx) -> QString { return (idx >= 0 && idx < row.size()) ? row.at(idx) : QString(); };
    PointDef pt;
    pt.name = cell(ciName).isEmpty() ? QStringLiteral("点位 %1").arg(r) : cell(ciName);
    bool ok = true;
    if (!cell(ciFunc).isEmpty())
      pt.functionCode = parseFunctionCode(cell(ciFunc), &ok);
    if (!ok || !parseCsvInt(cell(ciAddr), &pt.address)) {
      if (errorOut) *errorOut = QStringLiteral("CSV 第 %1 行功能码或地址无效").arg(r + 1);
      return false;
    }
    if (!cell(ciType).isEmpty()) pt.dataType = cell(ciType).toUpper();
    if (!cell(ciByte).isEmpty()) pt.byteOrder = cell(ciByte).toUpper();
    if (!cell(ciScale).isEmpty()) { pt.scale = cell(ciScale).toDouble(&ok); if (!ok) { if (errorOut) *errorOut = QStringLiteral("CSV 第 %1 行缩放无效").arg(r + 1); return false; } }
    if (!cell(ciOff).isEmpty()) { pt.offset = cell(ciOff).toDouble(&ok); if (!ok) { if (errorOut) *errorOut = QStringLiteral("CSV 第 %1 行偏移无效").arg(r + 1); return false; } }
    if (!cell(ciUnit).isEmpty()) pt.unit = cell(ciUnit);
    if (!cell(ciDec).isEmpty()) { pt.decimals = cell(ciDec).toInt(&ok); if (!ok) { if (errorOut) *errorOut = QStringLiteral("CSV 第 %1 行小数位无效").arg(r + 1); return false; } }
    QString perr;
    if (!validatePointDef(pt, &perr)) {
      if (errorOut) *errorOut = QStringLiteral("CSV 第 %1 行：%2").arg(r + 1).arg(perr);
      return false;
    }
    next.append(pt);
    if (next.size() > 10000) {
      if (errorOut) *errorOut = QStringLiteral("点位数量超过上限 10000");
      return false;
    }
  }
  if (next.isEmpty()) {
    if (errorOut) *errorOut = QStringLiteral("CSV 未解析出任何有效点位");
    return false;
  }
  out = next;
  return true;
}

bool parsePointsJson(const QByteArray& json, QVector<PointDef>& out, QString* errorOut)
{
  QJsonParseError jerr{};
  const QJsonDocument doc = QJsonDocument::fromJson(json, &jerr);
  if (jerr.error != QJsonParseError::NoError || !doc.isArray()) {
    if (errorOut) *errorOut = QStringLiteral("点位 JSON 解析失败（须为 JSON 数组）");
    return false;
  }
  QVector<PointDef> next;
  int idx = 0;
  for (const auto& v : doc.array()) {
    ++idx;
    PointDef pt;
    if (!v.isObject() || !PointDef::fromJson(v.toObject(), pt)) {
      if (errorOut) *errorOut = QStringLiteral("JSON 第 %1 个点位定义无效").arg(idx);
      return false;
    }
    next.append(pt);
  }
  if (next.isEmpty()) {
    if (errorOut) *errorOut = QStringLiteral("点位数组不能为空");
    return false;
  }
  out = next;
  return true;
}

QByteArray exportPointsCsv(const QVector<PointDef>& points)
{
  auto esc = [](const QString& s) {
    QString t = s;
    if (t.contains(QLatin1Char(',')) || t.contains(QLatin1Char('"')) || t.contains(QLatin1Char('\n'))) {
      t.replace(QLatin1Char('"'), QStringLiteral("\"\""));
      return QStringLiteral("\"%1\"").arg(t);
    }
    return t;
  };
  QStringList lines;
  lines.append(QStringLiteral("name,function,address,dataType,byteOrder,scale,offset,unit,decimals"));
  for (const auto& p : points) {
    lines.append(QStringList{esc(p.name), QString::number(p.functionCode), QString::number(p.address),
                             esc(p.dataType), esc(p.byteOrder), QString::number(p.scale),
                             QString::number(p.offset), esc(p.unit), QString::number(p.decimals)}.join(QLatin1Char(',')));
  }
  return QByteArray("\xEF\xBB\xBF") + (lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
}

bool importPointsFromFile(const QString& pathOrUrl, QVector<PointDef>& out, QString* errorOut)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QFile f(localPath);
  if (!f.open(QIODevice::ReadOnly)) {
    if (errorOut) *errorOut = QStringLiteral("无法打开点位文件：%1").arg(f.errorString());
    return false;
  }
  const QByteArray raw = f.readAll();
  f.close();
  const QString trimmed = QString::fromUtf8(raw).trimmed();
  if (trimmed.startsWith(QLatin1Char('[')))
    return parsePointsJson(raw, out, errorOut);
  return parsePointsCsv(QString::fromUtf8(raw), out, errorOut);
}

QString DeviceProfileStore::profilesDir()
{
  const QByteArray envDir = qgetenv("SA_PROFILE_DIR");
  if (!envDir.isEmpty())
    return QString::fromLocal8Bit(envDir);

  return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
         + QStringLiteral("/profiles");
}

QVector<DeviceProfile> DeviceProfileStore::builtinTemplates()
{
  QVector<DeviceProfile> list;

  DeviceProfile temp;
  temp.id = QStringLiteral("builtin.modbus.temp-hum");
  temp.name = QStringLiteral("通用 Modbus 温湿度变送器 (RTU 0–1)");
  temp.transport = QStringLiteral("serial");
  temp.baudRate = 9600;
  temp.protocol = QStringLiteral("modbus-rtu");
  temp.unitId = 1;
  PointDef t;
  t.name = QStringLiteral("温度"); t.address = 0; t.functionCode = 3; t.unit = QStringLiteral("°C");
  t.scale = 0.1; t.decimals = 1;
  PointDef h;
  h.name = QStringLiteral("湿度"); h.address = 1; h.functionCode = 3; h.unit = QStringLiteral("%RH");
  h.scale = 0.1; h.decimals = 1;
  temp.points = {t, h};
  list.append(temp);

  DeviceProfile demo;
  demo.id = QStringLiteral("builtin.modbus.tcp-demo");
  demo.name = QStringLiteral("Modbus TCP 演示（输入寄存器 0–1）");
  demo.transport = QStringLiteral("tcp");
  demo.host = QStringLiteral("127.0.0.1");
  demo.tcpPort = 15020;
  demo.protocol = QStringLiteral("modbus-tcp");
  demo.unitId = 1;
  PointDef p1;
  p1.name = QStringLiteral("通道1"); p1.address = 0; p1.functionCode = 4; p1.unit = QString();
  PointDef p2;
  p2.name = QStringLiteral("通道2"); p2.address = 1; p2.functionCode = 4; p2.unit = QString();
  demo.points = {p1, p2};
  list.append(demo);

    DeviceProfile s232;
  s232.id = QStringLiteral("builtin.serial.rs232");
  s232.name = QStringLiteral("通用 RS-232 调试 (9600 8N1)");
  s232.transport = QStringLiteral("serial");
  s232.protocol = QStringLiteral("serial-232");
  s232.baudRate = 9600;
  s232.rs485HalfDuplex = false;
  s232.flowControl = QStringLiteral("none");
  s232.rawConfig.insert(QStringLiteral("txInputMode"), QStringLiteral("text"));
  QVariantMap sp1;
  sp1.insert(QStringLiteral("id"), QStringLiteral("p-at"));
  sp1.insert(QStringLiteral("name"), QStringLiteral("AT 测试指令"));
  sp1.insert(QStringLiteral("text"), QStringLiteral("AT\r\n"));
  sp1.insert(QStringLiteral("inputMode"), QStringLiteral("text"));
  sp1.insert(QStringLiteral("enabled"), true);
  s232.quickPresets.append(sp1);
  list.append(s232);

  DeviceProfile s485;
  s485.id = QStringLiteral("builtin.serial.rs485");
  s485.name = QStringLiteral("通用 RS-485 半双工透传 (9600 8N1 滤回显)");
  s485.transport = QStringLiteral("serial");
  s485.protocol = QStringLiteral("serial-485");
  s485.baudRate = 9600;
  s485.rs485HalfDuplex = true;
  s485.flowControl = QStringLiteral("none");
  s485.rawConfig.insert(QStringLiteral("echoFilterEnabled"), true);
  QVariantMap hp;
  hp.insert(QStringLiteral("id"), QStringLiteral("p-frame"));
  hp.insert(QStringLiteral("name"), QStringLiteral("示例读指令（自动补 CRC16）"));
  hp.insert(QStringLiteral("text"), QStringLiteral("01 03 00 00 00 01"));
  hp.insert(QStringLiteral("inputMode"), QStringLiteral("hex"));
  hp.insert(QStringLiteral("enabled"), true);
  s485.quickPresets.append(hp);
  s485.rawConfig.insert(QStringLiteral("txChecksum"), QStringLiteral("crc16-modbus"));
  list.append(s485);
return list;
}

QVariantList DeviceProfileStore::listProfiles()
{
  QVariantList out;
  for (const auto& bp : builtinTemplates()) {
    QVariantMap m;
    m.insert(QStringLiteral("id"), bp.id);
    m.insert(QStringLiteral("name"), bp.name + QStringLiteral("（内置模板）"));
    m.insert(QStringLiteral("builtin"), true);
    m.insert(QStringLiteral("filePath"), QString());
    out.append(m);
  }

  QDir dir(profilesDir());
  dir.mkpath(QStringLiteral("."));
  const auto files = dir.entryList({QStringLiteral("*.saprofile.json")}, QDir::Files, QDir::Name);
  for (const auto& fn : files) {
    QFile f(dir.absoluteFilePath(fn));
    if (!f.open(QIODevice::ReadOnly))
      continue;
    DeviceProfile p;
    if (DeviceProfile::fromJson(QJsonDocument::fromJson(f.readAll()).object(), p)) {
      QVariantMap m;
      m.insert(QStringLiteral("id"), p.id);
      m.insert(QStringLiteral("name"), p.name);
      m.insert(QStringLiteral("builtin"), false);
      m.insert(QStringLiteral("filePath"), f.fileName());
      out.append(m);
    }
  }
  return out;
}

bool DeviceProfileStore::saveProfile(const DeviceProfile& input, QString* savedIdOut, QString* errorOut)
{
  DeviceProfile p = input;
  if (p.id.isEmpty() || p.id.startsWith(QStringLiteral("builtin.")))
    p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);

  if (p.name.trimmed().isEmpty()) {
    if (errorOut) *errorOut = QStringLiteral("档案名称不能为空");
    return false;
  }
  if (p.transport != QLatin1String("serial") && p.transport != QLatin1String("tcp")) {
    if (errorOut) *errorOut = QStringLiteral("不支持的连接类型");
    return false;
  }

  QDir dir(profilesDir());
  if (!dir.mkpath(QStringLiteral("."))) {
    if (errorOut) *errorOut = QStringLiteral("无法创建档案目录");
    return false;
  }

  const QString safeId = QString(p.id).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
  const QString path = dir.absoluteFilePath(safeId + QStringLiteral(".saprofile.json"));
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (errorOut) *errorOut = f.errorString();
    return false;
  }
  f.write(QJsonDocument(p.toJson()).toJson(QJsonDocument::Indented));
  f.close();
  if (savedIdOut) *savedIdOut = p.id;
  return true;
}

bool DeviceProfileStore::loadProfileById(const QString& id, DeviceProfile& out)
{
  for (const auto& bp : builtinTemplates()) {
    if (bp.id == id) {
      out = bp;
      return true;
    }
  }
  QDir dir(profilesDir());
  const QString safeId = QString(id).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
  QFile f(dir.absoluteFilePath(safeId + QStringLiteral(".saprofile.json")));
  if (!f.open(QIODevice::ReadOnly))
    return false;
  return DeviceProfile::fromJson(QJsonDocument::fromJson(f.readAll()).object(), out);
}

bool DeviceProfileStore::deleteProfile(const QString& id)
{
  if (id.startsWith(QStringLiteral("builtin.")))
    return false;
  QDir dir(profilesDir());
  const QString safeId = QString(id).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
  return QFile::remove(dir.absoluteFilePath(safeId + QStringLiteral(".saprofile.json")));
}

} // namespace Sa
