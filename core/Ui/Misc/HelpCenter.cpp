/*
 * Serial Studio
 * https://serial-studio.com/
 *
 * Copyright (C) 2020–2025 Alex Spataru
 *
 * This file is dual-licensed:
 *
 * - Under the GNU GPLv3 (or later) for builds that exclude Pro modules.
 * - Under the Serial Studio Commercial License for builds that include
 *   any Pro functionality.
 *
 * You must comply with the terms of one of these licenses, depending
 * on your use case.
 *
 * For GPL terms, see <https://www.gnu.org/licenses/gpl-3.0.html>
 * For commercial terms, see LICENSES/LicenseRef-SerialStudio-Commercial.txt.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-SerialStudio-Commercial
 *
 * Modified for SerialAgent on 2027-01-01: offline bundled Chinese and English help center.
 */

#include "Misc/HelpCenter.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>

#include "Core/AppInfo.h"
#include "Core/LanguageTable.h"
#include "Core/Services.h"
#include "Core/Translator.h"
#include "Misc/ThemeManager.h"

namespace {

QString readLocalUtf8(const QString& path)
{
  QFile file(path);
  if (!file.open(QFile::ReadOnly))
    return QString();

  return QString::fromUtf8(file.readAll());
}

}  // namespace

/**
 * @brief Constructs the HelpCenter singleton backed by bundled offline docs.
 */
Misc::HelpCenter::HelpCenter()
  : m_loading(false)
  , m_currentIndex(-1)
  , m_versionIndex(0)
  , m_defaultVersion(0)
  , m_theme(&Misc::ThemeManager::instance())
{
  QVariantMap zh;
  zh.insert(QStringLiteral("slug"), QStringLiteral("zh"));
  zh.insert(QStringLiteral("label"), QStringLiteral("中文（简体）"));
  zh.insert(QStringLiteral("ref"), QString());

  QVariantMap en;
  en.insert(QStringLiteral("slug"), QStringLiteral("en"));
  en.insert(QStringLiteral("label"), QStringLiteral("English"));
  en.insert(QStringLiteral("ref"), QString());

  m_versions.append(zh);
  m_versions.append(en);

  m_defaultVersion = defaultLanguageIndex();
  m_versionIndex   = m_defaultVersion;

  onThemeChanged();
  connect(m_theme, &Misc::ThemeManager::themeChanged, this, &HelpCenter::onThemeChanged);

  connect(&Core::services().translator,
          &Misc::Translator::languageChanged,
          this,
          [this]() {
            const int idx = defaultLanguageIndex();
            if (idx >= 0 && idx != m_versionIndex)
              setVersionIndex(idx);
          });
}

/**
 * @brief Returns the singleton instance of the HelpCenter class.
 */
Misc::HelpCenter& Misc::HelpCenter::instance()
{
  static HelpCenter singleton;
  return singleton;
}

int Misc::HelpCenter::defaultLanguageIndex() const
{
  const auto code = Misc::LanguageTable::welcomeCode(Core::services().translator.language());
  return code.startsWith(QStringLiteral("ZH")) ? 0 : 1;
}

QString Misc::HelpCenter::localFilePath(const QString& file) const
{
  auto slug = currentVersion().value(QStringLiteral("slug")).toString();
  if (slug.isEmpty())
    slug = QStringLiteral("zh");
  return QStringLiteral(":/help/") + slug + QLatin1Char('/') + file;
}

//--------------------------------------------------------------------------------------------------
// Property getters
//--------------------------------------------------------------------------------------------------

bool Misc::HelpCenter::loading() const noexcept
{
  return m_loading;
}

int Misc::HelpCenter::count() const noexcept
{
  return m_filteredPages.count();
}

int Misc::HelpCenter::currentIndex() const noexcept
{
  return m_currentIndex;
}

int Misc::HelpCenter::versionIndex() const noexcept
{
  return m_versionIndex;
}

const QVariantList& Misc::HelpCenter::pages() const noexcept
{
  return m_filteredPages;
}

const QVariantList& Misc::HelpCenter::versions() const noexcept
{
  return m_versions;
}

const QString& Misc::HelpCenter::themeColors() const noexcept
{
  return m_themeColors;
}

const QString& Misc::HelpCenter::pageContent() const noexcept
{
  return m_pageContent;
}

const QString& Misc::HelpCenter::searchFilter() const noexcept
{
  return m_searchFilter;
}

QString Misc::HelpCenter::pageId() const
{
  if (m_currentIndex >= 0 && m_currentIndex < m_filteredPages.count())
    return m_filteredPages.at(m_currentIndex).toMap().value("id").toString();

  return {};
}

QString Misc::HelpCenter::pageTitle() const
{
  if (m_currentIndex >= 0 && m_currentIndex < m_filteredPages.count())
    return m_filteredPages.at(m_currentIndex).toMap().value("title").toString();

  return {};
}

QVariantMap Misc::HelpCenter::currentVersion() const
{
  if (m_versionIndex >= 0 && m_versionIndex < m_versions.count())
    return m_versions.at(m_versionIndex).toMap();

  return {};
}

