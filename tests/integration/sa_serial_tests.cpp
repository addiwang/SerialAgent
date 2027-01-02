// SerialAgent M3.5 serial assistant tests (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdio>
#include <cstdlib>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimer>

#include "Acquisition/DeviceProfile.h"
#include "Acquisition/SerialFrameCodec.h"
#include "Acquisition/WizardController.h"
#include "Agent/AgentController.h"

namespace {

int g_pass = 0;
int g_fail = 0;

void check(bool ok, const QString& label)
{
  if (ok) { ++g_pass; qInfo().noquote() << "[PASS]" << label; }
  else { ++g_fail; qInfo().noquote() << "[FAIL]" << label; }
}

bool pumpUntil(const std::function<bool()>& pred, int timeoutMs)
{
  QElapsedTimer t;
  t.start();
  while (!pred()) {
    if (t.elapsed() > timeoutMs)
      return false;
    QEventLoop loop;
    QTimer::singleShot(15, &loop, &QEventLoop::quit);
    loop.exec();
  }
  return true;
}

void pumpMs(int ms)
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    QEventLoop loop;
    QTimer::singleShot(20, &loop, &QEventLoop::quit);
    loop.exec();
  }
}

QString compactHex(const QString& hexText)
{
  QString s = hexText;
  s.remove(' ');
  return s.toUpper();
}

