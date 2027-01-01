/*
 * SerialAgent — Local Gear library with multi-version cache (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Sa {

class GearLibrary {
public:
  static QString libraryDir();
  static QVariantList listAll(); // flat entries: {storageId, key, id, versionCode, name, type, description, timerMs, memoryPages, filePath, sha256, size}
  static QVariantMap findEntry(const QString& storageId, int versionCode); // versionCode <= 0 -> latest
  static QVariantList versionsFor(const QString& storageId); // int versionCodes descending

  // Returns storageId on success, empty string on failure (message in errorOut).
  static QString importWasm(const QString& pathOrUrl, QString* errorOut = nullptr);
  static bool loadWasmBytes(const QString& storageId, int versionCode, QByteArray& bytesOut,
                            int& resolvedVersionOut, QString* errorOut = nullptr);
  static bool deleteVersion(const QString& storageId, int versionCode);
};

} // namespace Sa
