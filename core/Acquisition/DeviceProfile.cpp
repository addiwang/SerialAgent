/*
 * SerialAgent — Two-layer asset model (DeviceProfile) (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "DeviceProfile.h"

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
  if (p.name.isEmpty() || p.functionCode < 1 || p.address < 0 || p.address > 65535)
    return false;
  out = p;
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

QString DeviceProfile::validate() const
{
  if (transport != QLatin1String("serial") && transport != QLatin1String("tcp"))
    return QStringLiteral("不支持的物理连接类型: %1").arg(transport);
  if (transport == QLatin1String("serial") && port.trimmed().isEmpty())
    return QStringLiteral("请选择串口设备");
  if (transport == QLatin1String("tcp") && host.trimmed().isEmpty())
    return QStringLiteral("请填写 Modbus TCP 主机地址");
  if (baudRate <= 0 || tcpPort <= 0 || tcpPort > 65535)
    return QStringLiteral("波特率或 TCP 端口超出范围");
  if (unitId < 0 || unitId > 247)
    return QStringLiteral("Modbus 站号须在 0–247 之间");
  if (protocol != QLatin1String("modbus-rtu") && protocol != QLatin1String("modbus-tcp"))
    return QStringLiteral("当前里程碑支持的协议为 Modbus RTU 或 Modbus TCP");
  if (points.isEmpty())
    return QStringLiteral("点位列表不能为空，请至少添加一个点位");
  if (pollIntervalMs < 100)
    return QStringLiteral("采集周期不能小于 100 ms");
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
