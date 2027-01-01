// SerialAgent API key storage (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

namespace Sa {

class KeyStore {
public:
  static bool saveKey(const QString& key, QString* errorOut = nullptr);
  static QString loadKey();
  static void clearKey();
  static bool hasKey() { return !loadKey().isEmpty(); }
};

} // namespace Sa
