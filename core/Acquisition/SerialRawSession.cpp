// SerialAgent — Raw serial session implementation (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SerialRawSession.h"
#include "DeviceProfile.h"
#include "SerialFrameCodec.h"

#include <algorithm>
#include <cmath>
#include <QElapsedTimer>
#include <QSerialPort>
#include <QThread>

namespace Sa {

namespace {

QSerialPort::FlowControl flowControlFromString(const QString& s)
{
  if (s == QLatin1String("rtscts")) return QSerialPort::HardwareControl;
  if (s == QLatin1String("xonxoff")) return QSerialPort::SoftwareControl;
  return QSerialPort::NoFlowControl;
}

void sleepSmallInterruptible(qint64 ms, const std::atomic<bool>& stopFlag)
{
  qint64 slept = 0;
  while (slept < ms && !stopFlag.load()) {
    const qint64 slice = qMin<qint64>(ms - slept, 5);
    QThread::msleep(static_cast<unsigned long>(qMax<qint64>(1, slice)));
    slept += slice;
  }
}

} // namespace

SerialRawSession::SerialRawSession() = default;

SerialRawSession::~SerialRawSession()
{
  stop();
}

bool SerialRawSession::start(const DeviceProfile& prof, const SerialRawCallbacks& cbs)
{
  stop();
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_cbs = cbs;
    m_cmds.clear();
    m_timer = TimerState();
    m_batch = BatchState();
    m_stats.clear();
    m_rtsPin = false;
    m_dtrPin = false;
  }
  m_stop.store(false);
  m_portOpen.store(false);
  m_running.store(true);
  DeviceProfile copy = prof;
  m_thread = std::thread([this, copy]() { runLoop(copy); });
  return true;
}

void SerialRawSession::stop()
{
  m_stop.store(true);
  if (m_thread.joinable()) {
    if (std::this_thread::get_id() == m_thread.get_id())
      m_thread.detach();
    else
      m_thread.join();
  }
  m_running.store(false);
  m_portOpen.store(false);
}

void SerialRawSession::postWrite(const QByteArray& bytes, const QString& tag)
{
  if (bytes.isEmpty())
    return;
  std::lock_guard<std::mutex> lock(m_mutex);
  m_cmds.push_back(Cmd{0, bytes, tag, false, false});
}

void SerialRawSession::postSetPins(bool rtsOn, bool dtrOn)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_cmds.push_back(Cmd{1, QByteArray(), QString(), rtsOn, dtrOn});
}

void SerialRawSession::startTimer(const QByteArray& bytes, int intervalMs, int totalCount)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_timer.active = true;
  m_timer.bytes = bytes;
  m_timer.intervalMs = qMax(10, intervalMs);
  m_timer.remaining = totalCount > 0 ? totalCount : -1;
  m_timer.nextDueMs = 0; // immediate first shot on next loop tick
  m_timer.sentTotal = 0;
}

void SerialRawSession::stopTimer()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_timer.active = false;
}

void SerialRawSession::startBatch(const QVector<QByteArray>& frames, int gapMs)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_batch.active = !frames.isEmpty();
  m_batch.frames = frames;
  m_batch.index = 0;
  m_batch.gapMs = qMax(0, gapMs);
  m_batch.nextDueMs = 0;
  m_batch.sentTotal = 0;
}

void SerialRawSession::stopBatch()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_batch.active = false;
}

QVector<AutoReplyRuleData> SerialRawSession::parseRules(const QVariantList& list)
{
  QVector<AutoReplyRuleData> out;
  for (const auto& v : list) {
    const QVariantMap m = v.toMap();
    AutoReplyRuleData r;
    r.id = m.value(QStringLiteral("id")).toString();
    r.enabled = (!m.contains(QStringLiteral("enabled")) || m.value(QStringLiteral("enabled")).toBool());
    r.matchType = m.contains(QStringLiteral("matchType")) ? m.value(QStringLiteral("matchType")).toString() : QStringLiteral("prefix");
    r.appendCrc16 = m.value(QStringLiteral("appendCrc16")).toBool();
    r.delayMs = qBound(0, m.value(QStringLiteral("delayMs")).toInt(), 5000);
    r.hits = qMax(0, m.value(QStringLiteral("hitCount")).toInt());
    if (!parseHexInput(m.value(QStringLiteral("matchHex")).toString(), r.matchBytes, nullptr))
      continue;
    if (!parseHexInput(m.value(QStringLiteral("replyHex")).toString(), r.replyBytes, nullptr))
      continue;
    if (r.matchBytes.isEmpty())
      continue;
    out.append(r);
  }
  return out;
}

