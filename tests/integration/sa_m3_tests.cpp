// SerialAgent M3 integration tests (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>

#include "Acquisition/DeviceProfile.h"
#include "Acquisition/ModbusPoller.h"
#include "Acquisition/ModbusSession.h"
#include "Acquisition/WizardController.h"
#include "Core/DataModel/Frame.h"
#include "Gear/GearFfi.h"
#include "Gear/GearLibrary.h"
#include "Gear/GearSession.h"

namespace {

int g_failures = 0;
int g_passes = 0;

void check(bool cond, const QString& label)
{
  if (cond) {
    ++g_passes;
    qInfo().noquote() << "[PASS]" << label;
  } else {
    ++g_failures;
    qInfo().noquote() << "[FAIL]" << label;
  }
}

bool pumpUntil(const std::function<bool()>& pred, int timeoutMs)
{
  QElapsedTimer t;
  t.start();
  while (!pred()) {
    if (t.elapsed() > timeoutMs)
      return false;
    QEventLoop loop;
    QTimer::singleShot(20, &loop, &QEventLoop::quit);
    loop.exec();
  }
  return true;
}

template <typename T>
T runBlockingWithPump(const std::function<T()>& fn, int timeoutMs = 15000)
{
  auto result = std::make_shared<T>();
  auto done = std::make_shared<std::atomic<bool>>(false);
  std::thread worker([fn, result, done]() {
    *result = fn();
    done->store(true);
  });
  pumpUntil([&]() { return done->load(); }, timeoutMs);
  if (worker.joinable())
    worker.join();
  return *result;
}

QByteArray readFixture(const QString& rel)
{
  QString dir = QString::fromLocal8Bit(qgetenv("SA_FIXTURE_DIR"));
  if (dir.isEmpty())
    dir = QStringLiteral(SA_FIXTURE_DIR);
  QFile f(dir + QLatin1Char('/') + rel);
  if (!f.open(QIODevice::ReadOnly))
    return {};
  return f.readAll();
}

std::vector<uint8_t> lebVec(int n)
{
  std::vector<uint8_t> out;
  do {
    uint8_t b = static_cast<uint8_t>(n & 0x7f);
    n >>= 7;
    if (n) b |= 0x80;
    out.push_back(b);
  } while (n);
  return out;
}

std::vector<uint8_t> makeLoopProcessGearWasm(int returnCount)
{
  auto sec = [](uint8_t id, const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> v = {id};
    auto l = lebVec(static_cast<int>(payload.size()));
    v.insert(v.end(), l.begin(), l.end());
    v.insert(v.end(), payload.begin(), payload.end());
    return v;
  };
  auto cat = [](std::vector<uint8_t> a, const std::vector<uint8_t>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
  };
  std::vector<uint8_t> m = {0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00};
  // types: 0 (i32)->i32, 1 (i32)->[ret_count*i32]
  std::vector<uint8_t> tsec = {0x02, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x01, 0x7f, static_cast<uint8_t>(returnCount)};
  if (returnCount == 2) { tsec.push_back(0x7f); tsec.push_back(0x7f); }
  else { tsec.push_back(0x7f); }
  m = cat(m, sec(1, tsec));
  m = cat(m, sec(3, std::vector<uint8_t>{0x02, 0x00, 0x01}));
  m = cat(m, sec(5, std::vector<uint8_t>{0x01, 0x00, 0x01}));
  const char* rname = "reserve_input";
  const char* pname = "process";
  const char* mname = "memory";
  std::vector<uint8_t> exp = {0x03, 0x0d};
  for (int i = 0; i < 13; ++i) exp.push_back(static_cast<uint8_t>(rname[i]));
  exp.push_back(0x00); exp.push_back(0x00);
  exp.push_back(0x07);
  for (int i = 0; i < 7; ++i) exp.push_back(static_cast<uint8_t>(pname[i]));
  exp.push_back(0x00); exp.push_back(0x01);
  exp.push_back(0x06);
  for (int i = 0; i < 6; ++i) exp.push_back(static_cast<uint8_t>(mname[i]));
  exp.push_back(0x02); exp.push_back(0x00);
  m = cat(m, sec(7, exp));
  std::vector<uint8_t> rbody = {0x00, 0x20, 0x00, 0x0b};
  std::vector<uint8_t> pbody;
  if (returnCount == 2) pbody = std::vector<uint8_t>{0x00, 0x41, 0x00, 0x41, 0x00, 0x0b};
  else pbody = std::vector<uint8_t>{0x00, 0x03, 0x7f, 0x0c, 0x00, 0x0b, 0x0b};
  std::vector<uint8_t> code = {0x02};
  for (const auto& c : {rbody, pbody}) {
    auto l = lebVec(static_cast<int>(c.size()));
    code.insert(code.end(), l.begin(), l.end());
    code.insert(code.end(), c.begin(), c.end());
  }
  m = cat(m, sec(10, code));
  return m;
}

QByteArray makeRtuOrAsciiFrame(quint8 t, quint8 h)
{
  QByteArray b;
  b.append(static_cast<char>(0xAA));
  b.append(static_cast<char>(0x55));
  b.append(static_cast<char>(t));
  b.append(static_cast<char>(h));
  b.append(static_cast<char>(t ^ h ^ 0x5A));
  return b;
}

QString findRowValueText(const QVariantList& rows, const QString& name)
{
  for (const auto& r : rows) {
    const auto m = r.toMap();
    if (m.value(QStringLiteral("name")).toString() == name)
      return m.value(QStringLiteral("value")).toString();
  }
  return QString();
}

int runGearPtyMode(const QString& slavePort, int baud, const QString& fixtureWasm)
{
  QTemporaryDir gearDir;
  QTemporaryDir profDir;
  qputenv("SA_GEAR_DIR", gearDir.path().toUtf8());
  qputenv("SA_PROFILE_DIR", profDir.path().toUtf8());

  const QString storageId = Sa::GearLibrary::importWasm(fixtureWasm);
  if (storageId.isEmpty()) {
    qWarning().noquote() << "import failed";
    return 2;
  }

  auto& wc = Sa::WizardController::instance();
  wc.setTransportType(0);
  wc.setPort(slavePort);
  wc.setBaudRate(baud);
  wc.setDataBits(8);
  wc.setParity("None");
  wc.setStopBits(1);
  wc.selectGear(storageId, 1);
  wc.setPollIntervalMs(200);

  wc.startAcquisition();
  pumpUntil([&]() {
    return wc.curveValues().size() >= 4 && !findRowValueText(wc.pointRows(), "temp").isEmpty();
  }, 8000);
  const QVariantList rows = wc.pointRows();
  const double tVal = findRowValueText(rows, "temp").toDouble();
  const double hVal = findRowValueText(rows, "humi").toDouble();
  const int curveN = wc.curveValues().size();
  wc.stopAcquisition();
  wc.setCsvLogging(false);

  qInfo().noquote() << QStringLiteral("Gear PTY rows=%1 temp=%2 humi=%3 curveSamples=%4 traceIn=%5")
                        .arg(rows.size()).arg(tVal).arg(hVal).arg(curveN)
                        .arg(wc.lastGearTrace().value("inHex").toString());
  return (tVal == 25.0 && hVal == 60.0 && curveN >= 4) ? 0 : 3;
}

} // namespace