QString Misc::HelpCenter::versionLabel() const
{
  return currentVersion().value(QStringLiteral("label")).toString();
}

QString Misc::HelpCenter::versionNotice() const
{
  return QString();
}

QString Misc::HelpCenter::onlineUrl() const
{
  const auto slug = currentVersion().value(QStringLiteral("slug")).toString();
  if (slug == QStringLiteral("zh"))
    return QStringLiteral("https://github.com/addiwang/SerialAgent/tree/develop/doc/help/zh");

  return QStringLiteral("https://github.com/addiwang/SerialAgent/tree/develop/doc/help");
}

//--------------------------------------------------------------------------------------------------
// Property setters & public slots
//--------------------------------------------------------------------------------------------------

void Misc::HelpCenter::setCurrentIndex(int index)
{
  if (index < -1 || index >= m_filteredPages.count())
    return;

  if (m_currentIndex == index)
    return;

  m_currentIndex = index;
  Q_EMIT currentIndexChanged();

  if (index >= 0)
    fetchPage(index);
  else {
    m_pageContent.clear();
    Q_EMIT pageContentChanged();
  }
}

void Misc::HelpCenter::setVersionIndex(int index)
{
  if (index == m_versionIndex || index < 0 || index >= m_versions.count())
    return;

  const auto page = pageId();
  m_versionIndex  = index;

  m_currentIndex    = -1;
  m_loadedLangSlug.clear();
  m_allPages        = QJsonArray();
  m_pendingPageId   = page;
  m_pageContents.clear();
  m_filteredPages.clear();
  m_pageContent.clear();

  Q_EMIT versionIndexChanged();
  Q_EMIT pagesChanged();
  Q_EMIT currentIndexChanged();
  Q_EMIT pageContentChanged();

  fetchManifest();
}

void Misc::HelpCenter::setSearchFilter(const QString& filter)
{
  if (m_searchFilter == filter)
    return;

  m_searchFilter = filter;
  Q_EMIT searchFilterChanged();
  applyFilter();
}

bool Misc::HelpCenter::navigateToPage(const QString& link)
{
  auto normalized = link.trimmed();
  if (normalized.startsWith(QStringLiteral("nav:")))
    normalized = normalized.mid(4);

  const auto hashIdx = normalized.indexOf('#');
  if (hashIdx >= 0)
    normalized = normalized.left(hashIdx);

  if (normalized.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive))
    normalized.chop(3);

  // Strip any directory prefix (./ or /help/...) to get bare page stem
  const auto slashIdx = normalized.lastIndexOf(QLatin1Char('/'));
  if (slashIdx >= 0)
    normalized = normalized.mid(slashIdx + 1);

  if (normalized.isEmpty())
    return false;

  // Legacy redirect stubs map to their canonical target stem
  static const QHash<QString, QString> aliases = {
    {QStringLiteral("Control-Script"), QStringLiteral("Control-Loop")},
    {QStringLiteral("Data-Sources"), QStringLiteral("Devices")},
    {QStringLiteral("Data-Tables"), QStringLiteral("Variables")},
    {QStringLiteral("JavaScript-API"), QStringLiteral("Frame-Parser")},
    {QStringLiteral("Painter-Widget"), QStringLiteral("Canvas-Widget")},
    {QStringLiteral("Session-Database"), QStringLiteral("Historian")},
  };

  for (int i = 0; i < m_filteredPages.count(); ++i) {
    const auto page  = m_filteredPages.at(i).toMap();
    const auto id    = page.value("id").toString();
    const auto title = page.value("title").toString();
    auto file        = page.value("file").toString();
    if (file.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive))
      file.chop(3);

    bool match = (id.compare(normalized, Qt::CaseInsensitive) == 0
                  || file.compare(normalized, Qt::CaseInsensitive) == 0
                  || title.compare(normalized, Qt::CaseInsensitive) == 0);

    if (!match && aliases.contains(normalized)) {
      const auto target = aliases.value(normalized);
      match = (file.compare(target, Qt::CaseInsensitive) == 0);
    }

    if (match) {
      setCurrentIndex(i);
      return true;
    }
  }

  if (!m_searchFilter.isEmpty()) {
    setSearchFilter(QString());
    return navigateToPage(link);
  }

  return false;
}

void Misc::HelpCenter::showPage(const QString& pageId)
{
  if (!m_searchFilter.isEmpty())
    setSearchFilter(QString());

  const auto slug = currentVersion().value(QStringLiteral("slug")).toString();
  if (m_allPages.isEmpty() || m_loadedLangSlug != slug) {
    m_pendingPageId = pageId;
    fetchManifest();
    return;
  }

  if (!pageId.isEmpty())
    navigateToPage(pageId);
  else if (m_currentIndex < 0 && !m_filteredPages.isEmpty())
    setCurrentIndex(0);
}

/**
 * @brief Loads the manifest for the selected language from bundled qrc resources.
 */
