/*
 * SerialAgent — Local Gear library implementation (GPL-3.0-or-later)
 *
 * Copyright (C) 2027 Vortek DigiTech
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "GearLibrary.h"
#include "GearFfi.h"

#include <algorithm>
#include <QDateTime>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace Sa {

namespace {

QString safeSegment(const QString& raw)
{
  QString s = raw;
  s.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
  return s.isEmpty() ? QStringLiteral("unknown") : s;
}

QVariantMap readMetaFile(const QString& wasmPath)
{
  QFile jf(wasmPath + QStringLiteral(".json"));
  if (!jf.open(QIODevice::ReadOnly))
    return {};
  const QJsonObject o = QJsonDocument::fromJson(jf.readAll()).object();
  QVariantMap m = o.toVariantMap();
  m.insert(QStringLiteral("filePath"), wasmPath);
  return m;
}

QString gearStorageDir(const QString& storageId)
{
  return GearLibrary::libraryDir() + QLatin1Char('/') + safeSegment(storageId);
}

} // namespace

QString GearLibrary::libraryDir()
{
  const QByteArray envDir = qgetenv("SA_GEAR_DIR");
  if (!envDir.isEmpty())
    return QString::fromLocal8Bit(envDir);
  return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
         + QStringLiteral("/gear-library");
}

QVariantList GearLibrary::listAll()
{
  QVariantList out;
  QDir root(libraryDir());
  root.mkpath(QStringLiteral("."));
  const auto idDirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
  for (const auto& d : idDirs) {
    QDir sub(root.absoluteFilePath(d));
    const auto files = sub.entryList({QStringLiteral("*.wasm")}, QDir::Files, QDir::Name);
    for (const auto& fn : files) {
      const QString wp = sub.absoluteFilePath(fn);
      QVariantMap m = readMetaFile(wp);
      QFileInfo fi(wp);
      if (!m.contains(QStringLiteral("versionCode")))
        m.insert(QStringLiteral("versionCode"), 0);
      m.insert(QStringLiteral("size"), fi.size());
      if (!m.contains(QStringLiteral("key")))
        m.insert(QStringLiteral("key"), QStringLiteral("%1:%2").arg(d).arg(m.value(QStringLiteral("versionCode")).toInt()));
      if (!m.contains(QStringLiteral("storageId")))
        m.insert(QStringLiteral("storageId"), d);
      out.append(m);
    }
  }
  std::sort(out.begin(), out.end(), [](const QVariant& a, const QVariant& b) {
    const auto ma = a.toMap();
    const auto mb = b.toMap();
    if (ma.value(QStringLiteral("storageId")).toString() != mb.value(QStringLiteral("storageId")).toString())
      return ma.value(QStringLiteral("storageId")).toString() < mb.value(QStringLiteral("storageId")).toString();
    return ma.value(QStringLiteral("versionCode")).toInt() < mb.value(QStringLiteral("versionCode")).toInt();
  });
  return out;
}

QVariantMap GearLibrary::findEntry(const QString& storageId, int versionCode)
{
  const QString dirPath = gearStorageDir(storageId);
  QDir dir(dirPath);
  if (!dir.exists())
    return {};
  if (versionCode > 0) {
    const QString wp = dir.absoluteFilePath(QString::number(versionCode) + QStringLiteral(".wasm"));
    if (!QFileInfo::exists(wp))
      return {};
    return readMetaFile(wp);
  }
  const auto files = dir.entryList({QStringLiteral("*.wasm")}, QDir::Files, QDir::Name);
  int bestVer = -1;
  QString bestPath;
  for (const auto& fn : files) {
    const int v = QFileInfo(fn).completeBaseName().toInt();
    if (v > bestVer) {
      bestVer = v;
      bestPath = dir.absoluteFilePath(fn);
    }
  }
  return bestPath.isEmpty() ? QVariantMap() : readMetaFile(bestPath);
}

QVariantList GearLibrary::versionsFor(const QString& storageId)
{
  QVariantList out;
  QDir dir(gearStorageDir(storageId));
  const auto files = dir.entryList({QStringLiteral("*.wasm")}, QDir::Files, QDir::Name);
  QList<int> vers;
  for (const auto& fn : files)
    vers.append(QFileInfo(fn).completeBaseName().toInt());
  std::sort(vers.begin(), vers.end(), [](int a, int b) { return a > b; });
  for (int v : vers)
    out.append(v);
  return out;
}

QString GearLibrary::importWasm(const QString& pathOrUrl, QString* errorOut)
{
  const QString localPath = pathOrUrl.startsWith(QStringLiteral("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
  QFile f(localPath);
  if (!f.open(QIODevice::ReadOnly)) {
    if (errorOut) *errorOut = QStringLiteral("无法读取 .wasm 文件：%1").arg(f.errorString());
    return {};
  }
  const QByteArray wasm = f.readAll();
  f.close();
  if (wasm.size() < 8 || wasm.size() > 32 * 1024 * 1024) {
    if (errorOut) *errorOut = QStringLiteral("Wasm 文件大小异常（须为 8 字节以上、32MB 以内）");
    return {};
  }

  // Validate inside the sandbox synchronously on this thread (same-thread load/unload).
  uint8_t metaBuf[8192];
  uint32_t metaNeeded = 0;
  const int64_t handle = sa_gear_load(reinterpret_cast<const uint8_t*>(wasm.constData()),
                                      static_cast<uint32_t>(wasm.size()),
                                      metaBuf, sizeof(metaBuf) - 1, &metaNeeded);
  if (handle <= 0) {
    const char* err = sa_gear_last_error();
    if (errorOut) *errorOut = QStringLiteral("Gear 沙箱校验未通过：%1").arg(err ? QString::fromUtf8(err) : QStringLiteral("未知错误"));
    return {};
  }
  sa_gear_unload(handle);

  const QJsonObject meta = QJsonDocument::fromJson(QByteArray(reinterpret_cast<const char*>(metaBuf), qMin<uint32_t>(metaNeeded, sizeof(metaBuf) - 1))).object();
  int versionCode = meta.value(QStringLiteral("versionCode")).toInt();
  if (versionCode <= 0)
    versionCode = 1;
  const qint64 gearNumericId = meta.value(QStringLiteral("id")).toVariant().toLongLong();
  const QString sha = QString::fromLatin1(QCryptographicHash::hash(wasm, QCryptographicHash::Sha256).toHex());
  const QString storageId = gearNumericId > 0 ? QString::number(gearNumericId) : (QStringLiteral("local-") + sha.left(12));

  const QString dirPath = gearStorageDir(storageId);
  QDir().mkpath(dirPath);
  const QString dstWasm = dirPath + QLatin1Char('/') + QString::number(versionCode) + QStringLiteral(".wasm");
  const QString dstMeta = dstWasm + QStringLiteral(".json");

  if (QFileInfo::exists(dstWasm)) {
    QFile oldF(dstWasm);
    if (oldF.open(QIODevice::ReadOnly)) {
      const QByteArray oldBytes = oldF.readAll();
      const QString oldSha = QString::fromLatin1(QCryptographicHash::hash(oldBytes, QCryptographicHash::Sha256).toHex());
      if (oldSha != sha) {
        if (errorOut) *errorOut = QStringLiteral("Gear id=%1 的版本 versionCode=%2 已存在但内容不同（请更新 Gear 的 version_code 后再导入）").arg(storageId).arg(versionCode);
        return {};
      }
      return storageId;
    }
  }

  QSaveFile outWasm(dstWasm);
  if (!outWasm.open(QIODevice::WriteOnly) || outWasm.write(wasm) != wasm.size() || !outWasm.commit()) {
    if (errorOut) *errorOut = QStringLiteral("写入 Gear 库失败：%1").arg(outWasm.errorString());
    return {};
  }

  QJsonObject saveMeta = meta;
  saveMeta.insert(QStringLiteral("storageId"), storageId);
  saveMeta.insert(QStringLiteral("versionCode"), versionCode);
  saveMeta.insert(QStringLiteral("key"), QStringLiteral("%1:%2").arg(storageId).arg(versionCode));
  saveMeta.insert(QStringLiteral("sha256"), sha);
  saveMeta.insert(QStringLiteral("originalFile"), QFileInfo(localPath).fileName());
  saveMeta.insert(QStringLiteral("importedAt"), QDateTime::currentDateTime().toString(Qt::ISODate));

  QSaveFile outMeta(dstMeta);
  if (!outMeta.open(QIODevice::WriteOnly) || outMeta.write(QJsonDocument(saveMeta).toJson(QJsonDocument::Indented)) < 0 || !outMeta.commit()) {
    if (errorOut) *errorOut = QStringLiteral("写入 Gear 元数据失败");
    QFile::remove(dstWasm);
    return {};
  }
  return storageId;
}

bool GearLibrary::loadWasmBytes(const QString& storageId, int versionCode, QByteArray& bytesOut,
                                int& resolvedVersionOut, QString* errorOut)
{
  const QVariantMap entry = findEntry(storageId, versionCode);
  if (entry.isEmpty()) {
    if (errorOut) *errorOut = QStringLiteral("本地 Gear 库中未找到插件 %1（版本 %2）").arg(storageId).arg(versionCode);
    return false;
  }
  const QString wp = entry.value(QStringLiteral("filePath")).toString();
  QFile f(wp);
  if (!f.open(QIODevice::ReadOnly)) {
    if (errorOut) *errorOut = QStringLiteral("读取 Gear 文件失败：%1").arg(wp);
    return false;
  }
  bytesOut = f.readAll();
  f.close();
  resolvedVersionOut = entry.value(QStringLiteral("versionCode")).toInt();
  return true;
}

bool GearLibrary::deleteVersion(const QString& storageId, int versionCode)
{
  const QVariantMap entry = findEntry(storageId, versionCode);
  if (entry.isEmpty())
    return false;
  const QString wp = entry.value(QStringLiteral("filePath")).toString();
  QFile::remove(wp + QStringLiteral(".json"));
  const bool ok = QFile::remove(wp);
  QDir parent = QFileInfo(wp).dir();
  if (parent.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).isEmpty())
    parent.removeRecursively();
  return ok;
}

} // namespace Sa
