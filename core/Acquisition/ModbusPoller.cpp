// SerialAgent — Grouped Modbus polling implementation (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ModbusPoller.h"
#include "DeviceProfile.h"

#include <algorithm>
#include <QThread>

namespace Sa {

namespace {

struct Batch {
  int functionCode = 3;
  int start = 0;
  int end = 0;
  QVector<int> indices;
};

} // namespace

void sleepInterruptibleMs(int ms, std::atomic<bool>* stopFlag)
{
  if (ms <= 0)
    return;
  int slept = 0;
  while (slept < ms) {
    if (stopFlag && stopFlag->load())
      return;
    const int slice = qMin(10, ms - slept);
    QThread::msleep(static_cast<unsigned long>(qMax(1, slice)));
    slept += slice;
  }
}

ModbusCycleResult runModbusGroupedCycle(ModbusSession& session, const DeviceProfile& prof,
                                        int timeoutMs, std::atomic<bool>* stopFlag)
{
  ModbusCycleResult out;
  const int n = prof.points.size();
  out.totalCount = n;

  QVector<QVariantMap> rowsByIdx(n);
  QVector<QVariant> valsByIdx(n);

  QVector<int> order(n);
  for (int i = 0; i < n; ++i) order[i] = i;
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    const auto& pa = prof.points.at(a);
    const auto& pb = prof.points.at(b);
    if (pa.functionCode != pb.functionCode) return pa.functionCode < pb.functionCode;
    if (pa.address != pb.address) return pa.address < pb.address;
    return a < b;
  });

  QVector<Batch> batches;
  for (int idx : order) {
    const PointDef& pt = prof.points.at(idx);
    const bool isBit = (pt.functionCode == 1 || pt.functionCode == 2);
    const int span = isBit ? 1 : pt.registerCount();
    const int ptEnd = pt.address + span - 1;
    const int maxQty = isBit ? 2000 : 125;
    if (!batches.isEmpty() && batches.last().functionCode == pt.functionCode) {
      Batch& cur = batches.last();
      const int gap = pt.address - cur.end - 1;
      if (gap <= prof.groupGap && (ptEnd - cur.start + 1) <= maxQty) {
        cur.end = qMax(cur.end, ptEnd);
        cur.indices.append(idx);
        continue;
      }
    }
    Batch b;
    b.functionCode = pt.functionCode;
    b.start = pt.address;
    b.end = ptEnd;
    b.indices.append(idx);
    batches.append(b);
  }

  const int delayMs = prof.effectiveInterFrameDelayMs();
  int reqCount = 0;
  int batchCount = 0;

  auto fillFromSingle = [&](int idx) {
    const PointDef& pt = prof.points.at(idx);
    const ModbusPointResult r = session.readPoint(pt, prof.unitId, timeoutMs);
    reqCount++;
    out.lastTxHex = r.txHex;
    out.lastRxHex = r.rxHex;
    out.logText += QStringLiteral("TX %1 | RX %2 (%3)\n").arg(r.txHex, r.rxHex, r.ok ? r.text : r.error);
    QVariantMap m;
    m.insert(QStringLiteral("name"), pt.name);
    m.insert(QStringLiteral("unit"), pt.unit);
    m.insert(QStringLiteral("address"), pt.address);
    if (r.ok) {
      m.insert(QStringLiteral("value"), r.text);
      m.insert(QStringLiteral("raw"), r.rawHex);
      m.insert(QStringLiteral("status"), QStringLiteral("正常"));
      valsByIdx[idx] = r.value;
      out.okCount++;
    } else {
      m.insert(QStringLiteral("value"), QStringLiteral("—"));
      m.insert(QStringLiteral("raw"), QString());
      m.insert(QStringLiteral("status"), r.error);
      valsByIdx[idx] = QVariant();
    }
    rowsByIdx[idx] = m;
  };

  for (const Batch& b : batches) {
    if (stopFlag && stopFlag->load())
      break;
    if (delayMs > 0 && reqCount > 0)
      sleepInterruptibleMs(delayMs, stopFlag);

    const int qty = b.end - b.start + 1;
    const auto br = session.readBlock(b.functionCode, b.start, qty, prof.unitId, timeoutMs);
    reqCount++;
    batchCount++;
    out.lastTxHex = br.txHex;
    out.lastRxHex = br.rxHex;
    out.logText += QStringLiteral("TX %1 | RX %2 (%3)\n").arg(br.txHex, br.rxHex,
                    br.ok ? QStringLiteral("批量 %1 单位").arg(qty) : br.error);

    if (br.ok) {
      for (int idx : b.indices) {
        const PointDef& pt = prof.points.at(idx);
        QVariantMap m;
        m.insert(QStringLiteral("name"), pt.name);
        m.insert(QStringLiteral("unit"), pt.unit);
        m.insert(QStringLiteral("address"), pt.address);
        bool ok = false;
        double v = 0.0;
        QString rawHex;
        if (b.functionCode == 1 || b.functionCode == 2) {
          const int bitIdx = pt.address - b.start;
          const int byteIdx = bitIdx >> 3;
          if (byteIdx >= 0 && byteIdx < br.data.size()) {
            const uint8_t byteVal = static_cast<uint8_t>(br.data.at(byteIdx));
            const int bit = (byteVal >> (bitIdx & 7)) & 1;
            v = bit ? (pt.scale + pt.offset) : pt.offset;
            ok = true;
            rawHex = bytesToHex(&byteVal, 1);
          }
        } else {
          const int byteOff = (pt.address - b.start) * 2;
          const int byteLen = pt.registerCount() * 2;
          if (byteOff >= 0 && byteOff + byteLen <= br.data.size()) {
            v = decodePointValue(pt, reinterpret_cast<const uint8_t*>(br.data.constData() + byteOff), byteLen, &ok);
            rawHex = bytesToHex(reinterpret_cast<const uint8_t*>(br.data.constData() + byteOff), byteLen);
          }
        }
        if (ok) {
          m.insert(QStringLiteral("value"), QString::number(v, 'f', qBound(0, pt.decimals, 6)));
          m.insert(QStringLiteral("raw"), rawHex);
          m.insert(QStringLiteral("status"), QStringLiteral("正常"));
          valsByIdx[idx] = v;
          out.okCount++;
        } else {
          m.insert(QStringLiteral("value"), QStringLiteral("—"));
          m.insert(QStringLiteral("raw"), QString());
          m.insert(QStringLiteral("status"), QStringLiteral("批内数据切片越界"));
          valsByIdx[idx] = QVariant();
        }
        rowsByIdx[idx] = m;
      }
      continue;
    }

    out.logText += QStringLiteral("   ↳ 批量读取失败，回退批内 %1 点逐点读取\n").arg(b.indices.size());
    for (int idx : b.indices) {
      if (stopFlag && stopFlag->load())
        break;
      if (delayMs > 0)
        sleepInterruptibleMs(delayMs, stopFlag);
      fillFromSingle(idx);
    }
  }

  for (int i = 0; i < n; ++i) {
    out.rows.append(rowsByIdx.at(i).isEmpty() ? QVariantMap{} : rowsByIdx.at(i));
    out.values.append(valsByIdx.at(i));
  }
  out.requestCount = reqCount;
  out.batchCount = batchCount;
  return out;
}

} // namespace Sa
