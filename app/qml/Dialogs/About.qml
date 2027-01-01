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
 * Modified for SerialAgent on 2027-01-01: Vortek DigiTech branding, two tabs with the welcome
 * banner moved into its own tab, and a software workflow diagram dialog.
 */

import QtQuick
import QtQuick.Layouts
import QtQuick.Window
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

    spacing: 8
    anchors.centerIn: parent

    TabBar {
      id: aboutTabs

      implicitHeight: 24
      Layout.fillWidth: true

      Widgets.PanelTab {
        text: qsTr("About")
        height: aboutTabs.height + 3
        width: implicitWidth + 2 * 8
      }

      Widgets.PanelTab {
        text: qsTr("欢迎横幅")
        height: aboutTabs.height + 3
        width: implicitWidth + 2 * 8
      }
    }

    StackLayout {
      currentIndex: aboutTabs.currentIndex
      clip: true
      Layout.fillWidth: true

      //
      // Tab 1: About
      //
      ColumnLayout {
        spacing: 4
        Layout.fillWidth: true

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
          }
        }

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

        Item {
          implicitHeight: 8
        }

        Widgets.PushButton {
          Layout.fillWidth: true
          text: qsTr("License Agreement")
          onClicked: licenseTextDialog.open()
        }

        Widgets.PushButton {
          Layout.fillWidth: true
          text: qsTr("Report Bug")
          onClicked: Qt.openUrlExternally("https://github.com/addiwang/SerialAgent/issues")
        }

        Widgets.PushButton {
          Layout.fillWidth: true
          enabled: !app.runtimeMode
          visible: !app.runtimeMode
          text: qsTr("Acknowledgements")
          onClicked: app.showAcknowledgements()
        }

        Widgets.PushButton {
          Layout.fillWidth: true
          text: qsTr("Benchmark")
          enabled: !app.runtimeMode
          visible: !app.runtimeMode
          onClicked: app.showBenchmarkDialog()
        }

        Widgets.PushButton {
          text: qsTr("Website")
          Layout.fillWidth: true
          onClicked: Qt.openUrlExternally("https://github.com/addiwang/SerialAgent")
        }

        Widgets.PushButton {
          Layout.fillWidth: true
          text: qsTr("软件工作流程示意")
          onClicked: {
            workflowDialog.show()
            workflowDialog.raise()
            workflowDialog.requestActivate()
          }
        }
      }

      //
      // Tab 2: Welcome banner moved out of Console
      //
      ColumnLayout {
        spacing: 8
        Layout.minimumWidth: 600
        Layout.preferredHeight: 400

        Label {
          Layout.fillWidth: true
          opacity: 0.75
          wrapMode: Label.WrapAtWordBoundaryOrAnywhere
          text: qsTr("原启动时显示在控制台顶部的横幅文字已移至此处，控制台现在只显示设备收发数据：")
        }

        ScrollView {
          Layout.fillWidth: true
          Layout.fillHeight: true
          clip: true

          TextArea {
            readOnly: true
            text: Cpp_Console_Handler.bannerText
            font.family: Qt.platform.os === "osx" ? "Menlo" : "Monospace"
            font.pixelSize: 12
            wrapMode: TextArea.NoWrap
            leftPadding: 10
            topPadding: 10
          }
        }

        Widgets.PushButton {
          Layout.fillWidth: true
          text: qsTr("复制横幅文字")
          onClicked: Cpp_Misc_Utilities.copyText(Cpp_Console_Handler.bannerText)
        }
      }
    }

    Item {
      implicitHeight: 4
    }

    Widgets.PushButton {
      text: qsTr("Close")
      Layout.fillWidth: true
      onClicked: root.close()
    }
  }

  //
  // Offline GPLv3 license viewer (bundled in qrc)
  //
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

  //
  // Software workflow diagram (pure QML stage cards + arrows)
  //
  Widgets.SmartDialog {
    id: workflowDialog

    title: qsTr("软件工作流程示意")
    preferredWidth: 740
    preferredHeight: 665
    x: Math.round((Screen.width - width) / 2)
    y: Math.max(24, Math.round((Screen.height - height) / 2))

    dialogContent: ColumnLayout {
      anchors.fill: parent
      anchors.margins: 2
      spacing: 4

      Label {
        Layout.fillWidth: true
        text: qsTr("Serial Agent —— AI 原生工业与嵌入式遥测平台")
        font: Cpp_Misc_CommonFonts.customUiFont(1.3, true)
      }

      Label {
        Layout.fillWidth: true
        opacity: 0.75
        wrapMode: Label.WrapAtWordBoundaryOrAnywhere
        font.pixelSize: 12
        text: qsTr("软件永久开源免费（GPLv3），不收取软件许可费；RightGate 网关硬件与数字孪生按需增值。Gear 为网关可运行的协议小程序。")
      }

      Item {
        implicitHeight: 4
      }

      Repeater {
        model: [
          { title: qsTr("① 输入设备意图、协议文档或模板"),
            desc: qsTr("一句话描述设备，或选择设备类型 / 上传手册、寄存器表、DBC、现场抓包；无需手工建项目。") },
          { title: qsTr("② AI 向导与自动探测（物理层 → 协议）"),
            desc: qsTr("按 RS-232 → RS-485 → Modbus → S7 → 三菱顺序识别接口与波特率/站号，自动生成 Gear 小程序或点位映射草案。") },
          { title: qsTr("③ 建模、只读试采与确认验证"),
            desc: qsTr("生成设备档案与点位，先沙箱验证再对真实设备只读试采；原始字节与解析值实时对照，用户确认后才生效。") },
          { title: qsTr("④ 自动生成看板、受控下发与协议图示"),
            desc: qsTr("自动生成曲线、表计、Console 与告警；实时协议图示展示“报文 → 字段 → 点位”；写寄存器/写 PLC 必须人工确认。") },
          { title: qsTr("⑤ 记录回放、开放生态与边缘协同"),
            desc: qsTr("本地 CSV 与会话回放；支持 MCP / DeepSeek Harness 外部 AI 接入；Gear 小程序可部署到 RightGate 网关并联动数字孪生。") }
        ]

        delegate: ColumnLayout {
          spacing: 2
          Layout.fillWidth: true

          Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 74
            radius: 10
            color: "#163b4d"
            border.width: 1
            border.color: "#2b6b7d"

            ColumnLayout {
              anchors.fill: parent
              anchors.leftMargin: 16
              anchors.rightMargin: 14
              anchors.topMargin: 10
              anchors.bottomMargin: 10
              spacing: 6

              Label {
                Layout.fillWidth: true
                text: modelData.title
                color: "#7ef2e6"
                font.pixelSize: 14
                font.bold: true
                wrapMode: Label.WrapAtWordBoundaryOrAnywhere
              }

              Label {
                Layout.fillWidth: true
                text: modelData.desc
                color: "#e8f6f8"
                font.pixelSize: 12
                wrapMode: Label.WrapAtWordBoundaryOrAnywhere
              }
            }
          }

          Label {
            visible: index < 4
            Layout.alignment: Qt.AlignHCenter
            text: "↓"
            font.pixelSize: 15
            font.bold: true
            color: Cpp_ThemeManager.colors["text"]
          }
        }
      }

      Item {
        Layout.fillHeight: true
      }

      Widgets.PushButton {
        Layout.fillWidth: true
        text: qsTr("Close")
        onClicked: workflowDialog.close()
      }
    }
  }
}