void SerialRawSession::setAutoReplyRules(const QVariantList& list)
{
  QVector<AutoReplyRuleData> next = parseRules(list);
  std::lock_guard<std::mutex> lock(m_mutex);
  for (auto& r : next) {
    for (const auto& old : m_rules) {
      if (!r.id.isEmpty() && old.id == r.id) {
        r.hits = old.hits;
        break;
      }
    }
  }
  m_rules = next;
}

void SerialRawSession::clearRuleHits()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  for (auto& r : m_rules)
    r.hits = 0;
}

QVariantList SerialRawSession::ruleStats() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  QVariantList out;
  for (const auto& r : m_rules) {
    QVariantMap m;
    m.insert(QStringLiteral("id"), r.id);
    m.insert(QStringLiteral("hits"), r.hits);
    out.append(m);
  }
  return out;
}

QVariantMap SerialRawSession::statsSnapshot() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_stats;
}

void SerialRawSession::runLoop(const DeviceProfile& prof)
{
  QSerialPort port;
  QVariantMap raw = prof.effectiveRawConfig();

  qint64 rxBytes = 0, txBytes = 0, rxFrames = 0, txFrames = 0;
  bool cts = false, dsr = false, dcd = false, ri = false;
  bool abortLoop = false;
  QString exitMessage = QStringLiteral("串口已关闭");

  auto publishStats = [&]() {
    QVariantMap s;
    s.insert(QStringLiteral("connected"), m_portOpen.load());
    s.insert(QStringLiteral("rxBytes"), rxBytes);
    s.insert(QStringLiteral("txBytes"), txBytes);
    s.insert(QStringLiteral("rxFrames"), rxFrames);
    s.insert(QStringLiteral("txFrames"), txFrames);
    s.insert(QStringLiteral("cts"), cts);
    s.insert(QStringLiteral("dsr"), dsr);
    s.insert(QStringLiteral("dcd"), dcd);
    s.insert(QStringLiteral("ri"), ri);
    {
      std::lock_guard<std::mutex> lock(m_mutex);
      s.insert(QStringLiteral("rts"), m_rtsPin);
      s.insert(QStringLiteral("dtr"), m_dtrPin);
      s.insert(QStringLiteral("timerActive"), m_timer.active);
      s.insert(QStringLiteral("timerSentTotal"), m_timer.sentTotal);
      s.insert(QStringLiteral("batchActive"), m_batch.active);
      s.insert(QStringLiteral("batchSentTotal"), m_batch.sentTotal);
      m_stats = s;
    }
    if (m_cbs.onStats)
      m_cbs.onStats(s);
  };

  port.setPortName(prof.port);
  port.setBaudRate(prof.baudRate);
  port.setDataBits(static_cast<QSerialPort::DataBits>(prof.dataBits));
  if (prof.parity == QLatin1String("Even")) port.setParity(QSerialPort::EvenParity);
  else if (prof.parity == QLatin1String("Odd")) port.setParity(QSerialPort::OddParity);
  else port.setParity(QSerialPort::NoParity);
  port.setStopBits(prof.stopBits == 2 ? QSerialPort::TwoStop : QSerialPort::OneStop);
  port.setFlowControl(flowControlFromString(prof.flowControl));

  if (!port.open(QIODevice::ReadWrite)) {
    m_portOpen.store(false);
    m_running.store(false);
    exitMessage = QStringLiteral("串口打开失败：%1").arg(port.errorString());
    if (m_cbs.onOpened) m_cbs.onOpened(false, exitMessage);
    publishStats();
    return;
  }

  m_portOpen.store(true);
  m_rtsPin = raw.value(QStringLiteral("rtsOn")).toBool();
  m_dtrPin = raw.value(QStringLiteral("dtrOn")).toBool();
  port.setRequestToSend(m_rtsPin);
  port.setDataTerminalReady(m_dtrPin);
  port.clear(QSerialPort::Input);
  if (m_cbs.onOpened) m_cbs.onOpened(true, QStringLiteral("串口已打开：%1 @ %2").arg(prof.port).arg(prof.baudRate));

  QElapsedTimer clock;
  clock.start();
  qint64 lastBusByteMs = -1;
  qint64 lastTxEndMs = -1;
  qint64 lastFilteredByteMs = -1;

  const int rawGapCfg = raw.value(QStringLiteral("rxFrameGapMs")).toInt();
  const int autoGapMs = qMax(10, static_cast<int>(std::ceil(3.5 * 11.0 * 1000.0 / qMax(1, prof.baudRate))));
  const int frameGapMs = rawGapCfg < 0 ? autoGapMs : rawGapCfg;
  const bool streamMode = (rawGapCfg == 0);

  const bool echoEnabled = raw.value(QStringLiteral("echoFilterEnabled")).toBool();
  const int echoWindowMs = qBound(0, raw.value(QStringLiteral("echoWindowMs")).toInt(), 2000);
  struct EchoBatch {
    QByteArray data;
    qsizetype pos = 0;
    qint64 deadlineMs = 0;
  };
  std::deque<EchoBatch> echoQueue;
  bool echoActive = false;

  const int minIdleCfg = raw.value(QStringLiteral("minBusIdleMs")).toInt();
  const int minIdleMs = minIdleCfg >= 0 ? minIdleCfg
                                        : ((prof.rs485HalfDuplex || prof.protocol == QLatin1String("serial-485")) ? qMax(2, autoGapMs) : 0);

  const bool rtsDirMode = (raw.value(QStringLiteral("rs485Direction")).toString() == QLatin1String("rts"));
  const int rtsLeadMs = qBound(0, raw.value(QStringLiteral("rtsLeadMs")).toInt(), 500);
  const int rtsTrailMs = qBound(0, raw.value(QStringLiteral("rtsTrailMs")).toInt(), 500);

  struct PendingReply {
    qint64 dueMs;
    QByteArray bytes;
  };
  std::vector<PendingReply> pendingReplies;
  QVector<AutoReplyRuleData> localRules;

  {
    std::lock_guard<std::mutex> lock(m_mutex);
    localRules = m_rules;
  }

  QByteArray rxAccum;
  auto pushEcho = [&](const QByteArray& bytes) {
    if (!echoEnabled || bytes.isEmpty() || echoWindowMs <= 0)
      return;
    EchoBatch b;
    b.data = bytes;
    b.deadlineMs = clock.elapsed() + echoWindowMs;
    echoQueue.push_back(b);
    qint64 totalPending = 0;
    for (const auto& eb : echoQueue) totalPending += (eb.data.size() - eb.pos);
    while (totalPending > 8192 && !echoQueue.empty()) {
      totalPending -= (echoQueue.front().data.size() - echoQueue.front().pos);
      echoQueue.pop_front();
    }
    echoActive = !echoQueue.empty();
  };

  auto filterEchoBytes = [&](const QByteArray& in) -> QByteArray {
    if (!echoEnabled || !echoActive)
      return in;
    const qint64 now = clock.elapsed();
    while (!echoQueue.empty() && now > echoQueue.front().deadlineMs)
      echoQueue.pop_front();
    if (echoQueue.empty()) {
      echoActive = false;
      return in;
    }
    QByteArray out;
    out.reserve(in.size());
    for (const char ch : in) {
      while (!echoQueue.empty() && now > echoQueue.front().deadlineMs)
        echoQueue.pop_front();
      if (echoQueue.empty()) {
        echoActive = false;
        out.append(ch);
        continue;
      }
      EchoBatch& front = echoQueue.front();
      if (ch == front.data.at(front.pos)) {
        front.pos += 1;
        if (front.pos >= front.data.size())
          echoQueue.pop_front();
      } else {
        // Mismatch: stop echo matching for this round so real reply bytes are never swallowed.
        echoQueue.clear();
        echoActive = false;
        out.append(ch);
      }
    }
    if (echoQueue.empty()) echoActive = false;
    return out;
  };

  auto sendBytes = [&](const QByteArray& bytes, const QString& tag) -> bool {
    if (bytes.isEmpty() || m_stop.load() || abortLoop)
      return false;

    if (minIdleMs > 0) {
      while (!m_stop.load()) {
        const qint64 lastBus = qMax(lastBusByteMs, lastTxEndMs);
        if (lastBus < 0)
          break;
        const qint64 since = clock.elapsed() - lastBus;
        if (since >= minIdleMs)
          break;
        const qint64 need = minIdleMs - since;
        sleepSmallInterruptible(qMin<qint64>(need, 5), m_stop);
      }
      if (m_stop.load())
        return false;
    }

    if (rtsDirMode) {
      port.setRequestToSend(true);
      if (rtsLeadMs > 0)
        sleepSmallInterruptible(rtsLeadMs, m_stop);
    }

    qint64 writtenTotal = 0;
    bool ok = true;
    while (writtenTotal < bytes.size() && !m_stop.load()) {
      const qint64 n = port.write(bytes.constData() + writtenTotal, bytes.size() - writtenTotal);
      if (n <= 0) {
        if (!port.waitForBytesWritten(300)) {
          ok = false;
          break;
        }
      } else {
        writtenTotal += n;
        if (writtenTotal < bytes.size())
          port.waitForBytesWritten(300);
      }
    }
    if (writtenTotal > 0 && !port.waitForBytesWritten(300)) {
      // flush best-effort; treat timeout only as failure if bytes still queued
    }
    if (writtenTotal != bytes.size()) ok = false;

    if (rtsDirMode) {
      if (rtsTrailMs > 0)
        sleepSmallInterruptible(rtsTrailMs, m_stop);
      port.setRequestToSend(false);
    }

    lastTxEndMs = clock.elapsed();
    if (!ok) {
      abortLoop = true;
      exitMessage = QStringLiteral("串口写入失败：%1").arg(port.errorString());
      return false;
    }

    txBytes += bytes.size();
    txFrames += 1;
    pushEcho(bytes);
    if (m_cbs.onTxSent)
      m_cbs.onTxSent(bytes, tag);
    publishStats();
    return true;
  };

  auto emitRxFrame = [&](const QByteArray& frame) {
    if (frame.isEmpty())
      return;
    rxFrames += 1;
    if (m_cbs.onRxFrame)
      m_cbs.onRxFrame(frame);

    // Auto-reply evaluated on echo-filtered frame bytes; first matching enabled rule wins.
    for (int ri = 0; ri < localRules.size(); ++ri) {
      const AutoReplyRuleData& r = localRules.at(ri);
      if (!r.enabled || r.matchBytes.isEmpty())
        continue;
      bool matched = false;
      if (r.matchType == QLatin1String("exact")) matched = (frame == r.matchBytes);
      else if (r.matchType == QLatin1String("contains")) matched = frame.contains(r.matchBytes);
      else matched = frame.startsWith(r.matchBytes);
      if (matched) {
        localRules[ri].hits += 1;
        QByteArray rep = r.replyBytes;
        if (r.appendCrc16)
          rep = applySerialFraming(r.replyBytes, QByteArray(), QByteArray(), kSerialCkCrc16Modbus, false, false);
        pendingReplies.push_back(PendingReply{clock.elapsed() + r.delayMs, rep});
        {
          std::lock_guard<std::mutex> lock(m_mutex);
          if (!r.id.isEmpty()) {
            for (auto& mr : m_rules) {
              if (mr.id == r.id) { mr.hits += 1; break; }
            }
          } else if (ri < m_rules.size()) {
            m_rules[ri].hits += 1;
          }
        }
        break;
      }
    }
  };

  publishStats();
  qint64 lastStatsMs = clock.elapsed();
  qint64 lastPinPollMs = clock.elapsed();

  while (!m_stop.load() && !abortLoop) {
    const qint64 now = clock.elapsed();

    // 1. Drain command queue.
    std::deque<Cmd> batchCmds;
    {
      std::lock_guard<std::mutex> lock(m_mutex);
      batchCmds.swap(m_cmds);
      localRules = m_rules;
    }
    for (const auto& c : batchCmds) {
      if (m_stop.load() || abortLoop) break;
      if (c.type == 0) {
        sendBytes(c.bytes, c.tag);
      } else if (c.type == 1) {
        port.setRequestToSend(c.rts);
        port.setDataTerminalReady(c.dtr);
        {
          std::lock_guard<std::mutex> lock(m_mutex);
          m_rtsPin = c.rts;
          m_dtrPin = c.dtr;
        }
      }
    }

    // 2. Timed and batch send schedulers.
    TimerState timerSnap;
    {
      std::lock_guard<std::mutex> lock(m_mutex);
      timerSnap = m_timer;
    }
    if (timerSnap.active && now >= timerSnap.nextDueMs && !m_stop.load() && !abortLoop) {
      sendBytes(timerSnap.bytes, QStringLiteral("timer"));
      std::lock_guard<std::mutex> lock(m_mutex);
      m_timer.sentTotal += 1;
      if (m_timer.remaining > 0) {
        m_timer.remaining -= 1;
        if (m_timer.remaining <= 0)
          m_timer.active = false;
      }
      m_timer.nextDueMs = now + m_timer.intervalMs;
    }

    {
      BatchState bSnap;
      {
        std::lock_guard<std::mutex> lock(m_mutex);
        bSnap = m_batch;
      }
      if (bSnap.active && bSnap.index < bSnap.frames.size() && now >= bSnap.nextDueMs && !m_stop.load() && !abortLoop) {
        const QByteArray frameBytes = bSnap.frames.at(bSnap.index);
        sendBytes(frameBytes, QStringLiteral("batch"));
        {
          std::lock_guard<std::mutex> lock(m_mutex);
          m_batch.sentTotal += 1;
          m_batch.index += 1;
          if (m_batch.index >= m_batch.frames.size())
            m_batch.active = false;
          else
            m_batch.nextDueMs = now + m_batch.gapMs;
        }
      }
    }

    // 3. Due auto replies.
    for (size_t i = 0; i < pendingReplies.size();) {
      if (now >= pendingReplies[i].dueMs) {
        const QByteArray bytes = pendingReplies[i].bytes;
        pendingReplies.erase(pendingReplies.begin() + static_cast<ptrdiff_t>(i));
        sendBytes(bytes, QStringLiteral("reply"));
      } else {
        ++i;
      }
    }

    // 4. Read RX bytes.
    if (!m_stop.load() && !abortLoop) {
      const qint64 avail = port.bytesAvailable();
      if (avail > 0) {
        const int toRead = static_cast<int>(qMin<qint64>(avail, 65536));
        QByteArray chunk(toRead, Qt::Uninitialized);
        const qint64 n = port.read(chunk.data(), toRead);
        if (n > 0) {
          chunk.truncate(static_cast<int>(n));
          lastBusByteMs = clock.elapsed();
          const QByteArray filtered = filterEchoBytes(chunk);
          if (!filtered.isEmpty()) {
            rxAccum.append(filtered);
            rxBytes += filtered.size();
            lastFilteredByteMs = clock.elapsed();
          }
        }
      }
      if (!rxAccum.isEmpty()) {
        if (streamMode) {
          emitRxFrame(rxAccum);
          rxAccum.clear();
        } else {
          while (rxAccum.size() >= 65536) {
            emitRxFrame(rxAccum.left(65536));
            rxAccum.remove(0, 65536);
          }
          if (lastFilteredByteMs >= 0 && (clock.elapsed() - lastFilteredByteMs) >= frameGapMs) {
            emitRxFrame(rxAccum);
            rxAccum.clear();
          }
        }
      }
    }

    // 5. Poll pin signals every 250ms & periodic stats update.
    const qint64 now2 = clock.elapsed();
    if (now2 - lastPinPollMs >= 250) {
      lastPinPollMs = now2;
      const int sig = static_cast<int>(port.pinoutSignals());
      cts = (sig & QSerialPort::ClearToSendSignal) != 0;
      dsr = (sig & QSerialPort::DataSetReadySignal) != 0;
      dcd = (sig & QSerialPort::DataCarrierDetectSignal) != 0;
      ri = (sig & QSerialPort::RingIndicatorSignal) != 0;
    }
    if (now2 - lastStatsMs >= 200) {
      lastStatsMs = now2;
      publishStats();
    }

    // 6. Sleep until next RX or a bounded poll timeout.
    if (!m_stop.load() && !abortLoop) {
      int waitMs = 15;
      if (!rxAccum.isEmpty() && !streamMode && lastFilteredByteMs >= 0) {
        const int remain = static_cast<int>(qMax<qint64>(1, frameGapMs - (clock.elapsed() - lastFilteredByteMs)));
        waitMs = qMin(waitMs, remain);
      }
      port.waitForReadyRead(waitMs);
    }
  }

  // Flush any pending un-terminated RX bytes before closing so nothing is lost.
  if (!rxAccum.isEmpty()) {
    emitRxFrame(rxAccum);
    rxAccum.clear();
  }
  if (abortLoop && exitMessage == QStringLiteral("串口已关闭"))
    exitMessage = QStringLiteral("串口异常断开");

  port.close();
  m_portOpen.store(false);
  m_running.store(false);
  publishStats();
  if (m_cbs.onClosed)
    m_cbs.onClosed(exitMessage);
}

} // namespace Sa
