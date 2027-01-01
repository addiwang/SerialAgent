// SerialAgent — Grouped Modbus polling & CSV/JSON-friendly scheduler (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <atomic>
#include <QVariantList>

#include "ModbusSession.h"

namespace Sa {

struct DeviceProfile;

struct ModbusCycleResult {
  int okCount = 0;
  int totalCount = 0;
  int requestCount = 0;
  int batchCount = 0;
  QVariantList rows;   // aligned with prof.points order
  QVariantList values; // aligned with prof.points order; invalid QVariant on failed point
  QString logText;
  QString lastTxHex;
  QString lastRxHex;
};

void sleepInterruptibleMs(int ms, std::atomic<bool>* stopFlag);
ModbusCycleResult runModbusGroupedCycle(ModbusSession& session, const DeviceProfile& prof,
                                        int timeoutMs, std::atomic<bool>* stopFlag = nullptr);

} // namespace Sa
