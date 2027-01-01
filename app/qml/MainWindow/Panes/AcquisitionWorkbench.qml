// SerialAgent — Plan C acquisition workbench (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import "../../Widgets" as Widgets
import "../Acquisition" as Acq

RowLayout {
  id: root

  readonly property int contentMinWidth: 980
  readonly property int contentMinHeight: 540
  spacing: 0

  function startAcqSafe() {
    if (Cpp_IO_Manager.isConnected)
      Cpp_IO_Manager.disconnectDevice()
    Cpp_Acquisition.startAcquisition()
  }

  function probeAcqSafe() {
    if (Cpp_IO_Manager.isConnected)
      Cpp_IO_Manager.disconnectDevice()
    Cpp_Acquisition.runProbe()
  }

  // Left assistant column
  ColumnLayout {
    Layout.preferredWidth: 380
    Layout.minimumWidth: 330
    Layout.maximumWidth: 520
    Layout.fillHeight: true
    spacing: 6

    TabBar {
      id: leftTabs
      implicitHeight: 26
      Layout.fillWidth: true

      Widgets.PanelTab {
        text: qsTr("AI 助手")
        height: leftTabs.height + 3
        width: implicitWidth + 16
      }
      Widgets.PanelTab {
        text: qsTr("参数表单")
        height: leftTabs.height + 3
        width: implicitWidth + 16
      }
      Widgets.PanelTab {
        text: qsTr("设备档案")
        height: leftTabs.height + 3
        width: implicitWidth + 16
      }
    }

    StackLayout {
      currentIndex: leftTabs.currentIndex
      clip: true
      Layout.fillWidth: true
      Layout.fillHeight: true
      Layout.margins: 4

      Acq.AIChatTab {
        onSwitchToForm: leftTabs.currentIndex = 1
      }

      Acq.WizardFormTab {}

      Acq.ProfilesTab {}
    }
  }

  Rectangle {
    width: 1
    Layout.fillHeight: true
    color: Cpp_ThemeManager.colors["groupbox_border"]
  }

  // Right acquisition workbench
  ColumnLayout {
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.minimumWidth: 540
    spacing: 6

    // Acquisition control bar
    Rectangle {
      Layout.fillWidth: true
      implicitHeight: 44
      color: Cpp_ThemeManager.colors["groupbox_background"]
      border.color: Cpp_ThemeManager.colors["groupbox_border"]

      RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 8

        Rectangle {
          width: 10; height: 10; radius: 5
          color: Cpp_Acquisition.acquiring ? "#2ecc71" : (Cpp_Acquisition.busy ? "#f39c12" : "#95a5a6")
        }

        Label {
          text: Cpp_Acquisition.statusText
          Layout.fillWidth: true
          elide: Label.ElideRight
          font.pixelSize: 12
        }

        CheckBox {
          text: qsTr("CSV 记录")
          checked: Cpp_Acquisition.csvLogging
          ToolTip.text: Cpp_Acquisition.csvLogging
                        ? qsTr("正在记录到：%1").arg(Cpp_Acquisition.csvFilePath)
                        : qsTr("将工作台点位值按采集周期写入 Documents/SerialAgent/csv 下的 CSV 文件")
          ToolTip.visible: hovered
          onClicked: Cpp_Acquisition.setCsvLogging(checked)
        }

        Widgets.PushButton {
          visible: !Cpp_Acquisition.acquiring
          enabled: !Cpp_Acquisition.busy
          text: qsTr("只读试采")
          onClicked: root.probeAcqSafe()
        }

        Widgets.PushButton {
          visible: !Cpp_Acquisition.acquiring
          text: qsTr("开始采集")
          onClicked: root.startAcqSafe()
        }

        Widgets.PushButton {
          visible: Cpp_Acquisition.acquiring
          text: qsTr("停止采集")
          onClicked: Cpp_Acquisition.stopAcquisition()
        }

        Widgets.PushButton {
          text: qsTr("大屏看板")
          ToolTip.text: qsTr("打开原有完整仪表盘（专家/组态模式）")
          ToolTip.visible: hovered
          onClicked: app.mainWindowShowDashboard()
        }
      }
    }

    TabBar {
      id: rightTabs
      implicitHeight: 26
      Layout.fillWidth: true

      Widgets.PanelTab {
        text: qsTr("数值表")
        height: rightTabs.height + 3
        width: implicitWidth + 16
      }
      Widgets.PanelTab {
        text: qsTr("实时曲线")
        height: rightTabs.height + 3
        width: implicitWidth + 16
      }
      Widgets.PanelTab {
        text: qsTr("原始报文")
        height: rightTabs.height + 3
        width: implicitWidth + 16
      }
    }

    StackLayout {
      currentIndex: rightTabs.currentIndex
      clip: true
      Layout.fillWidth: true
      Layout.fillHeight: true

      // Tab 0: Values table
      ColumnLayout {
        spacing: 4

        Rectangle {
          Layout.fillWidth: true
          visible: Cpp_Acquisition.protocol === "gear"
          implicitHeight: visible ? traceCol.implicitHeight + 12 : 0
          radius: 6
          color: Cpp_ThemeManager.colors["groupbox_background"]
          border.color: Cpp_ThemeManager.colors["groupbox_border"]
          ColumnLayout {
            id: traceCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 8
            spacing: 2
            Label {
              Layout.fillWidth: true
              font.bold: true
              font.pixelSize: 11
              text: qsTr("Gear 协议对照") + (Cpp_Acquisition.lastGearTrace.elapsedMs ? (" · " + Cpp_Acquisition.lastGearTrace.elapsedMs + " ms") : "")
            }
            Label {
              Layout.fillWidth: true
              font.pixelSize: 10
              wrapMode: Label.WrapAtWordBoundaryOrAnywhere
              maximumLineCount: 2
              elide: Label.ElideRight
              text: qsTr("输入帧: ") + (Cpp_Acquisition.lastGearTrace.inHex || "—")
            }
            Label {
              Layout.fillWidth: true
              font.pixelSize: 10
              wrapMode: Label.WrapAtWordBoundaryOrAnywhere
              maximumLineCount: 2
              elide: Label.ElideRight
              text: qsTr("回写串口: ") + (Cpp_Acquisition.lastGearTrace.outHex || "（无）")
            }
            Label {
              Layout.fillWidth: true
              font.pixelSize: 10
              wrapMode: Label.WrapAtWordBoundaryOrAnywhere
              maximumLineCount: 2
              elide: Label.ElideRight
              text: qsTr("解析结果: ") + (Cpp_Acquisition.lastGearTrace.resText || "—")
            }
          }
        }

        Rectangle {
          Layout.fillWidth: true
          implicitHeight: 30
          color: Cpp_ThemeManager.colors["groupbox_background"]
          RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            Label { text: qsTr("点位名称"); Layout.preferredWidth: 130; font.bold: true }
            Label { text: qsTr("当前值"); Layout.preferredWidth: 110; font.bold: true }
            Label { text: qsTr("单位"); Layout.preferredWidth: 60; font.bold: true }
            Label { text: qsTr("原始 / 状态"); Layout.fillWidth: true; font.bold: true }
          }
        }

        ListView {
          Layout.fillWidth: true
          Layout.fillHeight: true
          clip: true
          model: Cpp_Acquisition.pointRows

          delegate: Rectangle {
            width: parent ? parent.width : 0
            implicitHeight: 34
            color: index % 2 === 0 ? "transparent" : Cpp_ThemeManager.colors["base"]

            RowLayout {
              anchors.fill: parent
              anchors.leftMargin: 10
              anchors.rightMargin: 10
              Label { text: modelData.name || ""; Layout.preferredWidth: 130; elide: Label.ElideRight }
              Label {
                text: modelData.value || "—"
                Layout.preferredWidth: 110
                font.bold: true
                font.pixelSize: 14
                color: modelData.status === "正常" ? Cpp_ThemeManager.colors["text"] : "#e74c3c"
              }
              Label { text: modelData.unit || ""; Layout.preferredWidth: 60 }
              Label { text: modelData.raw && modelData.raw.length > 0 ? modelData.raw : modelData.status; Layout.fillWidth: true; elide: Label.ElideRight; opacity: 0.85 }
            }
          }

          Label {
            anchors.centerIn: parent
            visible: Cpp_Acquisition.pointRows.length === 0
            text: qsTr("尚未采集数据 —— 可在左侧「参数表单」试采，或点击上方「只读试采 / 开始采集」")
            opacity: 0.65
            wrapMode: Label.WrapAtWordBoundaryOrAnywhere
          }
        }
      }

      // Tab 1: Real-time curve
      ColumnLayout {
        spacing: 6
        Layout.margins: 6

        RowLayout {
          spacing: 8
          Label { text: qsTr("曲线点位：") }
          ComboBox {
            Layout.preferredWidth: 200
            model: Cpp_Acquisition.pointConfigs
            textRole: "name"
            currentIndex: Cpp_Acquisition.curvePointIndex
            onActivated: (index) => Cpp_Acquisition.curvePointIndex = index
          }
          Item { Layout.fillWidth: true }
          Label {
            opacity: 0.75
            font.pixelSize: 11
            text: qsTr("原始报文与点值可在另外两个 Tab 查看")
          }
        }

        Acq.CurveCanvas {
          Layout.fillWidth: true
          Layout.fillHeight: true
          values: Cpp_Acquisition.curveValues
          titleText: {
            const cfgs = Cpp_Acquisition.pointConfigs
            const i = Cpp_Acquisition.curvePointIndex
            return (i >= 0 && i < cfgs.length) ? cfgs[i].name : ""
          }
        }
      }

      // Tab 2: Original Console embedded as-is
      Console {
        Layout.fillWidth: true
        Layout.fillHeight: true
      }
    }
  }
}
