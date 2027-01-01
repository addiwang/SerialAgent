// SerialAgent M2 integration tests (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <thread>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>

#include "Acquisition/DeviceProfile.h"
#include "Acquisition/ModbusSession.h"
#include "Acquisition/WizardController.h"
#include "Agent/AgentController.h"
#include "Agent/KeyStore.h"
#include "Agent/SseParser.h"
#include "Core/DataModel/Frame.h"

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
    QTimer::singleShot(25, &loop, &QEventLoop::quit);
    loop.exec();
  }
  return true;
}

QByteArray sseEvent(const QByteArray& jsonBody)
{
  return "data: " + jsonBody + "\n\n";
}

QByteArray toolCallSse(const QByteArray& callId, const QByteArray& name, const QByteArray& argsJson)
{
  // Escape quotes in arguments string for valid JSON wrapper
  QByteArray escapedArgs;
  for (char c : argsJson) {
    if (c == '"') escapedArgs += "\\\"";
    else if (c == '\\') escapedArgs += "\\\\";
    else escapedArgs += c;
  }
  QByteArray payload = "{\"choices\":[{\"index\":0,\"delta\":{\"tool_calls\":[{\"index\":0,\"id\":\"" + callId
            + "\",\"type\":\"function\",\"function\":{\"name\":\"" + name + "\",\"arguments\":\""
            + escapedArgs + "\"}}]}}]}";

  QByteArray body = sseEvent(payload);
  body += "data: [DONE]\n\n";
  return body;
}

QByteArray textSse(const QByteArray& textUtf8)
{
  QByteArray escaped;
  for (char c : textUtf8) {
    if (c == '"') escaped += "\\\"";
    else escaped += c;
  }
  QByteArray body = sseEvent("{\"choices\":[{\"index\":0,\"delta\":{\"content\":\"" + escaped + "\"}}]}");
  body += "data: [DONE]\n\n";
  return body;
}

QByteArray httpSseResponse(const QByteArray& sseBody)
{
  return "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\nConnection: close\r\nContent-Length: "
         + QByteArray::number(sseBody.size()) + "\r\n\r\n" + sseBody;
}

// Runs fake RTU Modbus TCP-like RTU responder over PTY when invoked with --pty-slave-test
int runPtyProbe(const QString& port, int baud)
{
  auto& wc = Sa::WizardController::instance();
  wc.setTransportType(0);
  wc.setProtocol("modbus-rtu");
  wc.setPort(port);
  wc.setBaudRate(baud);
  wc.setDataBits(8);
  wc.setParity("None");
  wc.setStopBits(1);
  wc.setUnitId(1);
  wc.setPollIntervalMs(500);

  QString err;
  QString points = QStringLiteral(
    "[{\"name\":\"温度\",\"function\":3,\"address\":0,\"dataType\":\"UINT16\",\"scale\":0.1,\"unit\":\"°C\",\"decimals\":1},"
    "{\"name\":\"湿度\",\"function\":3,\"address\":1,\"dataType\":\"UINT16\",\"scale\":0.1,\"unit\":\"%\",\"decimals\":1}]");
  if (!wc.applyPointsFromJson(points, &err)) {
    qWarning().noquote() << "applyPoints failed:" << err;
    return 3;
  }
  const QVariantMap res = wc.probeOnceBlocking();
  const bool ok = res.value("ok").toBool();
  const auto rows = res.value("rows").toList();
  qInfo().noquote() << "PTY probe result:" << res.value("status").toString()
                    << "row0=" << (rows.isEmpty() ? QVariant() : rows.first().toMap().value("value"));
  // Simulated registers 256 (=25.6 deg C) and 482 (=48.2 %)
  const bool valsOk = !rows.isEmpty() && rows.first().toMap().value("value").toString() == QStringLiteral("25.6")
                      && rows.size() > 1 && rows.at(1).toMap().value("value").toString() == QStringLiteral("48.2");

  wc.setPollIntervalMs(200);
  wc.setCsvLogging(true);
  wc.startAcquisition();
  QElapsedTimer acqTimer;
  acqTimer.start();
  while (acqTimer.elapsed() < 6000 && wc.curveValues().size() < 3) {
    QEventLoop loop;
    QTimer::singleShot(50, &loop, &QEventLoop::quit);
    loop.exec();
  }
  wc.stopAcquisition();
  wc.setCsvLogging(false);
  const int curveCount = wc.curveValues().size();

  QFile csvFile(wc.csvFilePath());
  int csvRows = -1;
  if (csvFile.open(QIODevice::ReadOnly)) {
    const auto lines = QString::fromUtf8(csvFile.readAll()).remove(QChar(0xFEFF)).split(QLatin1Char('\n'));
    csvRows = 0;
    for (const auto& ln : lines) {
      if (!ln.trimmed().isEmpty() && !ln.startsWith(QLatin1String("epoch_ms")))
        ++csvRows;
    }
  }
  qInfo().noquote() << QStringLiteral("PTY periodic curve samples: %1, CSV data rows: %2").arg(curveCount).arg(csvRows);
  return (ok && valsOk && curveCount >= 3 && csvRows >= 2) ? 0 : 2;
}

} // namespace

