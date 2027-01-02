/*
 * SerialAgent — Acquisition wizard & session controller (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <atomic>
#include <deque>
#include <memory>
#include <thread>
#include <vector>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QByteArray>
#include <QTimer>

#include "DeviceProfile.h"

class QFile;

namespace Sa {

class SerialRawSession;

class WizardController : public QObject {
  Q_OBJECT

  Q_PROPERTY(int stage READ stage NOTIFY stageChanged)
  Q_PROPERTY(QString stageLabel READ stageLabel NOTIFY stageChanged)
  Q_PROPERTY(int transportType READ transportType WRITE setTransportType NOTIFY profileChanged)
  Q_PROPERTY(QString port READ port WRITE setPort NOTIFY profileChanged)
  Q_PROPERTY(int baudRate READ baudRate WRITE setBaudRate NOTIFY profileChanged)
  Q_PROPERTY(int dataBits READ dataBits WRITE setDataBits NOTIFY profileChanged)
  Q_PROPERTY(QString parity READ parity WRITE setParity NOTIFY profileChanged)
  Q_PROPERTY(int stopBits READ stopBits WRITE setStopBits NOTIFY profileChanged)
  Q_PROPERTY(bool rs485HalfDuplex READ rs485HalfDuplex WRITE setRs485HalfDuplex NOTIFY profileChanged)
  Q_PROPERTY(QString host READ host WRITE setHost NOTIFY profileChanged)
  Q_PROPERTY(int tcpPort READ tcpPort WRITE setTcpPort NOTIFY profileChanged)
  Q_PROPERTY(QString protocol READ protocol WRITE setProtocol NOTIFY profileChanged)
  Q_PROPERTY(int unitId READ unitId WRITE setUnitId NOTIFY profileChanged)
  Q_PROPERTY(int pollIntervalMs READ pollIntervalMs WRITE setPollIntervalMs NOTIFY profileChanged)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(bool acquiring READ acquiring NOTIFY acquiringChanged)
  Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
  Q_PROPERTY(QString lastTxHex READ lastTxHex NOTIFY lastRawChanged)
  Q_PROPERTY(QString lastRxHex READ lastRxHex NOTIFY lastRawChanged)
  Q_PROPERTY(QVariantList pointConfigs READ pointConfigs NOTIFY profileChanged)
  Q_PROPERTY(QVariantList pointRows READ pointRows NOTIFY pointRowsChanged)
  Q_PROPERTY(QVariantList curveValues READ curveValues NOTIFY curveValuesChanged)
  Q_PROPERTY(int curvePointIndex READ curvePointIndex WRITE setCurvePointIndex NOTIFY curvePointIndexChanged)
  Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
  Q_PROPERTY(bool csvLogging READ csvLogging WRITE setCsvLogging NOTIFY csvLoggingChanged)
  Q_PROPERTY(QString csvFilePath READ csvFilePath NOTIFY csvLoggingChanged)
  Q_PROPERTY(QVariantList gearLibrary READ gearLibrary NOTIFY gearLibraryChanged)
  Q_PROPERTY(QVariantList gearLabels READ gearLabels NOTIFY gearLibraryChanged)
  Q_PROPERTY(int selectedGearIndex READ selectedGearIndex NOTIFY profileChanged)
  Q_PROPERTY(QString selectedGearLabel READ selectedGearLabel NOTIFY profileChanged)
  Q_PROPERTY(QVariantList gearVersionLabels READ gearVersionLabels NOTIFY profileChanged)
  Q_PROPERTY(int selectedGearVersionIndex READ selectedGearVersionIndex NOTIFY profileChanged)
  Q_PROPERTY(QString selectedGearVersionLabel READ selectedGearVersionLabel NOTIFY profileChanged)
  Q_PROPERTY(QString gearMetaText READ gearMetaText NOTIFY profileChanged)
  Q_PROPERTY(QVariantList gearVersions READ gearVersions NOTIFY profileChanged)
  Q_PROPERTY(int gearVersionCode READ gearVersionCode WRITE setGearVersionCode NOTIFY profileChanged)
  Q_PROPERTY(QVariantMap lastGearTrace READ lastGearTrace NOTIFY gearTraceChanged)
  Q_PROPERTY(int groupGap READ groupGap WRITE setGroupGap NOTIFY profileChanged)
  Q_PROPERTY(int interFrameDelayMs READ interFrameDelayMs WRITE setInterFrameDelayMs NOTIFY profileChanged)
  Q_PROPERTY(bool gearPollWritesSerial READ gearPollWritesSerial WRITE setGearPollWritesSerial NOTIFY profileChanged)
  Q_PROPERTY(QString profileName READ profileName NOTIFY profileChanged)
  Q_PROPERTY(QString flowControl READ flowControl WRITE setFlowControl NOTIFY profileChanged)
  Q_PROPERTY(QVariantMap rawConfig READ rawConfig NOTIFY profileChanged)
  Q_PROPERTY(QVariantList quickPresets READ quickPresets NOTIFY quickPresetsChanged)
  Q_PROPERTY(QVariantList autoReplyRules READ autoReplyRules NOTIFY autoReplyRulesChanged)
  Q_PROPERTY(bool serialConnected READ serialConnected NOTIFY serialStateChanged)
  Q_PROPERTY(QVariantMap serialStats READ serialStats NOTIFY serialStatsChanged)
  Q_PROPERTY(QStringList serialPortNames READ serialPortNames NOTIFY serialPortsChanged)

public:
  static WizardController& instance();

  int stage() const { return m_stage; }
  QString stageLabel() const;
  int transportType() const { return m_profile.transport == QLatin1String("tcp") ? 1 : 0; }
  QString port() const { return m_profile.port; }
  int baudRate() const { return m_profile.baudRate; }
  int dataBits() const { return m_profile.dataBits; }
  QString parity() const { return m_profile.parity; }
  int stopBits() const { return m_profile.stopBits; }
  bool rs485HalfDuplex() const { return m_profile.rs485HalfDuplex; }
  QString host() const { return m_profile.host; }
  int tcpPort() const { return m_profile.tcpPort; }
  QString protocol() const { return m_profile.protocol; }
  int unitId() const { return m_profile.unitId; }
  int pollIntervalMs() const { return m_profile.pollIntervalMs; }
  bool busy() const { return m_busy; }
  bool acquiring() const { return m_acquiring; }
  QString statusText() const { return m_statusText; }
  QString lastTxHex() const { return m_lastTxHex; }
  QString lastRxHex() const { return m_lastRxHex; }
  QVariantList pointConfigs() const;
  QVariantList pointRows() const { return m_pointRows; }
  QVariantList curveValues() const { return m_curveValues; }
  int curvePointIndex() const { return m_curvePointIndex; }
  QVariantList profiles() const { return m_profiles; }
  bool csvLogging() const { return m_csvLogging; }
  QString csvFilePath() const { return m_csvFilePath; }
  QVariantList gearLibrary() const { return m_gearLibrary; }
  QVariantList gearLabels() const;
  int selectedGearIndex() const;
  QString selectedGearLabel() const;
  QVariantList gearVersionLabels() const;
  int selectedGearVersionIndex() const;
  QString selectedGearVersionLabel() const;
  QString gearMetaText() const;
  QVariantList gearVersions() const;
  int gearVersionCode() const { return m_profile.gearVersionCode; }
  QVariantMap lastGearTrace() const { return m_lastGearTrace; }
  int groupGap() const { return m_profile.groupGap; }
  int interFrameDelayMs() const { return m_profile.interFrameDelayMs; }
  bool gearPollWritesSerial() const { return m_profile.gearPollWritesSerial; }
  QString profileName() const { return m_profile.name; }
  QString flowControl() const { return m_profile.flowControl; }
  QVariantMap rawConfig() const { return m_profile.effectiveRawConfig(); }
  QVariantList quickPresets() const { return m_profile.quickPresets; }
  QVariantList autoReplyRules() const { return m_profile.autoReplyRules; }
  bool serialConnected() const { return m_serialConnected; }
  QVariantMap serialStats() const { return m_serialStats; }
  QStringList serialPortNames() const { return m_serialPortNames; }

  Q_INVOKABLE void setTransportType(int t);
  Q_INVOKABLE void setPort(const QString& v);
  Q_INVOKABLE void setBaudRate(int v);
  Q_INVOKABLE void setDataBits(int v);
  Q_INVOKABLE void setParity(const QString& v);
  Q_INVOKABLE void setStopBits(int v);
  Q_INVOKABLE void setRs485HalfDuplex(bool v);
  Q_INVOKABLE void setHost(const QString& v);
  Q_INVOKABLE void setTcpPort(int v);
  Q_INVOKABLE void setProtocol(const QString& v);
  Q_INVOKABLE void setUnitId(int v);
  Q_INVOKABLE void setPollIntervalMs(int v);
  Q_INVOKABLE void setCurvePointIndex(int v);
  Q_INVOKABLE void setCsvLogging(bool v);
  void setGroupGap(int v);
  void setInterFrameDelayMs(int v);
  void setGearPollWritesSerial(bool v);
  void setGearVersionCode(int v);

  Q_INVOKABLE void refreshGearLibrary();
  Q_INVOKABLE bool selectGear(const QString& storageId, int versionCode);
  Q_INVOKABLE bool selectGearAtIndex(int index);
  Q_INVOKABLE bool selectGearVersionAt(int index);
  Q_INVOKABLE QString importGearWasm(const QString& pathOrUrl);
  Q_INVOKABLE bool deleteGearVersion(const QString& storageId, int versionCode);
  Q_INVOKABLE void replayGearHex(const QString& hexText);
  Q_INVOKABLE bool importPointsFile(const QString& pathOrUrl);
  Q_INVOKABLE bool exportPointsToFile(const QString& pathOrUrl);

  Q_INVOKABLE void setFlowControl(const QString& v);
  Q_INVOKABLE bool setRawValue(const QString& key, const QVariant& value);
  Q_INVOKABLE void refreshSerialPorts();
  Q_INVOKABLE void addQuickPreset();
  Q_INVOKABLE bool updateQuickPreset(int index, const QString& key, const QVariant& value);
  Q_INVOKABLE bool removeQuickPreset(int index);
  Q_INVOKABLE bool moveQuickPreset(int from, int to);
  Q_INVOKABLE bool importQuickPresets(const QString& pathOrUrl);
  Q_INVOKABLE bool exportQuickPresets(const QString& pathOrUrl);
  Q_INVOKABLE void sendQuickPreset(int index);
  Q_INVOKABLE void startBatchPresets(const QVariantList& indices);
  Q_INVOKABLE void addAutoReplyRule();
  Q_INVOKABLE bool updateAutoReplyRule(int index, const QString& key, const QVariant& value);
  Q_INVOKABLE bool removeAutoReplyRule(int index);
  Q_INVOKABLE void clearAutoReplyHits();
  Q_INVOKABLE void openSerialPort();
  Q_INVOKABLE void closeSerialPort();
  Q_INVOKABLE void postRtsDtr(bool rtsOn, bool dtrOn);
  Q_INVOKABLE QString buildFramePreview(const QString& input, bool bareSend);
  Q_INVOKABLE bool sendSerialText(const QString& input, bool bareSend);
  Q_INVOKABLE void startSerialTimer(const QString& input, int intervalMs, int count, bool bareSend);
  Q_INVOKABLE void stopSerialTimer();
  Q_INVOKABLE void startSerialBatch(const QVariantList& indices, int gapMs);
  Q_INVOKABLE void stopSerialBatch();
  Q_INVOKABLE bool saveSerialRawBin(const QString& pathOrUrl, bool includeTx);
  Q_INVOKABLE bool exportSerialLogText(const QString& pathOrUrl);
  Q_INVOKABLE QString recentSerialHexForAi() const;

  Q_INVOKABLE void nextStage();
  Q_INVOKABLE void prevStage();
  Q_INVOKABLE QStringList availableSerialPorts() const;

  Q_INVOKABLE void runProbe();
  Q_INVOKABLE QVariantMap probeOnceBlocking(); // Synchronous (event-pumped off worker thread); used by Agent & tests
  Q_INVOKABLE void startAcquisition();
  Q_INVOKABLE void stopAcquisition();

  Q_INVOKABLE void addDefaultPoint();
  Q_INVOKABLE bool updatePoint(int index, const QString& key, const QVariant& value);
  Q_INVOKABLE bool removePoint(int index);
  Q_INVOKABLE bool applyPointsFromJson(const QString& pointsJson, QString* errorOut = nullptr);

  Q_INVOKABLE QVariantList refreshProfiles();
  Q_INVOKABLE bool saveCurrentProfile(const QString& name, QString* errorOut = nullptr);
  Q_INVOKABLE bool loadProfileById(const QString& id);
  Q_INVOKABLE bool deleteProfileById(const QString& id);
  Q_INVOKABLE bool exportProject(const QString& path, QString* errorOut = nullptr);
  Q_INVOKABLE QString defaultExportPath() const;

  // Unified tool entry. Mutating tools require confirmedByUser == true (enforced here too).
  Q_INVOKABLE QVariantMap callWizardTool(const QString& toolName, const QVariantMap& args, bool confirmedByUser);

  [[nodiscard]] QString summaryForLlm() const;

  static bool isMutatingWizardTool(const QString& toolName);

signals:
  void stageChanged();
  void profileChanged();
  void busyChanged();
  void acquiringChanged();
  void statusChanged();
  void lastRawChanged();
  void pointRowsChanged();
  void curveValuesChanged();
  void curvePointIndexChanged();
  void profilesChanged();
  void csvLoggingChanged();
  void gearLibraryChanged();
  void gearTraceChanged();
  void serialStateChanged();
  void serialStatsChanged();
  void serialPortsChanged();
  void quickPresetsChanged();
  void autoReplyRulesChanged();

  void internalSerialOpened(bool ok, const QString& message);
  void internalSerialClosed(const QString& message);
  void internalSerialRx(const QByteArray& frame);
  void internalSerialTx(const QByteArray& bytes, const QString& tag);
  void internalSerialStats(const QVariantMap& stats);

  // Queued worker -> main thread Gear result updates
  void internalGearUpdate(bool hasSamples, const QVariantList& samples, const QVariantMap& trace, const QString& status);
  void probeCompleted(bool ok, const QString& summary);
  void rawTrafficLogged(const QString& line);

  // Internal worker -> main thread queued signals
  void internalPollRows(const QVariantList& rows, const QVariantList& values, int okCount, int totalCount);
  void internalProbeDone(bool ok, const QString& status, const QVariantList& rows, const QString& txHex, const QString& rxHex);
  void internalAcquireEnded(const QString& status);

public slots:
  void stopAcquisitionSlot() { stopAcquisition(); }

private:
  explicit WizardController(QObject* parent = nullptr);
  ~WizardController() override;
  Q_DISABLE_COPY(WizardController)

  DeviceProfile buildProfile() const;
  void applyProfile(const DeviceProfile& p);
  void emitAllProfileSignals();
  void pushRowsToHistory(const QVariantList& rows, const QVariantList& values);
  void rebuildCurveValues();
  void refreshProfilesList();
  bool openCsvLog();
  void closeCsvLog();
  void runGearAcquisitionThread(const DeviceProfile& prof);
  void clearGearRows();
  std::shared_ptr<SerialRawSession> m_serialSession;
  void teardownSerialSession();
  QByteArray buildSerialFrameBytes(const QString& input, bool bareSend, QString* errorOut) const;
  void queueSerialConsoleLine(const QString& line);
  void flushSerialConsoleLines();
  void handleSerialFrameRecord(const QByteArray& bytes, bool isTx, const QString& tag);

  QTimer* m_serialFlushTimer = nullptr;
  QStringList m_pendingConsoleLines;
  QStringList m_serialLogLines;
  QByteArray m_serialRxRaw;
  QByteArray m_serialAllRaw;
  QVariantList m_serialRecentFrames;
  QVariantMap m_serialStats;
  QStringList m_serialPortNames;
  bool m_serialConnected = false;

private:
  DeviceProfile m_profile;
  int m_stage = 0; // 0 interface, 1 link, 2 protocol, 3 probe, 4 ready
  bool m_busy = false;
  bool m_acquiring = false;
  QString m_statusText = QStringLiteral("就绪：请选择接口或使用「参数表单」开始配置设备");
  QString m_lastTxHex;
  QString m_lastRxHex;
  QVariantList m_pointRows;
  std::vector<std::deque<double>> m_histories;
  QVariantList m_curveValues;
  int m_curvePointIndex = 0;
  QVariantList m_profiles;
  bool m_csvLogging = false;
  QString m_csvFilePath;
  std::unique_ptr<QFile> m_csvFile;
  QVariantList m_gearLibrary;
  QVariantMap m_lastGearTrace;
  QStringList m_gearTagOrder;
  QVariantMap m_gearSampleByTag; // tag -> {name,valueText,unit} row map
  QVariantMap m_gearValuesByTag; // tag -> QVariant numeric value

  std::atomic<bool> m_acqStop{false};
  std::thread m_acqThread;
};

} // namespace Sa
