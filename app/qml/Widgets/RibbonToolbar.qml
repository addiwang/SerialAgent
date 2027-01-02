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
 */

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

/**
 * @brief A Microsoft Office-style ribbon toolbar with collapsible sections
 *        and horizontal scrolling.
 *
 * Sections with `collapsible: true` will automatically collapse to a single
 * icon+dropdown button when the toolbar is too narrow. Collapse order is
 * determined by each section's `collapsePriority` (lowest collapses first).
 *
 * When all collapsible sections are folded and content still doesn't fit,
 * horizontal scrolling is enabled.
 */
Item {
  id: root

  //
  // Default content items go into the RowLayout
  //
  default property alias sections: sectionLayout.data

  //
  // Switches the ribbon to groupbox-tinted defaults; sections inherit via parent chain.
  //
  property bool secondaryToolbar: false
  property bool compactToolbar: false
  property int sectionSpacing: 4

  //
  // Scroll-edge fade gradients; tint follows secondaryToolbar for embedded ribbons.
  //
  property bool showScrollFades: true
  property color fadeColor: secondaryToolbar
                            ? Cpp_ThemeManager.colors["groupbox_background"]
                            : Cpp_ThemeManager.colors["toolbar_top"]

  //
  // Flickable wrapping the section row
  //
  Flickable {
    id: flickable

    clip: true
    anchors.fill: parent
    contentHeight: height
    boundsBehavior: Flickable.StopAtBounds
    flickableDirection: Flickable.HorizontalFlick
    contentWidth: Math.max(width, sectionLayout.implicitWidth + 16)

    ScrollBar.horizontal: ScrollBar {
      height: 3
      policy: flickable.contentWidth > flickable.width
              ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
    }

    RowLayout {
      id: sectionLayout

      spacing: root.sectionSpacing
      anchors.left: parent.left
      anchors.verticalCenter: parent.verticalCenter
      width: Math.max(implicitWidth, flickable.width)

      Item {
        implicitWidth: 4
      }
    }
  }

  //
  // Collapse logic: runs whenever width changes
  //
  property bool collapseInProgress: false
  property bool updateScheduled: false

  onWidthChanged: scheduleUpdate()
  Component.onCompleted: scheduleUpdate()

  // Re-check once after font/locale metrics settle, without implicitWidth self-feedback
  Timer {
    interval: 300
    running: true
    repeat: false
    onTriggered: root.scheduleUpdate()
  }

  function scheduleUpdate() {
    if (collapseInProgress || updateScheduled)
      return
    updateScheduled = true
    Qt.callLater(function() {
      updateScheduled = false
      updateCollapse()
    })
  }

  function updateCollapse() {
    if (width <= 0 || collapseInProgress)
      return

    collapseInProgress = true

    // Collect all collapsible sections sorted by priority (most important expands first)
    var sections = []
    for (var i = 0; i < sectionLayout.children.length; ++i) {
      var child = sectionLayout.children[i]
      if (child.collapsible !== undefined && child.collapsible)
        sections.push(child)
    }
    sections.sort(function(a, b) {
      return a.collapsePriority - b.collapsePriority
    })

    // Budget reserves breathing room at the right edge; hysteresis slack prevents
    // expanding/collapsing back and forth when width sits near a threshold.
    var budget = width - (root.compactToolbar ? 10 : 8)
    var slack = root.compactToolbar ? 56 : 32

    // Phase 1 (monotonic expansion, strict slack check): never executed more than once per pass.
    // All synchronous toggles below happen within one JS turn and are never painted in between.
    for (var e = 0; e < sections.length; ++e) {
      if (sections[e].collapsed) {
        sections[e].collapsed = false
        if (sectionLayout.implicitWidth > budget - slack)
          sections[e].collapsed = true
      }
    }

    // Phase 2 (monotonic collapse by ascending priority): only runs while genuinely overflowing
    var guard = 0
    while (sectionLayout.implicitWidth > budget && guard < sections.length + 1) {
      ++guard
      var pick = null
      for (var b = 0; b < sections.length; ++b) {
        if (!sections[b].collapsed) {
          pick = sections[b]
          break
        }
      }
      if (pick === null)
        break
      pick.collapsed = true
    }

    if (Math.abs(flickable.contentX) > 0.5)
      flickable.contentX = 0

    collapseInProgress = false
  }

  //
  // Left fade indicator (shows when scrolled right)
  //
  Rectangle {
    z: 10
    width: 16
    anchors.top: parent.top
    anchors.left: parent.left
    anchors.bottom: parent.bottom
    visible: root.showScrollFades && flickable.contentX > 4

    gradient: Gradient {
      orientation: Gradient.Horizontal

      GradientStop {
        position: 0
        color: root.fadeColor
      }

      GradientStop {
        position: 1
        color: "transparent"
      }
    }
  }

  //
  // Right fade indicator (shows when more content to the right)
  //
  Rectangle {
    z: 10
    width: 16
    anchors.top: parent.top
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    visible: root.showScrollFades
             && flickable.contentX + flickable.width < flickable.contentWidth - 4

    gradient: Gradient {
      orientation: Gradient.Horizontal

      GradientStop {
        position: 0
        color: "transparent"
      }

      GradientStop {
        position: 1
        color: root.fadeColor
      }
    }
  }
}
