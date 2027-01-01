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
 * Modified for SerialAgent on 2027-01-01.
 */

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import "../Widgets" as Widgets

Widgets.SmartDialog {
  id: root

  objectName: "about"

  //
  // Custom properties
  //
  readonly property string appName: "Serial Agent"
  readonly property int year: new Date().getFullYear()
  readonly property string buildTag: Cpp_AppCommit !== ""
                                     ? Cpp_AppCommit.substring(0, 7)
                                     : qsTr("local build")
  readonly property string buildIdentity: root.appName + " " + Cpp_AppVersion + " ("
                                          + (Cpp_AppCommit !== "" ? Cpp_AppCommit : buildTag)
                                          + ")"

  //
  // Window options
  //
  title: qsTr("About")

  //
  // Direct CSD size hints (bypasses Page implicit-size propagation)
  //
  preferredWidth: layout.implicitWidth
  preferredHeight: layout.implicitHeight

  //
  // Window controls
  //
  dialogContent: ColumnLayout {
    id: layout

    spacing: 4
    anchors.centerIn: parent

      RowLayout {
        id: _logo

        spacing: 8
        Layout.fillWidth: true

        Item {
          Layout.minimumWidth: 144
          Layout.maximumWidth: 144
          Layout.minimumHeight: 144
          Layout.maximumHeight: 144
          Layout.alignment: Qt.AlignVCenter

          Image {
            mipmap: true
            smooth: true
            sourceSize.width: 128
            anchors.centerIn: parent
            source: Qt.platform.os === "osx" ? "qrc:/logo/serialagent.png" :
                                               "qrc:/logo/serialagent.svg"
          }
        }

        ColumnLayout {
          spacing: 0
          Layout.fillWidth: true
          Layout.alignment: Qt.AlignVCenter

          Label {
            rightPadding: 16
            text: root.appName
            font: Cpp_Misc_CommonFonts.customUiFont(2, true)
          }

          Item {
            implicitHeight: 2
          }

          Label {
            id: _version

            opacity: 0.8
            font: Cpp_Misc_CommonFonts.customUiFont(1.5, false)
            text: qsTr("Version %1 (%2)").arg(Cpp_AppVersion).arg(root.buildTag)

            ToolTip.delay: 500
            ToolTip.visible: _versionMouse.containsMouse
            ToolTip.text: qsTr("Click to copy build identity")

            MouseArea {
              id: _versionMouse

              hoverEnabled: true
              anchors.fill: parent
              cursorShape: Qt.PointingHandCursor
              onClicked: Cpp_Misc_Utilities.copyText(root.buildIdentity)
            }
          }

          Item {
            implicitHeight: 4
          }

          Label {
            opacity: 0.85
            text: qsTr("Copyright © %1 Vortek DigiTech").arg(root.year)
          }

          Label {
            opacity: 0.7
            text: qsTr("Original copyright © 2020–2026 Serial Studio (Alex Spataru)")
          }

          Label {
            opacity: 0.8
            visible: Cpp_CommercialBuild
            text: qsTr("All Rights Reserved")
          }
        }
      }

      //
      // GPLv3 license label (always shown so About carries Appropriate Legal Notice)
      //
      Label {
        opacity: 0.8
        Layout.fillWidth: true
        Layout.minimumWidth: 360
        Layout.maximumWidth: _logo.implicitWidth
        wrapMode: Label.WrapAtWordBoundaryOrAnywhere
        text: qsTr("%1 is free software: you can redistribute it and/or modify " +
                   "it under the terms of the GNU General Public License as " +
                   "published by the Free Software Foundation; either version " +
                   "3 of the License, or (at your option) any later version.\n\n" +
                   "%1 is distributed in the hope that it will be useful, but " +
                   "WITHOUT ANY WARRANTY; without even the implied warranty of " +
                   "MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. " +
                   "See the GNU General Public License for more details.").arg(root.appName)
      }

      //
      // Spacer
      //
      Item {
        implicitHeight: 8
      }

      //
      // License Agreement (opens the offline bundled GPLv3 full text)
      //
      Widgets.PushButton {
        Layout.fillWidth: true
        text: qsTr("License Agreement")
        onClicked: licenseTextDialog.open()
      }

      //
      // Report bug
      //
      Widgets.PushButton {
        Layout.fillWidth: true
        text: qsTr("Report Bug")
        onClicked: Qt.openUrlExternally("https://github.com/addiwang/SerialAgent/issues")
      }

      //
      // Acknowledgements
      //
      Widgets.PushButton {
        Layout.fillWidth: true
        enabled: !app.runtimeMode
        visible: !app.runtimeMode
        text: qsTr("Acknowledgements")
        onClicked: app.showAcknowledgements()
      }

      //
      // Hotpath benchmark
      //
      Widgets.PushButton {
        Layout.fillWidth: true
        text: qsTr("Benchmark")
        enabled: !app.runtimeMode
        visible: !app.runtimeMode
        onClicked: app.showBenchmarkDialog()
      }

      //
      // Website
      //
      Widgets.PushButton {
        text: qsTr("Website")
        Layout.fillWidth: true
        onClicked: Qt.openUrlExternally("https://github.com/addiwang/SerialAgent")
      }

      //
      // Spacer
      //
      Item {
        implicitHeight: 8
      }

      //
      // Close button
      //
      Widgets.PushButton {
        text: qsTr("Close")
        Layout.fillWidth: true
        onClicked: root.close()
      }
    }

  Dialog {
    id: licenseTextDialog

    parent: Overlay.overlay
    modal: true
    title: qsTr("GNU General Public License v3.0")
    standardButtons: Dialog.Close
    anchors.centerIn: parent
    width: Math.min(root.width - 32, 720)
    height: Math.min(root.height - 32, 600)

    contentItem: ColumnLayout {
      spacing: 8

      Label {
        Layout.fillWidth: true
        wrapMode: Label.WrapAtWordBoundaryOrAnywhere
        font.pixelSize: 11
        text: qsTr("Copyright (c) 2027 Vortek DigiTech. Original copyright (c) 2020–2026 Serial Studio (Alex Spataru). Licensed under GPL-3.0-or-later. This software comes with ABSOLUTELY NO WARRANTY.")
      }

      ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        TextArea {
          readOnly: true
          text: Cpp_GplLicenseText
          font.pixelSize: 11
          wrapMode: TextArea.NoWrap
        }
      }
    }
  }
}
