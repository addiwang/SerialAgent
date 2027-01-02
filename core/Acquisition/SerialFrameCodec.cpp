// SerialAgent — Serial assistant framing / escape / encoding implementation (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SerialFrameCodec.h"
#include "SerialFfi.h"

#include <QRegularExpression>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <string>
#else
#  include <iconv.h>
#  include <cerrno>
#endif

namespace Sa {

namespace {

QByteArray codepageConvert(const QByteArray& input, const char* toEnc, const char* fromEnc, int* replacedCount)
{
#ifdef Q_OS_WIN
  if (replacedCount)
    *replacedCount = 0;
  if (input.isEmpty())
    return {};

  const auto cpFor = [](const char* e) -> UINT {
    const QString name = QString::fromLatin1(e).toUpper();
    if (name == QLatin1String("UTF-8") || name == QLatin1String("UTF8"))
      return CP_UTF8;
    if (name == QLatin1String("GBK"))
      return 936;
    if (name == QLatin1String("GB18030"))
      return 54936;
    return 0;
  };

  const UINT srcCp = cpFor(fromEnc);
  const UINT dstCp = cpFor(toEnc);
  if (srcCp == 0 || dstCp == 0)
    return input;

  const int wLen = MultiByteToWideChar(srcCp, 0, input.constData(), input.size(), nullptr, 0);
  if (wLen <= 0) {
    if (replacedCount) *replacedCount = 1;
    return input;
  }
  std::wstring w(static_cast<size_t>(wLen), L'\0');
  MultiByteToWideChar(srcCp, 0, input.constData(), input.size(), &w[0], wLen);

  // Win32 requires lpDefaultChar/lpUsedDefaultChar to be NULL for UTF-8 and GB18030 (54936).
  const int outLen = WideCharToMultiByte(dstCp, 0, w.data(), wLen, nullptr, 0, nullptr, nullptr);
  if (outLen <= 0)
    return input;
  QByteArray out(outLen, Qt::Uninitialized);
  WideCharToMultiByte(dstCp, 0, w.data(), wLen, out.data(), outLen, nullptr, nullptr);
  return out;
#else
  QByteArray out;
  if (input.isEmpty())
    return out;
  iconv_t cd = iconv_open(toEnc, fromEnc);
  if (cd == reinterpret_cast<iconv_t>(-1)) {
    if (replacedCount) *replacedCount = 0;
    return input;
  }
  char* inPtr = const_cast<char*>(input.constData());
  size_t inLeft = static_cast<size_t>(input.size());
  int replaced = 0;

  while (inLeft > 0) {
    char tmp[1024];
    char* outPtr = tmp;
    size_t outLeft = sizeof(tmp);
    const size_t rc = iconv(cd, &inPtr, &inLeft, &outPtr, &outLeft);
    out.append(tmp, static_cast<int>(outPtr - tmp));
    if (rc == static_cast<size_t>(-1)) {
      if (errno == E2BIG)
        continue;
      // EILSEQ or EINVAL: emit '?' and skip one source unit safely.
      out.append('?');
      const uint8_t lead = static_cast<uint8_t>(*inPtr);
      size_t step = 1;
      if ((lead & 0xE0) == 0xC0) step = 2;
      else if ((lead & 0xF0) == 0xE0) step = 3;
      else if ((lead & 0xF8) == 0xF0) step = 4;
      step = qMin(step, inLeft);
      inPtr += step;
      inLeft -= step;
      replaced++;
    }
  }
  iconv_close(cd);
  if (replacedCount) *replacedCount = replaced;
  return out;
#endif
}

QString sanitizeControlChars(const QString& s)
{
  QString out = s;
  out.replace(QLatin1Char('\r'), QString());
  for (int i = 0; i < out.size(); ++i) {
    const ushort u = out.at(i).unicode();
    if ((u < 0x20 && u != '\n' && u != '\t') || u == 0x7F)
      out[i] = QLatin1Char('.');
  }
  return out;
}

int hexVal(QChar c)
{
  const ushort u = c.unicode();
  if (u >= '0' && u <= '9') return static_cast<int>(u - '0');
  if (u >= 'a' && u <= 'f') return static_cast<int>(u - 'a' + 10);
  if (u >= 'A' && u <= 'F') return static_cast<int>(u - 'A' + 10);
  return -1;
}

} // namespace

int checksumTypeFromName(const QString& name)
{
  const QString n = name.trimmed().toLower();
  if (n == QLatin1String("sum8")) return kSerialCkSum8;
  if (n == QLatin1String("xor8")) return kSerialCkXor8;
  if (n == QLatin1String("crc16-modbus") || n == QLatin1String("crc16")) return kSerialCkCrc16Modbus;
  if (n == QLatin1String("crc16-ccitt")) return kSerialCkCrc16Ccitt;
  return kSerialCkNone;
}

QString checksumTypeName(int type)
{
  switch (type) {
    case kSerialCkSum8: return QStringLiteral("sum8");
    case kSerialCkXor8: return QStringLiteral("xor8");
    case kSerialCkCrc16Modbus: return QStringLiteral("crc16-modbus");
    case kSerialCkCrc16Ccitt: return QStringLiteral("crc16-ccitt");
    default: return QStringLiteral("none");
  }
}

bool parseHexInput(const QString& text, QByteArray& out, QString* errorOut)
{
  QString s = text.trimmed();
  if (s.isEmpty()) {
    out.clear();
    return true;
  }
  s.replace(QString::fromLatin1(R"(\x)", 2), QStringLiteral(" "));
  s.replace(QRegularExpression(QStringLiteral("0x"), QRegularExpression::CaseInsensitiveOption), QStringLiteral(" "));
  s.remove(QRegularExpression(QStringLiteral("[\\s,;:\\-]")));
  static const QRegularExpression hexRe(QStringLiteral("^[0-9a-fA-F]*$"));
  if (!hexRe.match(s).hasMatch()) {
    if (errorOut) *errorOut = QStringLiteral("十六进制内容含有非 hex 字符（只允许 0–9、A–F 与分隔空格/逗号）");
    return false;
  }
  if (s.size() % 2 != 0) {
    if (errorOut) *errorOut = QStringLiteral("十六进制位数为奇数（%1 位），请补齐完整字节").arg(s.size());
    return false;
  }
  out = QByteArray::fromHex(s.toLatin1());
  return true;
}

QString bytesToHexSpaced(const QByteArray& bytes)
{
  if (bytes.isEmpty())
    return {};
  QString out;
  out.reserve(bytes.size() * 3);
  const char* hexChars = "0123456789ABCDEF";
  for (int i = 0; i < bytes.size(); ++i) {
    if (i > 0) out.append(QLatin1Char(' '));
    const uint8_t b = static_cast<uint8_t>(bytes.at(i));
    out.append(QLatin1Char(hexChars[(b >> 4) & 0xF]));
    out.append(QLatin1Char(hexChars[b & 0xF]));
  }
  return out;
}

QByteArray encodeTextWithEscapes(const QString& text, const QString& encoding, QString* errorOut)
{
  QByteArray result;
  QString plainRun;

  auto flushPlain = [&]() -> bool {
    if (plainRun.isEmpty())
      return true;
    const QString enc = encoding.toUpper();
    QByteArray part;
    if (enc == QLatin1String("UTF-8") || enc == QLatin1String("UTF8")) {
      part = plainRun.toUtf8();
    } else if (enc == QLatin1String("ASCII")) {
      for (const QChar c : plainRun)
        part.append(c.unicode() <= 0x7F ? c.toLatin1() : char('?'));
    } else if (enc == QLatin1String("GBK") || enc == QLatin1String("GB18030")) {
      const QByteArray utf8 = plainRun.toUtf8();
      part = codepageConvert(utf8, enc == QLatin1String("GBK") ? "GBK" : "GB18030", "UTF-8", nullptr);
    } else {
      part = plainRun.toUtf8();
    }
    result.append(part);
    plainRun.clear();
    return true;
  };

  for (int i = 0; i < text.size(); ++i) {
    const QChar c = text.at(i);
    if (c != QLatin1Char('\\')) {
      plainRun.append(c);
      continue;
    }
    flushPlain();
    if (i + 1 >= text.size()) {
      plainRun.append(QLatin1Char('\\'));
      break;
    }
    const QChar n = text.at(i + 1);
    if (n == QLatin1Char('x') || n == QLatin1Char('X')) {
      if (i + 3 >= text.size() || hexVal(text.at(i + 2)) < 0 || hexVal(text.at(i + 3)) < 0) {
        if (errorOut) *errorOut = QStringLiteral("转义符 \\x 后必须跟两位十六进制数字");
        return {};
      }
      result.append(static_cast<char>((hexVal(text.at(i + 2)) << 4) | hexVal(text.at(i + 3))));
      i += 3;
    } else if (n == QLatin1Char('r')) {
      result.append('\r'); i += 1;
    } else if (n == QLatin1Char('n')) {
      result.append('\n'); i += 1;
    } else if (n == QLatin1Char('t')) {
      result.append('\t'); i += 1;
    } else if (n == QLatin1Char('0')) {
      result.append('\0'); i += 1;
    } else if (n == QLatin1Char('\\')) {
      result.append('\\'); i += 1;
    } else {
      plainRun.append(QLatin1Char('\\'));
    }
  }
  flushPlain();
  return result;
}

QString decodeBytesForDisplay(const QByteArray& raw, const QString& encoding, bool hexMode)
{
  if (hexMode)
    return bytesToHexSpaced(raw);
  if (raw.isEmpty())
    return {};

  const QString enc = encoding.toUpper();
  if (enc == QLatin1String("ASCII")) {
    QString s;
    s.reserve(raw.size());
    for (const char ch : raw) {
      const uint8_t b = static_cast<uint8_t>(ch);
      s.append(b <= 0x7F ? QChar(b) : QLatin1Char('.'));
    }
    return sanitizeControlChars(s);
  }
  if (enc == QLatin1String("GBK") || enc == QLatin1String("GB18030")) {
    const QByteArray utf8 = codepageConvert(raw, "UTF-8", enc == QLatin1String("GBK") ? "GBK" : "GB18030", nullptr);
    return sanitizeControlChars(QString::fromUtf8(utf8));
  }
  return sanitizeControlChars(QString::fromUtf8(raw));
}

QByteArray applySerialFraming(const QByteArray& payload, const QByteArray& header, const QByteArray& tail,
                              int checksumType, bool includeHeader, bool crcHiFirst)
{
  if (checksumType < 0 || checksumType > 4)
    return payload;
  const int cap = payload.size() + header.size() + tail.size() + 16;
  QByteArray out(cap, Qt::Uninitialized);
  uint32_t outLen = 0;
  const int32_t rc = sa_serial_build_frame(
      reinterpret_cast<const uint8_t*>(payload.constData()), static_cast<uint32_t>(payload.size()),
      reinterpret_cast<const uint8_t*>(header.constData()), static_cast<uint32_t>(header.size()),
      reinterpret_cast<const uint8_t*>(tail.constData()), static_cast<uint32_t>(tail.size()),
      static_cast<uint32_t>(checksumType), includeHeader ? 1 : 0, crcHiFirst ? 1 : 0,
      reinterpret_cast<uint8_t*>(out.data()), static_cast<uint32_t>(out.size()), &outLen);
  if (rc != 0 || outLen == 0 || outLen > static_cast<uint32_t>(cap))
    return {};
  out.truncate(static_cast<int>(outLen));
  return out;
}

} // namespace Sa
