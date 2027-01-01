// SerialAgent SSE incremental parser (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace Sa {

// RFC-like SSE text/event-stream parser: buffers incomplete lines across chunks,
// joins multi-line "data:" fields per event with '\n', ignores comment lines (':').
class SseParser {
public:
  // Feed raw bytes; returns complete event payloads (without trailing newlines).
  QStringList appendBytes(const QByteArray& chunk);
  void reset();

private:
  void processLine(const QByteArray& rawLine, QStringList& out);

  QByteArray m_buf;
  QString m_data;
  bool m_hasData = false;
};

} // namespace Sa
