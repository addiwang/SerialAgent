// SerialAgent — Raw serial (RS-232 / RS-485) assistant session on dedicated worker thread (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <atomic>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include <QByteArray>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

namespace Sa {

struct DeviceProfile;

struct AutoReplyRuleData {
  QString id;
  bool enabled = true;
  QString matchType = QStringLiteral("prefix");
  QByteArray matchBytes;
  QByteArray replyBytes;
  bool appendCrc16 = false;
  int delayMs = 0;
  int hits = 0;
};

struct SerialRawCallbacks {
  std::function<void(bool ok, const QString& message)> onOpened;
  std::function<void(const QString& message)> onClosed;
  std::function<void(const QByteArray& frame)> onRxFrame;
  std::function<void(const QByteArray& bytes, const QString& tag)> onTxSent;
  std::function<void(const QVariantMap& stats)> onStats;
};

// Non-QObject. QSerialPort is constructed, opened, read/written and closed ONLY
// inside the internal worker std::thread (runLoop). Public methods only touch
// mutex-protected command queues and atomics, so they may be called from UI thread.
class SerialRawSession {
public:
  SerialRawSession();
  ~SerialRawSession();
  SerialRawSession(const SerialRawSession&) = delete;
  SerialRawSession& operator=(const SerialRawSession&) = delete;

  bool start(const DeviceProfile& prof, const SerialRawCallbacks& cbs);
  void stop(); // signals stop and joins worker thread (bounded by IO timeouts)
  bool isRunning() const { return m_running.load(); }
  bool isPortOpen() const { return m_portOpen.load(); }

  void postWrite(const QByteArray& bytes, const QString& tag = QString());
  void postSetPins(bool rtsOn, bool dtrOn);

  void startTimer(const QByteArray& bytes, int intervalMs, int totalCount);
  void stopTimer();
  void startBatch(const QVector<QByteArray>& frames, int gapMs);
  void stopBatch();

  void setAutoReplyRules(const QVariantList& rules); // parses hex safely, keeps existing hits by rule index/id
  void clearRuleHits();
  QVariantList ruleStats() const;

  QVariantMap statsSnapshot() const;

private:
  void runLoop(const DeviceProfile& prof);
  static QVector<AutoReplyRuleData> parseRules(const QVariantList& list);

  struct Cmd {
    int type = 0; // 0 write, 1 pins
    QByteArray bytes;
    QString tag;
    bool rts = false;
    bool dtr = false;
  };

  struct TimerState {
    bool active = false;
    QByteArray bytes;
    int intervalMs = 1000;
    int remaining = -1; // -1 = infinite
    qint64 nextDueMs = 0;
    int sentTotal = 0;
  };

  struct BatchState {
    bool active = false;
    QVector<QByteArray> frames;
    int index = 0;
    int gapMs = 50;
    qint64 nextDueMs = 0;
    int sentTotal = 0;
  };

  SerialRawCallbacks m_cbs;
  mutable std::mutex m_mutex;
  std::deque<Cmd> m_cmds;
  QVector<AutoReplyRuleData> m_rules;
  TimerState m_timer;
  BatchState m_batch;
  QVariantMap m_stats;

  std::thread m_thread;
  std::atomic<bool> m_stop{false};
  std::atomic<bool> m_running{false};
  std::atomic<bool> m_portOpen{false};
  bool m_rtsPin = false;
  bool m_dtrPin = false;
};

} // namespace Sa
