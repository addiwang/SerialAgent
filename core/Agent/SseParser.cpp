// SerialAgent SSE incremental parser (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SseParser.h"

namespace Sa {

QStringList SseParser::appendBytes(const QByteArray& chunk)
{
  m_buf.append(chunk);
  QStringList out;

  int pos = 0;
  while (pos < m_buf.size()) {
    const int nl = m_buf.indexOf('\n', pos);
    if (nl < 0)
      break;
    QByteArray line = m_buf.mid(pos, nl - pos);
    pos = nl + 1;
    if (line.endsWith('\r'))
      line.chop(1);
    processLine(line, out);
  }

  if (pos > 0)
    m_buf.remove(0, pos);
  return out;
}

void SseParser::processLine(const QByteArray& rawLine, QStringList& out)
{
  if (rawLine.isEmpty()) {
    if (m_hasData) {
      out.append(m_data);
      m_data.clear();
      m_hasData = false;
    }
    return;
  }

  const QByteArray trimmed = rawLine.trimmed();
  if (trimmed.startsWith(':'))
    return; // comment / keepalive

  const int colon = rawLine.indexOf(':');
  QByteArray field = colon >= 0 ? rawLine.left(colon) : rawLine;
  QByteArray value = colon >= 0 ? rawLine.mid(colon + 1) : QByteArray();
  if (value.startsWith(' '))
    value = value.mid(1);

  if (field == "data") {
    if (m_hasData)
      m_data.append(QLatin1Char('\n'));
    m_data.append(QString::fromUtf8(value));
    m_hasData = true;
  }
}

void SseParser::reset()
{
  m_buf.clear();
  m_data.clear();
  m_hasData = false;
}

} // namespace Sa