int runSerialPtyCase(const QString& mode, const QString& port, int baud, const QString& outFile)
{
  auto& wc = Sa::WizardController::instance();
  wc.setTransportType(0);
  wc.setBaudRate(baud);
  wc.setDataBits(8);
  wc.setParity("None");
  wc.setStopBits(1);

  if (mode == "passthrough") {
    wc.setProtocol("serial-232");
    wc.setPort(port);
    wc.openSerialPort();
    const bool opened = pumpUntil([&]() { return wc.serialConnected(); }, 4000);
    bool sendOk = wc.sendSerialText("AA 55 01", true);
    pumpMs(400);
    const QVariantMap st1 = wc.serialStats();
    const bool rxOk = pumpUntil([&]() { return wc.serialStats().value("rxBytes").toLongLong() >= 4; }, 3000);
    const bool sentWhenClosed = [&]() {
      wc.closeSerialPort();
      return wc.sendSerialText("FF", true);
    }();
    const bool closed = !wc.serialConnected();
    return (opened && sendOk && rxOk && st1.value("txBytes").toLongLong() == 3 && !sentWhenClosed && closed) ? 0 : 11;
  }

  if (mode == "framing_echo") {
    wc.setProtocol("serial-232");
    wc.setPort(port);
    wc.setRawValue("txInputMode", "hex");
    wc.setRawValue("txHeaderHex", "AA 55");
    wc.setRawValue("txTailHex", "0D 0A");
    wc.setRawValue("txChecksum", "sum8");
    wc.setRawValue("txChecksumIncludeHeader", false);
    const QString pv = compactHex(wc.buildFramePreview("01 02", false));
    const bool pvOk = pv.startsWith("AA550102030D0A");
    wc.openSerialPort();
    const bool opened = pumpUntil([&]() { return wc.serialConnected(); }, 4000);
    const bool sent = wc.sendSerialText("01 02", false);
    pumpMs(350);
    return (pvOk && opened && sent) ? 0 : 12;
  }

  if (mode == "split") {
    wc.setProtocol("serial-232");
    wc.setPort(port);
    wc.setRawValue("rxFrameGapMs", 60);
    wc.openSerialPort();
    const bool opened = pumpUntil([&]() { return wc.serialConnected(); }, 4000);
    pumpMs(250);
    // Python driver sends two spaced segments + 70KB continuous burst on fixed schedule.
    pumpMs(1100);
    const QVariantMap st = wc.serialStats();
    const qlonglong rxB = st.value("rxBytes").toLongLong();
    const qlonglong rxF = st.value("rxFrames").toLongLong();
    wc.closeSerialPort();
    pumpMs(150);
    const bool saved = wc.saveSerialRawBin(outFile, false);
    qInfo().noquote() << QStringLiteral("split rxBytes=%1 rxFrames=%2").arg(rxB).arg(rxF);
    return (opened && saved && rxB == 70007 && rxF >= 4) ? 0 : 13; // seg1(2) -> 2 frames? >=4 total (seg1,seg2, >=2 burst frames)
  }

  if (mode == "485_echo_idle") {
    wc.setProtocol("serial-485");
    wc.setPort(port);
    wc.setRawValue("echoFilterEnabled", true);
    wc.setRawValue("rxFrameGapMs", 30);
    wc.setRawValue("minBusIdleMs", 40);
    // Ensure config applied before open (setRawValue accepts while not connected).
    wc.openSerialPort();
    const bool opened = pumpUntil([&]() { return wc.serialConnected(); }, 4000);
    pumpMs(50);
    const bool s1 = wc.sendSerialText("01 03 00 00", true);
    // Dynamic handshake: wait until Python's echo+reply actually arrive & frame completes.
    pumpUntil([&]() { return wc.serialStats().value("rxBytes").toLongLong() >= 5; }, 3000);
    pumpMs(80); // allow frame-gap cut and stats publish
    const QVariantMap stEcho = wc.serialStats();
    const bool echoClean = (stEcho.value("rxBytes").toInt() == 5) && (stEcho.value("rxFrames").toInt() == 1)
                           && wc.recentSerialHexForAi().contains("01 03 02 00 2A")
                           && !wc.recentSerialHexForAi().contains("RX 01 03 00 00");
    const bool b1 = wc.sendSerialText("11 22", true);
    const bool b2 = wc.sendSerialText("33 44", true);
    pumpMs(300);
    wc.closeSerialPort();
    return (opened && s1 && echoClean && b1 && b2) ? 0 : 14;
  }

  if (mode == "timer_batch_reply") {
    wc.setProtocol("serial-232");
    wc.setPort(port);
    wc.setRawValue("rxFrameGapMs", 20);
    wc.setRawValue("minBusIdleMs", 0);
    wc.openSerialPort();
    const bool opened = pumpUntil([&]() { return wc.serialConnected(); }, 4000);
    pumpMs(150);

    wc.startSerialTimer("AA", 80, 4, true);
    const bool timerDone = pumpUntil([&]() {
      return !wc.serialStats().value("timerActive").toBool() && wc.serialStats().value("timerSentTotal").toInt() == 4;
    }, 4000);

    while (!wc.autoReplyRules().isEmpty()) wc.removeAutoReplyRule(0);
    while (!wc.quickPresets().isEmpty()) wc.removeQuickPreset(0);
    wc.addQuickPreset(); wc.updateQuickPreset(0, "name", "A"); wc.updateQuickPreset(0, "text", "AA11"); wc.updateQuickPreset(0, "inputMode", "hex");
    wc.addQuickPreset(); wc.updateQuickPreset(1, "name", "B"); wc.updateQuickPreset(1, "text", "BB22"); wc.updateQuickPreset(1, "inputMode", "hex");
    wc.addQuickPreset(); wc.updateQuickPreset(2, "name", "C"); wc.updateQuickPreset(2, "text", "CC33"); wc.updateQuickPreset(2, "inputMode", "hex");
    wc.addQuickPreset(); wc.updateQuickPreset(3, "name", "D"); wc.updateQuickPreset(3, "text", "FF"); wc.updateQuickPreset(3, "inputMode", "hex"); wc.updateQuickPreset(3, "enabled", false);

    wc.startSerialBatch({}, 60);
    const bool batchDone = pumpUntil([&]() {
      return !wc.serialStats().value("batchActive").toBool() && wc.serialStats().value("batchSentTotal").toInt() == 3;
    }, 4000);

    // Auto reply rule 1 (prefix AA 01 -> AA 02 10 + CRC, delay 60ms) and overlapping rule 2 (must NOT fire).
    wc.addAutoReplyRule();
    wc.updateAutoReplyRule(0, "matchHex", "AA 01");
    wc.updateAutoReplyRule(0, "replyHex", "AA 02 10");
    wc.updateAutoReplyRule(0, "appendCrc16", true);
    wc.updateAutoReplyRule(0, "delayMs", 60);
    wc.updateAutoReplyRule(0, "matchType", "prefix");
    wc.addAutoReplyRule();
    wc.updateAutoReplyRule(1, "matchHex", "AA");
    wc.updateAutoReplyRule(1, "replyHex", "FF");
    wc.updateAutoReplyRule(1, "delayMs", 5);

    pumpMs(2500);
    const int hits1 = wc.autoReplyRules().value(0).toMap().value("hitCount").toInt();
    const int hits2 = wc.autoReplyRules().value(1).toMap().value("hitCount").toInt();

    wc.updateAutoReplyRule(0, "enabled", false);
    pumpMs(500);
    const int hitsAfterDisable = wc.autoReplyRules().value(0).toMap().value("hitCount").toInt();

    wc.closeSerialPort();
    const bool ok = opened && timerDone && batchDone && hits1 == 3 && hits2 == 0 && hitsAfterDisable == 3;
    qInfo().noquote() << QStringLiteral("timerDone=%1 batchDone=%2 hits=%3/%4 afterDisable=%5")
                        .arg(timerDone).arg(batchDone).arg(hits1).arg(hits2).arg(hitsAfterDisable);
    return ok ? 0 : 15;
  }

  return 64;
}

} // namespace

