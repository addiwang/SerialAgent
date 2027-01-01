// SerialAgent Modbus session bridge (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ModbusSession.h"
#include "DeviceProfile.h"
#include "ModbusFfi.h"

#include <cstring>
#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QSerialPort>
#include <QTcpSocket>

namespace Sa {

namespace {

QString statusMessage(const SaModbusReadResponse& r)
{
  switch (r.status) {
    case kSaMbOk: return QString();
    case -1: return QStringLiteral("请求参数无效");
    case -2: return QStringLiteral("不支持的功能码（Modbus 仅支持 1–4 只读）");
    case -3: return QStringLiteral("串口或网络写入失败");
    case kSaMbErrTimeout: return QStringLiteral("读取响应超时（检查接线、波特率或站号）");
    case -5: return QStringLiteral("CRC 校验失败（可能存在干扰或波特率不匹配）");
    case -6: return QStringLiteral("从站地址（Unit ID）不匹配");
    case kSaMbErrException: return QStringLiteral("设备返回 Modbus 异常码 %1").arg(r.exception_code);
    case -8: return QStringLiteral("响应功能码与请求不一致");
    default: return QStringLiteral("报文格式或 MBAP 校验异常（码 %1）").arg(r.status);
  }
}

} // namespace

bool modbusCbWrite(void* user, const uint8_t* data, size_t n)
{
  auto* s = static_cast<ModbusSession*>(user);
  if (auto* ser = s->m_serial.get()) {
    size_t written = 0;
    while (written < n) {
      const qint64 r = ser->write(reinterpret_cast<const char*>(data + written), static_cast<qint64>(n - written));
      if (r <= 0)
        return false;
      written += static_cast<size_t>(r);
      if (written < n)
        ser->waitForBytesWritten(500);
    }
    return true;
  }
  if (auto* tcp = s->m_tcp.get()) {
    size_t written = 0;
    while (written < n) {
      const qint64 r = tcp->write(reinterpret_cast<const char*>(data + written), static_cast<qint64>(n - written));
      if (r <= 0)
        return false;
      written += static_cast<size_t>(r);
    }
    tcp->flush();
    return true;
  }
  return false;
}

bool modbusCbRead(void* user, uint8_t* dst, size_t n, uint32_t timeoutMs)
{
  auto* s = static_cast<ModbusSession*>(user);
  auto* serial = s->m_serial.get();
  auto* tcp = s->m_tcp.get();
  if (!serial && !tcp)
    return false;

  QElapsedTimer timer;
  timer.start();
  size_t done = 0;
  while (done < n) {
    const qint64 avail = serial ? serial->bytesAvailable() : tcp->bytesAvailable();
    if (avail > 0) {
      const qint64 r = serial
                         ? serial->read(reinterpret_cast<char*>(dst + done), static_cast<qint64>(n - done))
                         : tcp->read(reinterpret_cast<char*>(dst + done), static_cast<qint64>(n - done));
      if (r > 0) {
        done += static_cast<size_t>(r);
        continue;
      }
    }
    const qint64 elapsed = timer.elapsed();
    if (elapsed >= static_cast<qint64>(timeoutMs))
      return false;
    const int remain = static_cast<int>(timeoutMs - elapsed);
    const int step = remain > 100 ? 100 : (remain > 1 ? remain : 1);
    if (serial)
      serial->waitForReadyRead(step);
    else
      tcp->waitForReadyRead(step);
  }
  return true;
}

void modbusCbFlush(void* user)
{
  auto* s = static_cast<ModbusSession*>(user);
  if (auto* ser = s->m_serial.get()) {
    ser->clear(QSerialPort::Input);
  } else if (auto* tcp = s->m_tcp.get()) {
    if (tcp->bytesAvailable() > 0)
      tcp->readAll();
  }
}

ModbusSession::ModbusSession() = default;

ModbusSession::~ModbusSession()
{
  close();
}

bool ModbusSession::open(const DeviceProfile& profile, QString* errorOut, int connectTimeoutMs)
{
  close();
  m_mode = (profile.protocol == QLatin1String("modbus-tcp")) ? 1 : 0;

  if (profile.transport == QLatin1String("serial")) {
    m_mode = 0;
    m_serial = std::make_unique<QSerialPort>();
    m_serial->setPortName(profile.port);
    m_serial->setBaudRate(profile.baudRate);
    m_serial->setDataBits(static_cast<QSerialPort::DataBits>(profile.dataBits));
    if (profile.parity == QLatin1String("Even"))
      m_serial->setParity(QSerialPort::EvenParity);
    else if (profile.parity == QLatin1String("Odd"))
      m_serial->setParity(QSerialPort::OddParity);
    else
      m_serial->setParity(QSerialPort::NoParity);
    m_serial->setStopBits(profile.stopBits == 2 ? QSerialPort::TwoStop : QSerialPort::OneStop);
    m_serial->setFlowControl(QSerialPort::NoFlowControl);
    if (!m_serial->open(QIODevice::ReadWrite)) {
      if (errorOut) *errorOut = m_serial->errorString();
      m_serial.reset();
      return false;
    }
  } else {
    m_tcp = std::make_unique<QTcpSocket>();
    m_tcp->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_tcp->connectToHost(profile.host, static_cast<quint16>(profile.tcpPort));
    if (!m_tcp->waitForConnected(connectTimeoutMs)) {
      if (errorOut) *errorOut = m_tcp->errorString();
      m_tcp.reset();
      return false;
    }
  }
  return true;
}

void ModbusSession::close()
{
  if (m_serial) {
    if (m_serial->isOpen())
      m_serial->close();
    m_serial.reset();
  }
  if (m_tcp) {
    m_tcp->abort();
    m_tcp.reset();
  }
}

bool ModbusSession::isOpen() const
{
  if (m_serial) return m_serial->isOpen();
  if (m_tcp) return m_tcp->state() == QAbstractSocket::ConnectedState;
  return false;
}

namespace {

bool runModbusRaw(ModbusSession* self, uint32_t mode, int functionCode, int startAddress, int quantity,
                  int unitId, int timeoutMs, SaModbusReadResponse& out)
{
  SaModbusReadRequest req{};
  req.mode = mode;
  req.unit_id = static_cast<uint8_t>(unitId);
  req.function_code = static_cast<uint8_t>(functionCode);
  req.start_address = static_cast<uint16_t>(startAddress);
  req.quantity = static_cast<uint16_t>(quantity);
  req.timeout_ms = static_cast<uint32_t>(timeoutMs > 0 ? timeoutMs : 1000);

  SaByteTransport tr{};
  tr.user_data = self;
  tr.write_all = modbusCbWrite;
  tr.read_exact = modbusCbRead;
  tr.flush_input = modbusCbFlush;

  std::memset(&out, 0, sizeof(out));
  sa_modbus_read(&tr, &req, &out);
  return out.status == kSaMbOk;
}

} // namespace

ModbusPointResult ModbusSession::readPoint(const PointDef& def, int unitId, int timeoutMs)
{
  ModbusPointResult res;
  if (!isOpen()) {
    res.error = QStringLiteral("设备连接未打开");
    return res;
  }
  const int qty = (def.functionCode == 1 || def.functionCode == 2) ? 1 : def.registerCount();
  SaModbusReadResponse out;
  runModbusRaw(this, static_cast<uint32_t>(m_mode), def.functionCode, def.address, qty, unitId, timeoutMs, out);
  res.txHex = bytesToHex(out.tx_frame, static_cast<int>(qMin<uint32_t>(out.tx_len, kSaMaxModbusFrame)));
  res.rxHex = bytesToHex(out.rx_frame, static_cast<int>(qMin<uint32_t>(out.rx_len, kSaMaxModbusFrame)));
  if (out.status != kSaMbOk) {
    res.error = statusMessage(out);
    return res;
  }
  if (out.data_offset + out.data_len > out.rx_len || out.data_len > kSaMaxModbusFrame) {
    res.error = QStringLiteral("响应数据区间越界");
    return res;
  }
  bool decodeOk = false;
  const double v = decodePointValue(def, out.rx_frame + out.data_offset, static_cast<int>(out.data_len), &decodeOk);
  if (!decodeOk) {
    res.error = QStringLiteral("点位数据长度不足以解析该数据类型");
    return res;
  }
  res.ok = true;
  res.value = v;
  res.text = QString::number(v, 'f', qBound(0, def.decimals, 6));
  res.rawHex = bytesToHex(out.rx_frame + out.data_offset, static_cast<int>(out.data_len));
  return res;
}

ModbusSession::BlockResult ModbusSession::readBlock(int functionCode, int startAddress, int quantity, int unitId, int timeoutMs)
{
  BlockResult res;
  res.functionCode = functionCode;
  res.startAddress = startAddress;
  res.quantity = quantity;
  if (!isOpen()) {
    res.error = QStringLiteral("设备连接未打开");
    return res;
  }
  SaModbusReadResponse out;
  runModbusRaw(this, static_cast<uint32_t>(m_mode), functionCode, startAddress, quantity, unitId, timeoutMs, out);
  res.txHex = bytesToHex(out.tx_frame, static_cast<int>(qMin<uint32_t>(out.tx_len, kSaMaxModbusFrame)));
  res.rxHex = bytesToHex(out.rx_frame, static_cast<int>(qMin<uint32_t>(out.rx_len, kSaMaxModbusFrame)));
  if (out.status != kSaMbOk) {
    res.error = statusMessage(out);
    return res;
  }
  if (out.data_offset + out.data_len > out.rx_len || out.data_len > kSaMaxModbusFrame) {
    res.error = QStringLiteral("块响应数据区间越界");
    return res;
  }
  res.data = QByteArray(reinterpret_cast<const char*>(out.rx_frame + out.data_offset), static_cast<int>(out.data_len));
  res.ok = true;
  return res;
}

bool ModbusSession::writeRaw(const QByteArray& bytes, QString* errorOut)
{
  if (bytes.isEmpty())
    return true;
  if (!isOpen()) {
    if (errorOut) *errorOut = QStringLiteral("通道未打开");
    return false;
  }
  const bool ok = modbusCbWrite(this, reinterpret_cast<const uint8_t*>(bytes.constData()), static_cast<size_t>(bytes.size()));
  if (!ok && errorOut)
    *errorOut = QStringLiteral("写串口/网络失败");
  return ok;
}

QByteArray ModbusSession::readRaw(int maxBytes, int timeoutMs)
{
  QByteArray out;
  if (!isOpen() || maxBytes <= 0)
    return out;
  const qint64 avail = m_serial ? m_serial->bytesAvailable() : m_tcp->bytesAvailable();
  if (avail <= 0) {
    if (m_serial) m_serial->waitForReadyRead(qMax(1, timeoutMs));
    else m_tcp->waitForReadyRead(qMax(1, timeoutMs));
  }
  const int toRead = qMin(maxBytes, static_cast<int>(m_serial ? m_serial->bytesAvailable() : m_tcp->bytesAvailable()));
  if (toRead > 0) {
    out.resize(toRead);
    const qint64 n = m_serial ? m_serial->read(out.data(), toRead) : m_tcp->read(out.data(), toRead);
    if (n < 0)
      out.clear();
    else
      out.truncate(static_cast<int>(n));
  }
  return out;
}

} // namespace Sa
