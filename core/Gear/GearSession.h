/*
 * SerialAgent — Gear worker session (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <memory>
#include <thread>
#include <QByteArray>
#include <QList>
#include <QString>
#include <QVariant>

#include "DeviceProfile.h"
#include "ModbusSession.h"

namespace Sa {

struct GearPointSample {
  QString tag;
  QVariant value;       // display string value
  double numeric = 0.0; // numeric curve value (valid when isNumeric)
  bool isNumeric = false;
  QString unit;
};

struct GearCallOutput {
  bool ok = false;
  bool produced = false;
  QByteArray outBytes; // bytes to write back to channel (from ProcRef out)
  QString json;        // UTF-8 JSON result (from ProcRef res or JSON poll)
  QByteArray rawPoll;  // raw non-JSON poll bytes
  double elapsedMs = 0.0;
  QString error;
};

// All public methods of one GearSession instance MUST be called from the single
// worker thread that called openGear(). Enforced at runtime.
class GearSession {
public:
  GearSession();
  ~GearSession();
  GearSession(const GearSession&) = delete;
  GearSession& operator=(const GearSession&) = delete;

  bool openGear(const DeviceProfile& prof, bool openHardware, QString* errorOut = nullptr);
  void unload();
  bool isLoaded() const { return m_handle != 0; }
  bool hasChannel() const { return m_hardwareOpen && m_channel.isOpen(); }

  GearCallOutput feedBytes(const QByteArray& rx);
  GearCallOutput pollTick(qint64 nowMs);
  bool drainChannel(int firstByteWaitMs, int quietMs, QByteArray& rxOut);
  bool writeChannel(const QByteArray& data);

  QVariantMap meta() const { return m_meta; }
  qint64 gearTimerMs() const { return m_gearTimerMs; }
  int resolvedVersionCode() const { return m_resolvedVersion; }

  static QList<GearPointSample> parsePointsFromJson(const QString& jsonText);

private:
  bool checkThread(QString* err) const;
  qint64 nowUnixMs() const;

  DeviceProfile m_prof;
  ModbusSession m_channel;
  bool m_hardwareOpen = false;
  std::thread::id m_threadId;

  int64_t m_handle = 0;
  QVariantMap m_meta;
  qint64 m_gearTimerMs = 0;
  int m_resolvedVersion = 0;

  std::vector<uint8_t> m_outBuf;
  std::vector<uint8_t> m_resBuf;
  std::vector<uint8_t> m_pollBuf;
};

} // namespace Sa