int main(int argc, char* argv[])
{
  QCoreApplication app(argc, argv);
  qputenv("SA_AGENT_TEST_KEY", "1");

  const QStringList args = app.arguments();
  if (args.contains("--probe-pty")) {
    const int idx = args.indexOf("--probe-pty");
    if (idx + 2 >= args.size())
      return 64;
    const int rc = runPtyProbe(args.at(idx + 1), args.at(idx + 2).toInt());
    fflush(nullptr);
    std::_Exit(rc);
  }

  QTemporaryDir tmpDir;
  check(tmpDir.isValid(), "temporary profile directory created");
  qputenv("SA_PROFILE_DIR", tmpDir.path().toUtf8());

  // 1. SSE parser edge cases
  {
    Sa::SseParser p;
    QStringList all;
    const QByteArray stream = ": keep-alive\r\ndata: {\"a\":\r\ndata: 1}\r\n\r\ndata: [DONE]\n\n";
    for (int i = 0; i < stream.size(); i += 3)
      all.append(p.appendBytes(stream.mid(i, 3)));
    check(all.size() == 2 && all.at(0) == QStringLiteral("{\"a\":\n1}") && all.at(1) == QStringLiteral("[DONE]"),
          "SSE parser handles split multi-line data and comments");
  }

  // 2. Point decoding (endianness & float)
  {
    Sa::PointDef pt;
    pt.dataType = "INT16"; pt.scale = 0.5; pt.offset = 0;
    const uint8_t negBytes[2] = {0xFF, 0x9C};
    bool ok = false;
    const double v = Sa::decodePointValue(pt, negBytes, 2, &ok);
    check(ok && qAbs(v - (-50.0)) < 1e-9, "INT16 big-endian negative decode with scale");

    Sa::PointDef fpt;
    fpt.dataType = "FLOAT32"; fpt.byteOrder = "ABCD";
    const uint8_t f15[4] = {0x3F, 0xC0, 0x00, 0x00}; // 1.5f
    const double fv = Sa::decodePointValue(fpt, f15, 4, &ok);
    check(ok && qAbs(fv - 1.5) < 1e-5, "FLOAT32 ABCD decode = 1.5");
    const uint8_t f15cdab[4] = {0x00, 0x00, 0x3F, 0xC0};
    fpt.byteOrder = "CDAB";
    const double fv2 = Sa::decodePointValue(fpt, f15cdab, 4, &ok);
    check(ok && qAbs(fv2 - 1.5) < 1e-5, "FLOAT32 CDAB word-swap decode = 1.5");
  }

  // 3. DeviceProfile & compatible project JSON round-trip
  {
    Sa::DeviceProfile p = Sa::DeviceProfileStore::builtinTemplates().first();
    p.name = "车间1#温湿度";
    QJsonObject obj = p.toJson();
    Sa::DeviceProfile back;
    check(Sa::DeviceProfile::fromJson(obj, back) && back.name == p.name && back.points.size() == p.points.size(),
          "DeviceProfile JSON serialize/deserialize round-trip");

    QString saveErr;
    QString savedId;
    bool saved = Sa::DeviceProfileStore::saveProfile(back, &savedId, &saveErr);
    Sa::DeviceProfile loaded;
    check(saved && Sa::DeviceProfileStore::loadProfileById(savedId, loaded) && loaded.name == back.name,
          "DeviceProfileStore saves and reloads from profiles dir");

    p.port = QStringLiteral("ttyUSB0");
    const QJsonObject proj = p.toCompatibleProjectJson();
    const QJsonArray groups = proj.value("groups").toArray();
    DataModel::Group g;
    const bool gOk = !groups.isEmpty() && DataModel::read(g, groups.at(0).toObject());
    check(gOk && g.title == p.name && g.datasets.size() == static_cast<size_t>(p.points.size())
          && g.datasets.at(0).title == p.points.first().name && g.datasets.at(0).units == p.points.first().unit,
          "Compatible ProjectModel group JSON passes native DataModel::read");

    const QString expPath = tmpDir.filePath("exported.ssproj.json");
    QString exErr;
    const bool exOk = Sa::DeviceProfile::exportCompatibleProject(p, expPath, &exErr);
    QFile ef(expPath);
    check(exOk && ef.open(QIODevice::ReadOnly) && !QJsonDocument::fromJson(ef.readAll()).isNull(),
          "Compatible project JSON exported to disk as valid JSON");
  }

  // 4. Wizard tool gate defense-in-depth
  {
    auto& wc = Sa::WizardController::instance();
    wc.setUnitId(1);
    const auto r1 = wc.callWizardTool("set_transport_params", {{QStringLiteral("unitId"), 8}}, false);
    check(!r1.value("ok").toBool() && r1.value("needsConfirmation").toBool() && wc.unitId() == 1,
          "Mutating wizard tool rejected without confirmed flag");
    const auto r2 = wc.callWizardTool("set_transport_params", {{QStringLiteral("unitId"), 8}}, true);
    check(r2.value("ok").toBool() && wc.unitId() == 8,
          "Mutating wizard tool executes when confirmed");
  }

  // 5. Real Modbus TCP session through local QTcpServer simulator + periodic acquisition
  {
    QTcpServer modbusServer;
    QList<QTcpSocket*> clients;
    QObject::connect(&modbusServer, &QTcpServer::newConnection, &modbusServer, [&]() {
      while (modbusServer.hasPendingConnections()) {
        QTcpSocket* s = modbusServer.nextPendingConnection();
        clients.append(s);
        QObject::connect(s, &QTcpSocket::readyRead, s, [s]() {
          QByteArray req = s->readAll();
          while (req.size() >= 12) {
            const int pduLen = (static_cast<quint8>(req[4]) << 8) | static_cast<quint8>(req[5]);
            if (req.size() < 6 + pduLen)
              break;
            const QByteArray frame = req.left(6 + pduLen);
            req.remove(0, 6 + pduLen);

            const quint8 unit = static_cast<quint8>(frame[6]);
            const quint8 func = static_cast<quint8>(frame[7]);
            const quint16 start = (static_cast<quint8>(frame[8]) << 8) | static_cast<quint8>(frame[9]);
            QByteArray out;
            out.append(frame[0]); out.append(frame[1]); // tid
            out.append(char(0)); out.append(char(0));   // protocol id
            if (start == 99) {
              out.append(char(0)); out.append(char(3)); // len = 3 (unit+func+exc)
              out.append(char(unit));
              out.append(char(func | 0x80));
              out.append(char(2));
            } else {
              const int qtyReq = (static_cast<quint8>(frame[10]) << 8) | static_cast<quint8>(frame[11]);
              const int nWords = qMax(1, qMin(qtyReq, 32));
              QByteArray data;
              for (int w = 0; w < nWords; ++w) {
                const quint16 addr = static_cast<quint16>(start + w);
                const quint16 val = static_cast<quint16>(400 + 82 * addr);
                data.append(char((val >> 8) & 0xFF));
                data.append(char(val & 0xFF));
              }
              const int lenField = 3 + data.size();
              out.append(char((lenField >> 8) & 0xFF));
              out.append(char(lenField & 0xFF));
              out.append(char(unit));
              out.append(char(func));
              out.append(char(data.size()));
              out.append(data);
            }
            s->write(out);
          }
          s->flush();
        });
      }
    });
    check(modbusServer.listen(QHostAddress::LocalHost, 0), "Local Modbus TCP simulator listening");

    auto& wc = Sa::WizardController::instance();
    wc.setTransportType(1);
    wc.setHost("127.0.0.1");
    wc.setTcpPort(modbusServer.serverPort());
    wc.setProtocol("modbus-tcp");
    wc.setUnitId(1);
    wc.setPollIntervalMs(200);
    const QString tcpPts = QStringLiteral(
      "[{\"name\":\"温度\",\"function\":3,\"address\":0,\"dataType\":\"UINT16\",\"scale\":0.1,\"unit\":\"°C\",\"decimals\":1},"
      "{\"name\":\"湿度\",\"function\":3,\"address\":1,\"dataType\":\"UINT16\",\"scale\":0.1,\"unit\":\"%\",\"decimals\":1}]");
    QString perr;
    wc.applyPointsFromJson(tcpPts, &perr);

    const QVariantMap probe = wc.probeOnceBlocking();
    const QVariantList rows = probe.value("rows").toList();
    check(probe.value("ok").toBool() && rows.size() == 2
          && rows.at(0).toMap().value("value").toString() == "40.0"
          && rows.at(1).toMap().value("value").toString() == "48.2",
          QStringLiteral("Wizard probeOnceBlocking reads Modbus TCP via Rust engine (got %1)").arg(probe.value("status").toString()));

    // Exception address 99 -> graceful error report
    wc.updatePoint(0, "address", 99);
    const QVariantMap excProbe = wc.probeOnceBlocking();
    const QVariantList excRows = excProbe.value("rows").toList();
    const QString row0Status = excRows.isEmpty() ? QString() : excRows.first().toMap().value("status").toString();
    check(row0Status.contains(QStringLiteral("异常码")),
          QStringLiteral("Modbus exception response surfaces readable error status (got %1)").arg(row0Status));
    wc.updatePoint(0, "address", 0);

    wc.startAcquisition();
    const bool sampled = pumpUntil([&]() { return wc.curveValues().size() >= 3; }, 4000);
    check(wc.acquiring() && sampled && wc.pointRows().size() == 2, "Periodic acquisition thread updates point rows and curve samples");
    wc.stopAcquisition();
    check(!wc.acquiring(), "stopAcquisition stops worker thread cleanly");
  }

  // 6. Mock DeepSeek SSE server + AgentController tool loop & confirmation gate
  {
    QTcpServer httpServer;
    QVector<QByteArray> script;
    QStringList bodies;
    QObject::connect(&httpServer, &QTcpServer::newConnection, &httpServer, [&]() {
      while (httpServer.hasPendingConnections()) {
        QTcpSocket* s = httpServer.nextPendingConnection();
        auto buf = std::make_shared<QByteArray>();
        QObject::connect(s, &QTcpSocket::readyRead, s, [s, buf, &script, &bodies]() {
          buf->append(s->readAll());
          const int hdrEnd = buf->indexOf("\r\n\r\n");
          if (hdrEnd < 0)
            return;
          const QByteArray hdr = buf->left(hdrEnd);
          int contentLen = 0;
          for (const QByteArray& line : hdr.split('\n')) {
            if (line.toLower().startsWith("content-length:"))
              contentLen = line.mid(15).trimmed().toInt();
          }
          if (buf->size() < hdrEnd + 4 + contentLen)
            return;
          bodies.append(QString::fromUtf8(buf->mid(hdrEnd + 4, contentLen)));

          if (script.isEmpty()) {
            s->disconnectFromHost();
            return;
          }
          const QByteArray resp = httpSseResponse(script.takeFirst());
          // Send in small pieces with 2ms gaps to stress SSE fragmentation
          auto pos = std::make_shared<int>(0);
          auto sendMore = std::make_shared<std::function<void()>>();
          *sendMore = [s, resp, pos, sendMore]() {
            if (*pos >= resp.size() || s->state() != QAbstractSocket::ConnectedState) {
              if (s->state() == QAbstractSocket::ConnectedState)
                s->disconnectFromHost();
              return;
            }
            const int step = qMin(13 + (*pos % 29), resp.size() - *pos);
            s->write(resp.mid(*pos, step));
            s->flush();
            *pos += step;
            QTimer::singleShot(2, s, *sendMore);
          };
          (*sendMore)();
        });
      }
    });
    check(httpServer.listen(QHostAddress::LocalHost, 0), "Mock LLM HTTP SSE server listening");

    auto& agent = Sa::AgentController::instance();
    agent.setBaseUrl("http://127.0.0.1:" + QString::number(httpServer.serverPort()));
    agent.setModel("deepseek-chat");
    agent.setApiKey("sk-test-memory-key");

    // B1: read-only tool runs without confirmation, loop continues to final text
    agent.clearChat();
    script = {
      toolCallSse("call_ls1", "list_serial_ports", "{}"),
      textSse("已经为你列出串口列表。")
    };
    bodies.clear();
    agent.sendUserMessage("帮我看看有哪些串口");
    const bool b1Done = pumpUntil([&]() {
      return !agent.busy() && !agent.waitingConfirmation()
             && bodies.size() == 2
             && !agent.chatItems().isEmpty();
    }, 15000) && pumpUntil([&]() {
      for (const auto& v : agent.chatItems()) {
        const auto m = v.toMap();
        if (m.value("kind") == "assistant" && m.value("text").toString().contains("已经为你列出串口"))
          return true;
      }
      return false;
    }, 3000);

    bool hasToolResultMsg = false;
    bool hasConfirmCard = false;
    for (const auto& v : agent.chatItems())
      if (v.toMap().value("kind") == "confirm") hasConfirmCard = true;
    if (bodies.size() >= 2) {
      const QJsonObject req2 = QJsonDocument::fromJson(bodies.at(1).toUtf8()).object();
      for (const auto& mv : req2.value("messages").toArray()) {
        const auto mo = mv.toObject();
        if (mo.value("role").toString() == "tool" && mo.value("tool_call_id").toString() == "call_ls1")
          hasToolResultMsg = true;
      }
    }
    check(b1Done && hasToolResultMsg && !hasConfirmCard, "Agent read-only tool auto-executes and feeds result back to LLM");

    // B2: mutating tool blocks on confirmation and does not modify state before approval
    auto& wc = Sa::WizardController::instance();
    wc.setUnitId(2);
    agent.clearChat();
    script = {
      toolCallSse("call_u7", "set_transport_params", "{\"unitId\":7}"),
      textSse("好的，已按你的意愿取消站号修改。")
    };
    bodies.clear();
    agent.sendUserMessage("把 Modbus 站号改成 7");
    const bool gotConfirm = pumpUntil([&]() { return agent.waitingConfirmation(); }, 10000);
    QString confirmId;
    for (const auto& v : agent.chatItems())
      if (v.toMap().value("kind") == "confirm")
        confirmId = v.toMap().value("toolCallId").toString();
    check(gotConfirm && wc.unitId() == 2, "Agent mutating tool does NOT touch WizardController before user approval");

    agent.respondConfirmation(confirmId, false);
    check(wc.unitId() == 2, "Unit id unchanged immediately after rejection");
    const bool rejectFinished = pumpUntil([&]() {
      for (const auto& v : agent.chatItems()) {
        const auto m = v.toMap();
        if (m.value("kind") == "assistant" && m.value("text").toString().contains("取消站号修改"))
          return true;
      }
      return false;
    }, 10000);
    bool auditHasReject = false;
    for (const auto& v : agent.auditLog())
      if (v.toMap().value("decision").toString() == "rejected") auditHasReject = true;
    check(rejectFinished && wc.unitId() == 2 && auditHasReject, "Rejected tool keeps state unchanged and is audited as rejected");

    // B3: approval executes immediately
    agent.clearChat();
    script = {
      toolCallSse("call_u11", "set_transport_params", "{\"unitId\":11}"),
      textSse("站号 11 已设置。")
    };
    bodies.clear();
    agent.sendUserMessage("站号改成 11 吧");
    pumpUntil([&]() { return agent.waitingConfirmation(); }, 10000);
    QString confirmId2;
    for (const auto& v : agent.chatItems())
      if (v.toMap().value("kind") == "confirm")
        confirmId2 = v.toMap().value("toolCallId").toString();
    agent.respondConfirmation(confirmId2, true);
    const bool appliedImmediately = (wc.unitId() == 11);
    const bool approveFinished = pumpUntil([&]() {
      for (const auto& v : agent.chatItems()) {
        const auto m = v.toMap();
        if (m.value("kind") == "assistant" && m.value("text").toString().contains("站号 11 已设置"))
          return true;
      }
      return false;
    }, 10000);
    check(appliedImmediately && approveFinished && !agent.busy(), "Approved tool applies on click and LLM summarizes result");

    agent.stopTurn();
    agent.clearApiKey();
  }

  qInfo().noquote() << QString("=== M2 tests: %1 passed, %2 failed ===").arg(g_passes).arg(g_failures);
  return g_failures == 0 ? 0 : 1;
}
