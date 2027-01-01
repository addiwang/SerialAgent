// SerialAgent Modbus session bridge (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <memory>
#include <QString>

class QSerialPort;
class QTcpSocket;

namespace Sa {

struct DeviceProfile;
struct PointDef;

struct ModbusPointResult {
  bool ok = false;
  double value = 0.0;
  QString text;
  QString rawHex;
  QString txHex;
  QString rxHex;
  QString error;
};

bool modbusCbWrite(void* user, const uint8_t* data, size_t n);
bool modbusCbRead(void* user, uint8_t* dst, size_t n, uint32_t timeoutMs);
void modbusCbFlush(void* user);

// Non-QObject RAII wrapper around QSerialPort / QTcpSocket. Must be opened and used
// on the SAME worker thread that constructs it (Qt socket blocking calls).
class ModbusSession {
public:
  ModbusSession();
  ~ModbusSession();
  ModbusSession(const ModbusSession&) = delete;
  ModbusSession& operator=(const ModbusSession&) = delete;

  bool open(const DeviceProfile& profile, QString* errorOut, int connectTimeoutMs = 1500);
  void close();
  bool isOpen() const;

  struct BlockResult {
    bool ok = false;
    int functionCode = 3;
    int startAddress = 0;
    int quantity = 0;
    QByteArray data; // register bytes (2 per register) or packed coil bits
    QString txHex;
    QString rxHex;
    QString error;
  };

  BlockResult readBlock(int functionCode, int startAddress, int quantity, int unitId, int timeoutMs);
  ModbusPointResult readPoint(const PointDef& def, int unitId, int timeoutMs);
  bool writeRaw(const QByteArray& bytes, QString* errorOut = nullptr);
  QByteArray readRaw(int maxBytes, int timeoutMs);

private:
  friend bool modbusCbWrite(void*, const uint8_t*, size_t);
  friend bool modbusCbRead(void*, uint8_t*, size_t, uint32_t);
  friend void modbusCbFlush(void*);

  std::unique_ptr<QSerialPort> m_serial;
  std::unique_ptr<QTcpSocket> m_tcp;
  int m_mode = 0;
};

} // namespace Sa
