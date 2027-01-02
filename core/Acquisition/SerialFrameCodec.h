// SerialAgent — Serial assistant framing / escape / encoding helpers (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QString>

namespace Sa {

enum SerialChecksumType {
  kSerialCkNone = 0,
  kSerialCkSum8 = 1,
  kSerialCkXor8 = 2,
  kSerialCkCrc16Modbus = 3,
  kSerialCkCrc16Ccitt = 4,
};

int checksumTypeFromName(const QString& name); // none|sum8|xor8|crc16-modbus|crc16-ccitt
QString checksumTypeName(int type);

bool parseHexInput(const QString& text, QByteArray& out, QString* errorOut = nullptr);
QString bytesToHexSpaced(const QByteArray& bytes);

QByteArray encodeTextWithEscapes(const QString& text, const QString& encoding, QString* errorOut = nullptr);
QString decodeBytesForDisplay(const QByteArray& raw, const QString& encoding, bool hexMode);

QByteArray applySerialFraming(const QByteArray& payload, const QByteArray& header, const QByteArray& tail,
                              int checksumType, bool includeHeader, bool crcHiFirst);

} // namespace Sa