void Misc::HelpCenter::fetchManifest()
{
  auto slug = currentVersion().value(QStringLiteral("slug")).toString();
  if (slug.isEmpty())
    slug = QStringLiteral("zh");

  if (m_loadedLangSlug == slug && !m_allPages.isEmpty()) {
    if (!m_pendingPageId.isEmpty()) {
      const auto pending = m_pendingPageId;
      m_pendingPageId.clear();
      if (!navigateToPage(pending) && m_currentIndex < 0 && !m_filteredPages.isEmpty())
        setCurrentIndex(0);
    }
    return;
  }

  m_loading = true;
  Q_EMIT loadingChanged();

  QString manifestText = readLocalUtf8(QStringLiteral(":/help/") + slug + QStringLiteral("/help.json"));
  if (manifestText.isEmpty() && slug != QStringLiteral("en")) {
    slug = QStringLiteral("en");
    manifestText = readLocalUtf8(QStringLiteral(":/help/en/help.json"));
  }

  QJsonDocument doc = QJsonDocument::fromJson(manifestText.toUtf8());
  m_allPages        = doc.isArray() ? doc.array() : QJsonArray();

  m_loadedLangSlug = slug;
  m_currentIndex   = -1;
  m_pageContents.clear();
  m_pageContent.clear();

  preloadAllPages();
  applyFilter();

  const auto pending = m_pendingPageId;
  m_pendingPageId.clear();

  m_currentIndex = -1;
  Q_EMIT currentIndexChanged();

  const bool restored = !pending.isEmpty() && navigateToPage(pending);
  if (!restored && !m_filteredPages.isEmpty())
    setCurrentIndex(0);

  m_loading = false;
  Q_EMIT loadingChanged();
  Q_EMIT pageContentChanged();
}

//--------------------------------------------------------------------------------------------------
// Local content & filtering
//--------------------------------------------------------------------------------------------------

void Misc::HelpCenter::fetchPage(int index)
{
  if (index < 0 || index >= m_filteredPages.count())
    return;

  const auto page = m_filteredPages.at(index).toMap();
  const auto id   = page.value("id").toString();
  const auto file = page.value("file").toString();

  auto it = m_pageContents.constFind(id);
  if (it == m_pageContents.constEnd()) {
    QString raw = readLocalUtf8(localFilePath(file));
    if (raw.isEmpty() && m_loadedLangSlug != QStringLiteral("en"))
      raw = readLocalUtf8(QStringLiteral(":/help/en/") + file);

    it = m_pageContents.insert(id, raw);
  }

  m_pageContent = it.value();
  Q_EMIT pageContentChanged();
}

void Misc::HelpCenter::preloadAllPages()
{
  for (const auto& entry : std::as_const(m_allPages)) {
    const auto obj  = entry.toObject();
    const auto id   = obj.value("id").toString();
    const auto file = obj.value("file").toString();
    if (id.isEmpty() || m_pageContents.contains(id))
      continue;

    QString raw = readLocalUtf8(localFilePath(file));
    if (raw.isEmpty() && m_loadedLangSlug != QStringLiteral("en"))
      raw = readLocalUtf8(QStringLiteral(":/help/en/") + file);

    m_pageContents.insert(id, raw);
  }
}

void Misc::HelpCenter::applyFilter()
{
  m_filteredPages.clear();

  for (const auto& entry : std::as_const(m_allPages)) {
    const auto obj = entry.toObject();
    if (!m_searchFilter.isEmpty() && !pageMatchesFilter(obj))
      continue;

    m_filteredPages.append(obj.toVariantMap());
  }

  Q_EMIT pagesChanged();
}

bool Misc::HelpCenter::pageMatchesFilter(const QJsonObject& obj) const
{
  const auto title   = obj.value("title").toString();
  const auto section = obj.value("section").toString();
  if (title.contains(m_searchFilter, Qt::CaseInsensitive)
      || section.contains(m_searchFilter, Qt::CaseInsensitive))
    return true;

  const auto id = obj.value("id").toString();
  const auto it = m_pageContents.constFind(id);
  if (it == m_pageContents.constEnd())
    return false;

  return it->contains(m_searchFilter, Qt::CaseInsensitive);
}

void Misc::HelpCenter::onThemeChanged()
{
  const auto& colors = m_theme->colors();

  const auto bgHex = colors.value(QStringLiteral("groupbox_background")).toString();
  const QColor bgCol(bgHex);
  const bool isDark = bgCol.isValid() && bgCol.lightnessF() < 0.5;

  QJsonObject obj;
  obj[QStringLiteral("text")]      = colors.value(QStringLiteral("text")).toString();
  obj[QStringLiteral("bg")]        = colors.value(QStringLiteral("groupbox_background")).toString();
  obj[QStringLiteral("accent")]    = colors.value(QStringLiteral("accent")).toString();
  obj[QStringLiteral("border")]    = colors.value(QStringLiteral("groupbox_border")).toString();
  obj[QStringLiteral("base")]      = colors.value(QStringLiteral("base")).toString();
  obj[QStringLiteral("codeBg")]    = colors.value(QStringLiteral("base")).toString();
  obj[QStringLiteral("highlight")] = colors.value(QStringLiteral("highlight")).toString();
  obj[QStringLiteral("isDark")]    = isDark;

  m_themeColors = QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
  Q_EMIT themeColorsChanged();
}