int main(int argc, char* argv[])
{
  QCoreApplication app(argc, argv);
  const QStringList args = app.arguments();

  QTemporaryDir tmpDir;
  if (!tmpDir.isValid()) {
    qWarning("temp dir invalid");
    return 1;
  }
  qputenv("SA_GEAR_DIR", tmpDir.filePath("gears").toUtf8());
  qputenv("SA_PROFILE_DIR", tmpDir.filePath("profiles").toUtf8());
  qputenv("SA_AGENT_TEST_KEY", "1");

  const QString fV1 = tmpDir.filePath("fixture_v1.wasm");
  const QString fV2 = tmpDir.filePath("fixture_v2.wasm");
  const QString fV2b = tmpDir.filePath("fixture_v2b.wasm");
  const QString fAs = tmpDir.filePath("fixture_as.wasm");
  {
    const auto writeF = [](const QString& p, const QByteArray& b) {
      QFile f(p);
      f.open(QIODevice::WriteOnly);
      f.write(b);
      f.close();
    };
    writeF(fV1, readFixture("serial_frame_v1.wasm"));
    writeF(fV2, readFixture("serial_frame_v2.wasm"));
    writeF(fV2b, readFixture("serial_frame_v2b.wasm"));
    writeF(fAs, readFixture("as_counter_v1.wasm"));
  }

  if (args.contains("--gear-pty")) {
    const int idx = args.indexOf("--gear-pty");
    const int rc = (idx + 3 < args.size())
                     ? runGearPtyMode(args.at(idx + 1), args.at(idx + 2).toInt(), args.at(idx + 3))
                     : 64;
    fflush(nullptr);
    std::_Exit(rc);
  }

  // 1. Modbus grouped batch + hole fallback + inter-frame delay (AC1)
  {
    check(Sa::DeviceProfile().effectiveInterFrameDelayMs() >= 4, "Default serial inter-frame delay computes 3.5-char time (>=4ms at 9600)");
    QTcpServer server;
    QHash<QTcpSocket*, QByteArray> bufs;
    std::atomic<int> requestCount{0};
    std::atomic<int> batchCountSeen{0};
    const QSet<int> holes = {2};

    QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
      while (server.hasPendingConnections()) {
        QTcpSocket* s = server.nextPendingConnection();
        bufs.insert(s, QByteArray());
        QObject::connect(s, &QTcpSocket::destroyed, &server, [&bufs, s]() { bufs.remove(s); });
        QObject::connect(s, &QTcpSocket::readyRead, s, [&, s]() {
          bufs[s] += s->readAll();
          QByteArray& buf = bufs[s];
          while (buf.size() >= 12) {
            const int pduLen = (static_cast<quint8>(buf[4]) << 8) | static_cast<quint8>(buf[5]);
            if (buf.size() < 6 + pduLen)
              break;
            const QByteArray frame = buf.left(6 + pduLen);
            buf.remove(0, 6 + pduLen);
            requestCount++;
            const quint8 unit = static_cast<quint8>(frame[6]);
            const quint8 func = static_cast<quint8>(frame[7]);
            const quint16 start = (static_cast<quint8>(frame[8]) << 8) | static_cast<quint8>(frame[9]);
            const int qty = (static_cast<quint8>(frame[10]) << 8) | static_cast<quint8>(frame[11]);
            if (qty > 2) batchCountSeen++;

            bool hitHole = false;
            for (int w = 0; w < qty; ++w) {
              if (holes.contains(static_cast<int>(start) + w)) hitHole = true;
            }
            QByteArray out;
            out.append(frame[0]); out.append(frame[1]);
            out.append(char(0)); out.append(char(0));
            if (hitHole || func != 3) {
              out.append(char(0)); out.append(char(3));
              out.append(char(unit));
              out.append(char(func | 0x80));
              out.append(char(2));
            } else {
              QByteArray data;
              for (int w = 0; w < qty; ++w) {
                const quint16 addr = static_cast<quint16>(start + w);
                const quint16 val = static_cast<quint16>(100 * (addr + 1)); // 1.00, 2.00... at scale 0.01? use 100 per unit -> scale 0.01
                data.append(char((val >> 8) & 0xFF));
                data.append(char(val & 0xFF));
              }
              const int lenField = 3 + data.size();
              out.append(char((lenField >> 8) & 0xFF));
              out.append(char(lenField & 0xFF));
              out.append(char(unit)); out.append(char(func));
              out.append(char(data.size())); out.append(data);
            }
            s->write(out);
            s->flush();
          }
        });
      }
    });
    check(server.listen(QHostAddress::LocalHost, 0), "M3 Modbus TCP simulator listening");

    Sa::DeviceProfile prof;
    prof.transport = "tcp";
    prof.host = "127.0.0.1";
    prof.tcpPort = server.serverPort();
    prof.protocol = "modbus-tcp";
    prof.interFrameDelayMs = 0;

    // Clean contiguous points at addresses 10,11,12 -> single batch request
    Sa::PointDef p0; p0.name = "p10"; p0.functionCode = 3; p0.address = 10; p0.dataType = "UINT16"; p0.scale = 0.01;
    Sa::PointDef p1 = p0; p1.name = "p11"; p1.address = 11;
    Sa::PointDef p2 = p0; p2.name = "p12"; p2.address = 12;
    prof.points = {p0, p1, p2};

    int reqBefore = requestCount.load();
    auto cyc1 = runBlockingWithPump<Sa::ModbusCycleResult>([&]() {
      Sa::ModbusSession ms;
      QString err;
      ms.open(prof, &err, 1500);
      const auto r = Sa::runModbusGroupedCycle(ms, prof, 1000);
      ms.close();
      return r;
    });
    check(cyc1.okCount == 3 && cyc1.requestCount == 1 && (requestCount.load() - reqBefore) == 1,
          QStringLiteral("Contiguous Modbus points merged into 1 batch request (req=%1 ok=%2)").arg(cyc1.requestCount).arg(cyc1.okCount));
    check(cyc1.rows.size() == 3 && cyc1.rows.at(0).toMap().value("value").toString() == "11.00"
          && cyc1.rows.at(2).toMap().value("value").toString() == "13.00",
          "Grouped batch slice values map back to original point order");

    // Points straddling hole addr 2 -> batch fails, per-point fallback keeps good points and isolates hole
    Sa::PointDef q0 = p0; q0.name = "addr0"; q0.address = 0;
    Sa::PointDef q1 = p0; q1.name = "addr1"; q1.address = 1;
    Sa::PointDef qh = p0; qh.name = "addrHole2"; qh.address = 2;
    Sa::PointDef q3 = p0; q3.name = "addr3"; q3.address = 3;
    Sa::PointDef q4 = p0; q4.name = "addr4"; q4.address = 4;
    prof.points = {q0, q1, qh, q3, q4};
    prof.groupGap = 16;
    auto cyc2 = runBlockingWithPump<Sa::ModbusCycleResult>([&]() {
      Sa::ModbusSession ms;
      QString err;
      ms.open(prof, &err, 1500);
      const auto r = Sa::runModbusGroupedCycle(ms, prof, 1000);
      ms.close();
      return r;
    });
    const QString holeStatus = cyc2.rows.at(2).toMap().value("status").toString();
    check(cyc2.okCount == 4 && holeStatus.contains(QStringLiteral("异常码")),
          QStringLiteral("Batch hole falls back to per-point: 4 good ok, hole reports exception (ok=%1, status=%2)").arg(cyc2.okCount).arg(holeStatus));
    check(cyc2.rows.at(0).toMap().value("value").toString() == "1.00"
          && cyc2.rows.at(1).toMap().value("value").toString() == "2.00"
          && cyc2.rows.at(3).toMap().value("value").toString() == "4.00"
          && !cyc2.values.at(2).isValid()
          && qAbs(cyc2.values.at(3).toDouble() - 4.0) < 1e-6,
          "Fallback rows/values stay index-aligned (hole slot has invalid QVariant)");
  }

  // 2. CSV / JSON point import & export (AC2)
  {
    QVector<Sa::PointDef> pts;
    const QString csv = QString::fromUtf8("\xEF\xBB\xBF") + QStringLiteral(
      "名称;功能码;地址;数据类型;缩放;单位\n\"压力,入口\";3;100;FLOAT32;0.01;MPa\n温度;4;5;UINT16;0.1;°C\n");
    check(Sa::parsePointsCsv(csv, pts) && pts.size() == 2 && pts.at(0).name == "压力,入口"
          && pts.at(0).functionCode == 3 && pts.at(0).registerCount() == 2 && pts.at(1).address == 5,
          "Chinese-header semicolon UTF-8 BOM CSV parses with quoted comma field");

    QVector<Sa::PointDef> keep = pts;
    const QString badCsv = QStringLiteral("名称,地址\n坏点,-5\n");
    QString err;
    check(!Sa::parsePointsCsv(badCsv, pts, &err) && pts.size() == keep.size() && err.contains(QStringLiteral("第 2 行")),
          "Invalid CSV row rejected with row number and existing list untouched");

    const QByteArray csvOut = Sa::exportPointsCsv(pts);
    QVector<Sa::PointDef> re;
    check(Sa::parsePointsCsv(QString::fromUtf8(csvOut), re) && re.size() == pts.size()
          && re.at(0).name == pts.at(0).name && re.at(0).scale == pts.at(0).scale,
          "Export CSV re-imports to equivalent points");

    QFile jf(tmpDir.filePath("points.json"));
    jf.open(QIODevice::WriteOnly);
    jf.write(QJsonDocument(QJsonArray{QJsonObject{{"name","J1"},{"function",3},{"address",7},{"dataType","INT16"}}}).toJson());
    jf.close();
    QVector<Sa::PointDef> fromFile;
    check(Sa::importPointsFromFile(jf.fileName(), fromFile) && fromFile.size() == 1 && fromFile.first().name == "J1",
          "importPointsFromFile auto-detects JSON array file");
  }

  // 3. Raw Rust FFI ABI & sandbox defenses: v1 multivalue rejection, cost-limit trap via C ABI (AC3, AC4)
  {
    auto v1wasm = makeLoopProcessGearWasm(2);
    uint32_t need = 0;
    const int64_t h = sa_gear_load(v1wasm.data(), static_cast<uint32_t>(v1wasm.size()),
                                   nullptr, 0, &need);
    const QString errMsg = h < 0 ? QString::fromUtf8(sa_gear_last_error()) : QString();
    if (h > 0) sa_gear_unload(h);
    check(h < 0 && errMsg.contains(QStringLiteral("v1")),
          QStringLiteral("Legacy v1 multivalue process returns clear unsupported message (%1)").arg(errMsg));

    auto loopWasm = makeLoopProcessGearWasm(1);
    const int64_t hl = sa_gear_load(loopWasm.data(), static_cast<uint32_t>(loopWasm.size()),
                                    nullptr, 0, &need);
    check(hl > 0, "Infinite-loop process Gear loads metadata sandbox OK");
    if (hl > 0) {
      QElapsedTimer timer;
      timer.start();
      uint8_t ob[64], rb[64];
      uint32_t ol = 0, rl = 0;
      const QByteArray input(4, '\x01');
      const int32_t rc = sa_gear_feed(hl, reinterpret_cast<const uint8_t*>(input.constData()), 4,
                                      ob, sizeof(ob), &ol, rb, sizeof(rb), &rl);
      const double elapsed = timer.elapsed() / 1000.0;
      check(rc < 0 && elapsed < 1.5,
            QStringLiteral("Infinite-loop process aborted by cost limit via C ABI in %1s (rc=%2)").arg(elapsed).arg(rc));
      // After trap auto-rebuild, metadata can be unloaded cleanly and sandbox handle freed without crash.
      sa_gear_unload(hl);
      check(true, "Gear sandbox handle unload after cost-limit rebuild is clean");
    }
  }

  // 4. GearLibrary multi-version, conflict guard & version differences (AC5)
  {
    QString err;
    const QString s1 = Sa::GearLibrary::importWasm(fV1, &err);
    check(s1 == QStringLiteral("88001"), QStringLiteral("Import v1 fixture into local Gear library (got %1 %2)").arg(s1, err));
    const QString s2 = Sa::GearLibrary::importWasm(fV2, &err);
    check(s2 == QStringLiteral("88001") && Sa::GearLibrary::versionsFor("88001").size() == 2,
          "Import v2 of same Gear id keeps both versions in cache");
    const QString conflict = Sa::GearLibrary::importWasm(fV2b, &err);
    check(conflict.isEmpty() && err.contains(QStringLiteral("已存在")), "Version ledger rejects same versionCode with different sha256");

    auto runVer = [&](int ver) -> QList<Sa::GearPointSample> {
      Sa::GearSession gs;
      Sa::DeviceProfile gp;
      gp.protocol = "gear"; gp.gearId = "88001"; gp.gearVersionCode = ver; gp.transport = "serial";
      QString e;
      if (!gs.openGear(gp, false, &e)) return {};
      const QByteArray f = makeRtuOrAsciiFrame(25, 60);
      const auto out = gs.feedBytes(f);
      gs.unload();
      return out.ok ? Sa::GearSession::parsePointsFromJson(out.json) : QList<Sa::GearPointSample>();
    };
    const auto v1s = runBlockingWithPump<QList<Sa::GearPointSample>>([runVer]() { return runVer(1); });
    const auto v2s = runBlockingWithPump<QList<Sa::GearPointSample>>([runVer]() { return runVer(0); });
    auto findSample = [](const QList<Sa::GearPointSample>& l, const QString& tag) -> double {
      for (const auto& x : l) { if (x.tag == tag) return x.numeric; }
      return -9999.0;
    };
    check(findSample(v1s, "temp") == 25.0 && findSample(v1s, "humi") == 60.0,
          "Rust no_std Gear (0-arg process) parses AA55 frame -> temp=25 humi=60 on pinned v1");
    check(findSample(v2s, "temp") == 50.0,
          "Gear version rollback verified: latest v2 gives temp=50, rollback v1 gives temp=25");
  }

  // 5. AssemblyScript 1-arg Gear + non-JSON poll + cross-thread guard (AC3)
  {
    QString err;
    const QString asId = Sa::GearLibrary::importWasm(fAs, &err);
    check(asId == QStringLiteral("88002"), QStringLiteral("Import AssemblyScript fixture into Gear library (%1)").arg(asId));

    auto asRun = [&]() {
      Sa::GearSession gs;
      Sa::DeviceProfile gp; gp.protocol = "gear"; gp.gearId = "88002"; gp.gearVersionCode = 1;
      QString e;
      if (!gs.openGear(gp, false, &e)) return qMakePair(QString("ERR:" + e), QByteArray());
      const auto out = gs.feedBytes(QByteArray::fromHex("010203"));
      const auto poll = gs.pollTick(QDateTime::currentMSecsSinceEpoch());
      const int rv = gs.resolvedVersionCode();
      Q_UNUSED(rv);
      gs.unload();
      return qMakePair(out.json + "|" + QString::fromLatin1(poll.rawPoll), out.outBytes);
    };
    const auto asOut = runBlockingWithPump<QPair<QString, QByteArray>>(asRun);
    check(asOut.first == QStringLiteral("{\"sum\":6}|as-poll-ok") && asOut.second == QByteArray::fromHex("5506"),
          QStringLiteral("AssemblyScript Gear (1-arg process) sums bytes and non-JSON poll kept raw (got %1)").arg(asOut.first));

    // Thread contract check on GearSession itself.
    Sa::GearSession gsMain;
    Sa::DeviceProfile gp; gp.protocol = "gear"; gp.gearId = "88001"; gp.gearVersionCode = 1;
    const bool opened = gsMain.openGear(gp, false, &err);
    auto crossOut = std::make_shared<Sa::GearCallOutput>();
    std::thread t([&]() { *crossOut = gsMain.feedBytes(makeRtuOrAsciiFrame(25, 60)); });
    t.join();
    const auto localOut = gsMain.feedBytes(makeRtuOrAsciiFrame(25, 60));
    gsMain.unload();
    check(opened && !crossOut->ok && crossOut->error.contains(QStringLiteral("跨线程")) && localOut.ok && !localOut.outBytes.isEmpty(),
          "GearSession blocks cross-thread feedBytes but works on owning thread and emits serial ACK bytes");
  }

  // 6. WizardController offline replay, Gear profile persistence and compatible project export (AC5)
  {
    auto& wc = Sa::WizardController::instance();
    check(wc.selectGear(QStringLiteral("88001"), 2) && wc.selectedGearVersionLabel() == "2"
          && wc.selectGearVersionAt(wc.gearVersionLabels().size() - 1) && wc.gearVersionCode() == 1
          && wc.selectedGearLabel().contains("v1"),
          "WizardController selectGear + version-index selector switch versions correctly");
    wc.replayGearHex(QStringLiteral("AA 55 19 3C 7F"));
    const bool replayOk = pumpUntil([&]() { return wc.statusText().startsWith(QStringLiteral("回放完成")); }, 5000);
    check(replayOk && wc.pointRows().size() >= 2
          && findRowValueText(wc.pointRows(), "temp").toDouble() == 25.0
          && findRowValueText(wc.pointRows(), "humi").toDouble() == 60.0
          && wc.lastGearTrace().value("inHex").toString().contains("AA 55 19 3C 7F"),
          QStringLiteral("Wizard offline hex replay updates point table and protocol trace (rows=%1, trace=%2)")
            .arg(wc.pointRows().size()).arg(wc.lastGearTrace().value("inHex").toString()));

    Sa::DeviceProfile badProf;
    badProf.protocol = "gear";
    badProf.gearId.clear();
    check(!badProf.validate().isEmpty(), "Gear DeviceProfile validate requires non-empty gearId");

    QString saveErr;
    if (wc.saveCurrentProfile(QStringLiteral("测试Gear档案"), &saveErr)) {
      QString savedId;
      Sa::DeviceProfile loaded;
      // Find by listing via DeviceProfileStore (m_profile id updated on save)
      const auto allProf = Sa::DeviceProfileStore::listProfiles();
      for (const auto& v : allProf) {
        const auto m = v.toMap();
        if (m.value("name").toString() == QStringLiteral("测试Gear档案"))
          Sa::DeviceProfileStore::loadProfileById(m.value("id").toString(), loaded);
      }
      check(loaded.protocol == "gear" && loaded.gearId == "88001" && loaded.gearVersionCode == 1,
            "Gear DeviceProfile saved and reloaded with gearId/version restored");

      const QJsonObject proj = loaded.toCompatibleProjectJson();
      const QJsonArray groups = proj.value("groups").toArray();
      DataModel::Group g;
      check(!groups.isEmpty() && DataModel::read(g, groups.at(0).toObject()),
            "Gear profile compatible ProjectModel group passes native DataModel::read");
    } else {
      check(false, QStringLiteral("Save Gear profile failed: %1").arg(saveErr));
    }
    Q_UNUSED(saveErr);

  }

  // 7. Optional external real-world Gear samples (never committed into git; read-only)
  {
    const QString extDir = QString::fromLocal8Bit(qgetenv("SA_EXTERNAL_GEAR_DIR"));
    if (!extDir.isEmpty()) {
      const QString p10015 = extDir + QStringLiteral("/q02u-plc/dist/10015.wasm");
      if (QFileInfo::exists(p10015)) {
        auto r = runBlockingWithPump<QList<Sa::GearPointSample>>([&]() {
          Sa::GearSession gs;
          Sa::DeviceProfile gp; gp.protocol = "gear"; gp.gearId = "local-test-10015"; gp.transport = "serial";
          // Direct sa_gear_load via library copy into test SA_GEAR_DIR:
          const QString tmpCopy = QDir::temp().absoluteFilePath("sa_ext_10015_test.wasm");
          QFile in(p10015); in.open(QIODevice::ReadOnly);
          QFile::remove(tmpCopy); QFile outF(tmpCopy); outF.open(QIODevice::WriteOnly); outF.write(in.readAll()); outF.close();
          // Use GearLibrary import (will pick numeric id 10015):
          const QString sidExt = Sa::GearLibrary::importWasm(tmpCopy); QFile::remove(tmpCopy);
          gp.gearId = sidExt;
          if (!gs.openGear(gp, false, nullptr)) return QList<Sa::GearPointSample>();
          // bitFrame("X", 0x300, bits): header hex X300 +64\n, X314 (bit 0x14) = 1
          QByteArray frame("MCX300+64\n");
          QByteArray bits(64, '\0'); bits[0x14] = '\x01';
          frame.append(bits);
          QList<Sa::GearPointSample> res;
          const auto out = gs.feedBytes(frame);
          if (out.ok) res = Sa::GearSession::parsePointsFromJson(out.json);
          gs.unload();
          return res;
        });
        bool foundX314 = false;
        for (const auto& s : r) { if (s.tag == "X314" && s.numeric == 1.0) foundX314 = true; }
        check(r.size() >= 960 && foundX314,
              QStringLiteral("External 10015.wasm nested {values,bits} JSON normalized into %1 points incl. X314=1").arg(r.size()));
      }
    }
  }

  {
    auto& wcImp = Sa::WizardController::instance();
    check(wcImp.importGearWasm(fV2) == QStringLiteral("88001"), "WizardController importGearWasm returns storageId and refreshes gearLibrary");
    QFile pcvs(tmpDir.filePath("ui_points.csv"));
    pcvs.open(QIODevice::WriteOnly);
    pcvs.write(QString::fromUtf8("name,function,address,scale\n压力A,3,10,0.5\n压力B,3,11,1.0\n").toUtf8());
    pcvs.close();
    const bool okImp = wcImp.importPointsFile(pcvs.fileName());
    const bool okExp = wcImp.exportPointsToFile(tmpDir.filePath("exported_ui_points.csv"));
    QVector<Sa::PointDef> rePts;
    const bool reOk = okExp && Sa::importPointsFromFile(tmpDir.filePath("exported_ui_points.csv"), rePts, nullptr);
    check(okImp && okExp && reOk && rePts.size() == 2 && rePts.at(0).name == QStringLiteral("压力A")
          && qAbs(rePts.at(0).scale - 0.5) < 1e-9 && rePts.at(1).address == 11,
          "WizardController importPointsFile -> exportPointsToFile -> parse round-trip values match");

  }

  qInfo().noquote() << QStringLiteral("=== M3 tests: %1 passed, %2 failed ===").arg(g_passes).arg(g_failures);
  return g_failures == 0 ? 0 : 1;
}
