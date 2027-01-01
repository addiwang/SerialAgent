/*
 * Serial Studio
 * https://serial-studio.com/
 *
 * Copyright (C) 2020-2026 Alex Spataru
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
 * Modified for SerialAgent on 2027-01-01: SerialAgent branding and GPLv3-only welcome text.
 */

#include "Console/WelcomeText.h"

#include <QFile>
#include <QKeySequence>
#include <QObject>

#include "Core/LanguageTable.h"
#include "Core/SSAssert.h"

//--------------------------------------------------------------------------------------------------
// Welcome text
//--------------------------------------------------------------------------------------------------

/**
 * @brief Returns the GPLv3 welcome text for the selected language (SerialAgent is GPLv3-only).
 */
QString Console::welcomeConsoleText(const Misc::Translator::Language language)
{
  const auto lang = Misc::LanguageTable::welcomeCode(language);

  QString text = QObject::tr("Failed to load welcome text :(") + QStringLiteral("\n");
  QFile file(":/messages/gpl3/Welcome_" + lang + ".txt");
  if (file.open(QFile::ReadOnly)) {
    text = QString::fromUtf8(file.readAll());
    file.close();
  }

  return text;
}

static constexpr int kGuideColumns = 80;

/**
 * @brief Returns the ASCII-art SerialAgent banner for the console welcome guide.
 */
QString Console::welcomeLogo()
{
  static const QString logo = QString::fromUtf8(
    " ███  █████ ████  █████  ███  █          ███   ███  █████ █   █ █████\n"
    "█     █     █   █   █   █   █ █         █   █ █     █     ██  █   █\n"
    " ███  ████  ████    █   █████ █         █████ █ ███ ████  █ █ █   █\n"
    "    █ █     █  █    █   █   █ █         █   █ █   █ █     █  ██   █\n"
    "████  █████ █   █ █████ █   █ █████     █   █  ███  █████ █   █   █\n"
  );

  return logo;
}

/**
 * @brief Breaks @p text at spaces so no line runs past @p columns; a single word longer than the
 *        budget stands on its own line. The terminal wraps by character, so a translated tip that
 *        overruns the budget would otherwise split mid-word.
 */
[[nodiscard]] static QString wrapWords(const QString& text, const int columns)
{
  SS_ASSERT(columns > 0, return text);

  QString out;
  out.reserve(text.size() + 8);

  int line_length  = 0;
  const auto words = text.split(u' ', Qt::SkipEmptyParts);
  for (const auto& word : words) {
    if (line_length > 0 && line_length + 1 + word.size() > columns) {
      out         += u'\n';
      line_length  = 0;
    }

    else if (line_length > 0) {
      out += u' ';
      ++line_length;
    }

    out         += word;
    line_length += word.size();
  }

  return out;
}

/**
 * @brief Returns the start hint that closes the welcome guide (spec 0100 R1), spelling the palette
 *        shortcut the way this platform shows it and word-wrapped to the guide's 80 columns, since
 *        most translations overrun one row and the terminal would split them mid-word.
 */
QString Console::commandPaletteTip()
{
  auto key = QKeySequence(QStringLiteral("Ctrl+K")).toString(QKeySequence::NativeText);
#ifdef Q_OS_MAC
  // code-verify off (glyph must match the command symbol NativeText emits)
  key = key.replace("⌘", "⌘+");
  // code-verify on
#endif

  const auto tip =
    QObject::tr("Tip: pick a device in Device Setup, then press Connect. %1 opens commands.")
      .arg(key);

  return QStringLiteral("\n") + wrapWords(tip, kGuideColumns) + QStringLiteral("\n");
}

/**
 * @brief Returns the silent-connection hint (spec 0100 R5); @p bytesReceived picks between the
 *        "nothing arrives" and the "bytes arrive but never form a frame" diagnosis.
 */
QString Console::noDataHint(const bool bytesReceived)
{
  if (!bytesReceived)
    return QObject::tr("No data received yet. Check that the device is sending, and that the "
                       "port and baud rate match it. Problem Center lists connection "
                       "checks.")
         + QStringLiteral("\n");

  return QObject::tr("Data is arriving, but no complete frame was detected. Check the line "
                     "ending or frame delimiters and the Operation Mode. Problem Center shows "
                     "what the link reports. In Quick Plot, a line such as 23.5,60 or "
                     "temp:23.5, hum:60 is enough.")
       + QStringLiteral("\n");
}
