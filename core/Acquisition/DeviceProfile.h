/*
 * SerialAgent — Two-layer asset model (DeviceProfile) (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QVector>

namespace Sa {

inline constexpr int kPointTypeDataRegs = 0;

struct PointDef {
  QString name       = QStringLiteral("Point");
  int functionCode   = 3; // 1 coils, 2 discrete inputs, 3 holding regs, 4 input regs
  int address        = 0;
  QString dataType   = QStringLiteral("UINT16"); // UINT16, INT16, UINT32, INT32, FLOAT32
  QString byteOrder  = QStringLiteral("ABCD");   // ABCD, CDAB, BADC, DCBA
  double scale       = 1.0;
  double offset      = 0.0;
  QString unit;
  int decimals       = 2;

  [[nodiscard]] int registerCount() const;
  [[nodiscard]] QJsonObject toJson() const;
  static bool fromJson(const QJsonObject& obj, PointDef& out);
};

struct DeviceProfile {
  QString schemaVersion = QStringLiteral("1");
  QString id;
  QString name          = QStringLiteral("新设备");
  QString transport     = QStringLiteral("serial"); // serial | tcp
  QString port;
  int baudRate          = 9600;
  int dataBits          = 8;
  QString parity        = QStringLiteral("None"); // None | Even | Odd
  int stopBits          = 1;
  bool rs485HalfDuplex  = true;

  QString host          = QStringLiteral("127.0.0.1");
  int tcpPort           = 502;

  QString protocol      = QStringLiteral("modbus-rtu"); // modbus-rtu | modbus-tcp | gear
  int unitId            = 1;
  int pollIntervalMs    = 500;
  QString gearId; // Local Gear library storage id (gear protocol)
  int gearVersionCode   = 0; // 0 = follow latest installed version
  bool gearPollWritesSerial = false;
  int groupGap          = 16; // Max skipped register addresses allowed inside one Modbus batch
  int interFrameDelayMs = -1; // < 0 = auto (3.5 char time on serial, 0 on TCP)

  QString flowControl = QStringLiteral("none"); // none | rtscts | xonxoff (serial)
  QVariantMap rawConfig; // serial-232 / serial-485 assistant settings (encoding, framing, 485 options)
  QVariantList quickPresets; // {id, name, text, inputMode, enabled, bareSend}
  QVariantList autoReplyRules; // {id, enabled, matchType, matchHex, replyHex, appendCrc16, delayMs}

  QVector<PointDef> points;

  [[nodiscard]] int effectiveInterFrameDelayMs() const;
  [[nodiscard]] QVariantMap effectiveRawConfig() const;
  [[nodiscard]] QJsonObject toJson() const;
  static bool fromJson(const QJsonObject& obj, DeviceProfile& out);
  [[nodiscard]] QString validate() const;

  [[nodiscard]] QJsonObject toCompatibleProjectJson() const;
  static QByteArray serializeCompatibleProject(const DeviceProfile& p);
  static bool exportCompatibleProject(const DeviceProfile& p, const QString& path, QString* errorOut);
};

[[nodiscard]] double decodePointValue(const PointDef& def, const uint8_t* data, int len, bool* ok);
[[nodiscard]] QString bytesToHex(const uint8_t* data, int len);

bool validatePointDef(const PointDef& p, QString* err = nullptr);
bool parsePointsCsv(const QString& text, QVector<PointDef>& out, QString* errorOut = nullptr);
bool parsePointsJson(const QByteArray& json, QVector<PointDef>& out, QString* errorOut = nullptr);
QByteArray exportPointsCsv(const QVector<PointDef>& points);
bool importPointsFromFile(const QString& pathOrUrl, QVector<PointDef>& out, QString* errorOut = nullptr);

class DeviceProfileStore {
public:
  static QString profilesDir();
  static QVector<DeviceProfile> builtinTemplates();
  static QVariantList listProfiles(); // {id, name, builtin, filePath}
  static bool saveProfile(const DeviceProfile& p, QString* savedIdOut, QString* errorOut);
  static bool loadProfileById(const QString& id, DeviceProfile& out);
  static bool deleteProfile(const QString& id);
};

} // namespace Sa