int main(int argc, char* argv[])
{
  QCoreApplication app(argc, argv);
  qputenv("SA_AGENT_TEST_KEY", "1");
  QTemporaryDir tmpDir;
  qputenv("SA_PROFILE_DIR", tmpDir.path().toUtf8());
  qputenv("SA_GEAR_DIR", (tmpDir.path() + "/gears").toUtf8());

  const QStringList args = app.arguments();
  if (args.contains("--serial-case")) {
    const int idx = args.indexOf("--serial-case");
    const int rc = runSerialPtyCase(args.value(idx + 1), args.value(idx + 2), args.value(idx + 3).toInt(), args.value(idx + 4));
    fflush(nullptr);
    std::_Exit(rc);
  }

  // ---- Unit tests: Hex & escape parsing & iconv encodings (AC2) ----
  {
    QByteArray b;
    check(Sa::parseHexInput("AA 55,0x01\\x02-03", b) && b == QByteArray::fromHex("AA55010203"),
          "parseHexInput handles spaces/commas/0x/\\x prefixes");
    check(!Sa::parseHexInput("ABC", b, nullptr) && !Sa::parseHexInput("GG", b, nullptr),
          "Odd-length and non-hex input rejected");

    const QByteArray crlf = Sa::encodeTextWithEscapes("AT\\r\\n", "UTF-8");
    check(crlf == QByteArray("AT\r\n", 4), "Escape \\r\\n decodes to CR LF bytes");
    const QByteArray gbk = Sa::encodeTextWithEscapes("温度", "GBK");
    check(gbk == QByteArray::fromHex("CEC2B6C8"), "GBK encoding of 温度 yields CE C2 B6 C8");
    const QByteArray gb18030 = Sa::encodeTextWithEscapes("温度\\x0A", "GB18030");
    check(gb18030 == QByteArray::fromHex("CEC2B6C80A") && Sa::decodeBytesForDisplay(gb18030, "GB18030", false).startsWith("温度"),
          "GB18030 mixed text + raw \\x0A escape round-trip");
    check(Sa::decodeBytesForDisplay(QByteArray::fromHex("CEC2B6C8"), "GBK", false) == QString::fromUtf8("温度"),
          "GBK decode back to 温度");
  }

  // ---- Framing vectors via Rust C ABI (AC2) ----
  {
    const QByteArray mb = Sa::applySerialFraming(QByteArray::fromHex("010300000001"), {}, {}, Sa::kSerialCkCrc16Modbus, true, false);
    check(mb == QByteArray::fromHex("010300000001840A"), "Rust CRC16-Modbus framing produces 84 0A wire bytes");

    const QByteArray s1 = Sa::applySerialFraming(QByteArray::fromHex("0102"), QByteArray::fromHex("AA55"), QByteArray::fromHex("0D0A"), Sa::kSerialCkSum8, true, false);
    const QByteArray s2 = Sa::applySerialFraming(QByteArray::fromHex("0102"), QByteArray::fromHex("AA55"), QByteArray::fromHex("0D0A"), Sa::kSerialCkSum8, false, false);
    check(s1 == QByteArray::fromHex("AA550102020D0A") && s2 == QByteArray::fromHex("AA550102030D0A"),
          "Sum8 with/without header inclusion differs correctly and tail follows checksum");

    const QByteArray c1 = Sa::applySerialFraming("123456789", {}, {}, Sa::kSerialCkCrc16Ccitt, true, false);
    const QByteArray c2 = Sa::applySerialFraming("123456789", {}, {}, Sa::kSerialCkCrc16Ccitt, true, true);
    check(c1 == QByteArray("123456789", 9) + QByteArray::fromHex("B129")
          && c2 == QByteArray("123456789", 9) + QByteArray::fromHex("29B1"),
          "CRC16-CCITT-FALSE check value 0x29B1 respects byte-order flag");
  }

  // ---- DeviceProfile validation & serialization (AC7) ----
  {
    Sa::DeviceProfile p;
    p.protocol = "serial-485";
    p.transport = "serial";
    p.port = "/dev/cu.test";
    p.baudRate = 115200;
    p.flowControl = "rtscts";
    p.rs485HalfDuplex = true;
    p.rawConfig.insert("txChecksum", "crc16-modbus");
    p.rawConfig.insert("rxFrameGapMs", 45);
    p.rawConfig.insert("echoFilterEnabled", true);
    p.quickPresets = QVariantList{QVariantMap{{"name", "查询温度"}, {"text", "01 03"}, {"inputMode", "hex"}, {"enabled", true}}};
    p.autoReplyRules = QVariantList{QVariantMap{{"id", "r1"}, {"enabled", true}, {"matchType", "exact"},
                                                {"matchHex", "AA01"}, {"replyHex", "BB02"}, {"appendCrc16", true}, {"delayMs", 25}}};
    check(p.validate().isEmpty(), "serial-485 profile passes validate() with empty points list");

    const QJsonObject js = p.toJson();
    Sa::DeviceProfile q;
    check(Sa::DeviceProfile::fromJson(js, q) && q.flowControl == "rtscts"
          && q.rawConfig.value("rxFrameGapMs").toInt() == 45 && q.quickPresets.size() == 1
          && q.quickPresets.first().toMap().value("name").toString() == QString::fromUtf8("查询温度")
          && q.autoReplyRules.first().toMap().value("appendCrc16").toBool(),
          "Full serial profile fields/presets/rules round-trip through JSON");

    QString savedId, err;
    check(Sa::DeviceProfileStore::saveProfile(p, &savedId, &err), "Save serial DeviceProfile to store");
    Sa::DeviceProfile loaded;
    check(Sa::DeviceProfileStore::loadProfileById(savedId, loaded) && loaded.protocol == "serial-485"
          && loaded.quickPresets.size() == 1, "Reload serial profile from store restores protocol and presets");

    const auto builtins = Sa::DeviceProfileStore::builtinTemplates();
    bool found232 = false, found485 = false;
    for (const auto& bt : builtins) {
      if (bt.protocol == "serial-232") found232 = true;
      if (bt.protocol == "serial-485" && bt.rawConfig.value("echoFilterEnabled").toBool()) found485 = true;
    }
    check(builtins.size() >= 4 && found232 && found485, "Two built-in RS-232/RS-485 templates present alongside Modbus templates");
  }

  // ---- Wizard setProtocol defaults & AI confirmation gates (AC7) ----
  {
    auto& wc = Sa::WizardController::instance();
    wc.setProtocol("serial-485");
    check(wc.rs485HalfDuplex() && wc.rawConfig().value("echoFilterEnabled").toBool(),
          "setProtocol(serial-485) applies half-duplex and echo filter defaults");
    wc.setProtocol("serial-232");
    check(!wc.rs485HalfDuplex() && wc.protocol() == "serial-232",
          "setProtocol(serial-232) applies RS-232 defaults");

    wc.setProtocol("modbus-tcp");
    check(wc.transportType() == 1, "setProtocol(modbus-tcp) syncs transportType to 1 (TCP)");
    wc.setProtocol("modbus-rtu");
    check(wc.transportType() == 0, "setProtocol(modbus-rtu) syncs transportType to 0 (serial)");
    wc.setProtocol("serial-232");
    wc.setTransportType(0);
    check(wc.protocol() == "serial-232", "setTransportType(0) preserves serial-232 protocol");
    wc.setTransportType(1);
    check(wc.protocol() == "modbus-tcp" && wc.transportType() == 1,
          "setTransportType(1) switches protocol to modbus-tcp");
    wc.setProtocol("serial-232");

    check(Sa::WizardController::isMutatingWizardTool("send_serial_hex")
          && Sa::WizardController::isMutatingWizardTool("open_serial_session")
          && Sa::WizardController::isMutatingWizardTool("add_auto_reply_rule")
          && !Sa::WizardController::isMutatingWizardTool("get_serial_session_state"),
          "Serial write/open/rule tools classified mutating; state query read-only");

    wc.setPort("nonexistent-pty-for-gate");
    const QVariantMap r1 = wc.callWizardTool("open_serial_session", {}, false);
    const QVariantMap r2 = wc.callWizardTool("send_serial_hex", {{"hex", "AA55"}}, false);
    const int rulesBefore = wc.autoReplyRules().size();
    const QVariantMap r3 = wc.callWizardTool("add_auto_reply_rule", {{"matchHex", "AA"}, {"replyHex", "BB"}}, false);
    check(!r1.value("ok").toBool() && r1.value("needsConfirmation").toBool()
          && !r2.value("ok").toBool() && !wc.serialConnected()
          && !r3.value("ok").toBool() && wc.autoReplyRules().size() == rulesBefore,
          "Unconfirmed serial AI tools return needsConfirmation with zero state change");

    const QVariantMap ro = wc.callWizardTool("get_serial_session_state", {}, false);
    check(ro.value("ok").toBool() && ro.contains("recentHex"), "Read-only get_serial_session_state executes without confirmation");

    const QJsonArray schemas = Sa::AgentController::toolSchemas();
    QStringList names;
    for (const auto& s : schemas)
      names.append(s.toObject().value("function").toObject().value("name").toString());
    bool allPresent = true;
    for (const char* n : {"get_serial_session_state", "open_serial_session", "close_serial_session", "send_serial_hex", "add_auto_reply_rule"}) {
      if (!names.contains(QString::fromLatin1(n))) allPresent = false;
    }
    check(allPresent, "AgentController exposes all 5 serial tool schemas to LLM");
  }

  qInfo().noquote() << QStringLiteral("=== Serial unit tests: %1 passed, %2 failed ===").arg(g_pass).arg(g_fail);
  return g_fail == 0 ? 0 : 1;
}
