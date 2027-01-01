// SerialAgent API key storage (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "KeyStore.h"

#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#else
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#endif

namespace Sa {

namespace {
QString& testMemoryKey()
{
  static QString s_key;
  return s_key;
}
bool useTestMemory()
{
  return qEnvironmentVariableIsSet("SA_AGENT_TEST_KEY");
}

#ifdef Q_OS_MACOS
CFStringRef makeCfStr(const char* s)
{
  return CFStringCreateWithCString(kCFAllocatorDefault, s, kCFStringEncodingUTF8);
}

CFMutableDictionaryRef baseQuery()
{
  CFStringRef service = makeCfStr("com.serialagent.SerialAgent");
  CFStringRef account = makeCfStr("llm-api-key");
  CFMutableDictionaryRef dict = CFDictionaryCreateMutable(kCFAllocatorDefault, 3, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue(dict, kSecClass, kSecClassGenericPassword);
  CFDictionarySetValue(dict, kSecAttrService, service);
  CFDictionarySetValue(dict, kSecAttrAccount, account);
  CFRelease(service);
  CFRelease(account);
  return dict;
}
#else
QString fallbackFile()
{
  const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
  QDir().mkpath(dirPath);
  return dirPath + QStringLiteral("/llm_key.sec");
}
#endif
} // namespace

bool KeyStore::saveKey(const QString& key, QString* errorOut)
{
  const QString trimmed = key.trimmed();
  if (useTestMemory()) {
    testMemoryKey() = trimmed;
    return true;
  }

#ifdef Q_OS_MACOS
  if (trimmed.isEmpty()) {
    clearKey();
    return true;
  }
  const QByteArray utf8 = trimmed.toUtf8();
  CFMutableDictionaryRef q = baseQuery();
  SecItemDelete(q);
  CFDataRef data = CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(utf8.constData()), utf8.size());
  CFDictionarySetValue(q, kSecValueData, data);
  const OSStatus st = SecItemAdd(q, nullptr);
  CFRelease(data);
  CFRelease(q);
  if (st != errSecSuccess) {
    if (errorOut) *errorOut = QStringLiteral("系统钥匙串写入失败（OSStatus %1）").arg(static_cast<qlonglong>(st));
    return false;
  }
  return true;
#else
  QFile f(fallbackFile());
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (errorOut) *errorOut = f.errorString();
    return false;
  }
  f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
  f.write(utf8);
  f.close();
  f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
  return true;
#endif
}

QString KeyStore::loadKey()
{
  if (useTestMemory())
    return testMemoryKey();

#ifdef Q_OS_MACOS
  CFMutableDictionaryRef q = baseQuery();
  CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue);
  CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitOne);
  CFTypeRef item = nullptr;
  const OSStatus st = SecItemCopyMatching(q, &item);
  CFRelease(q);
  if (st != errSecSuccess || !item)
    return QString();
  QString out;
  if (CFGetTypeID(item) == CFDataGetTypeID()) {
    const CFDataRef d = static_cast<CFDataRef>(item);
    out = QString::fromUtf8(reinterpret_cast<const char*>(CFDataGetBytePtr(d)), static_cast<int>(CFDataGetLength(d)));
  }
  CFRelease(item);
  return out;
#else
  QFile f(fallbackFile());
  if (!f.open(QIODevice::ReadOnly))
    return QString();
  return QString::fromUtf8(f.readAll()).trimmed();
#endif
}

void KeyStore::clearKey()
{
  if (useTestMemory()) {
    testMemoryKey().clear();
    return;
  }
#ifdef Q_OS_MACOS
  CFMutableDictionaryRef q = baseQuery();
  SecItemDelete(q);
  CFRelease(q);
#else
  QFile::remove(fallbackFile());
#endif
}

} // namespace Sa
