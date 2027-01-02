// SerialAgent — Plan C acquisition workbench (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Dialogs

import "../../Widgets" as Widgets
import "../Acquisition" as Acq

ColumnLayout {
  id: root

  readonly property int contentMinWidth: 980
  readonly property int contentMinHeight: 540
  spacing: 0

  readonly property bool panelOpen: mainWindow.workbenchPanelOpen
  readonly property int currentView: mainWindow.workbenchView
  readonly property int rightView: mainWindow.workbenchRightView
  readonly property int rightTabIndex: mainWindow.workbenchRightView
  readonly property bool autoCollapseOnAcquire: mainWindow.workbenchAutoCollapse

  readonly property bool isRawSerial: Cpp_Acquisition.protocol === "serial-232"
                                     || Cpp_Acquisition.protocol === "serial-485"

  readonly property string rightCaptionTitle: rightView === 0 ? qsTr("调试台")
                                : (rightView === 1 ? qsTr("数值表") : qsTr("实时曲线"))
  readonly property string rightCaptionIcon: rightView === 0 ? "widgets/terminal"
                                : (rightView === 1 ? "widgets/datagrid" : "widgets/plot")

  function openRightView(index) {
    mainWindow.workbenchRightView = index
  }

  function openLeftView(index, expand) {
    mainWindow.workbenchView = index
    mainWindow.workbenchPanelOpen = expand
  }

  Connections {
    target: Cpp_Acquisition
    function onAcquiringChanged() {
      if (Cpp_Acquisition.acquiring && root.autoCollapseOnAcquire)
        mainWindow.workbenchPanelOpen = false
    }
    function onSerialStateChanged() {
      if (Cpp_Acquisition.serialConnected) {
        if (root.autoCollapseOnAcquire) mainWindow.workbenchPanelOpen = false
        mainWindow.workbenchRightView = 0
      }
    }
  }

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

  SplitView {
    orientation: Qt.Horizontal
    Layout.fillWidth: true
    Layout.fillHeight: true

    // Collapsible left panel (no rail, no TabBar; toggled via top toolbar icon buttons)
    Item {
      id: leftPanel
      objectName: "leftPanel"
      visible: root.panelOpen
      SplitView.preferredWidth: 400
      SplitView.minimumWidth: 340
      SplitView.maximumWidth: 560

      StackLayout {
        anchors.fill: parent
        anchors.margins: 4
        currentIndex: root.currentView
        clip: true

        Acq.WizardFormTab {
          autoCollapseChecked: root.autoCollapseOnAcquire
          onAutoCollapseToggled: (checked) => mainWindow.workbenchAutoCollapse = checked
        }
        Acq.AIChatTab {
          id: aiTab
          onSwitchToForm: root.openLeftView(0, true)
        }
        Acq.ProfilesTab {
          onProfileLoaded: root.openLeftView(0, true)
        }
      }
    }

    // Right acquisition workbench wrapper (keeps SplitView-assigned width exact)
    Item {
      id: rightPaneWrap
      SplitView.fillWidth: true
      SplitView.minimumWidth: 380
      SplitView.preferredWidth: 640

      ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4

        // Unified framed view container with Pane-style top caption bar (consistent across all 3 views)
        Rectangle {
          id: rightViewFrame
          objectName: "rightViewFrame"
          Layout.fillWidth: true
          Layout.fillHeight: true
          Layout.minimumWidth: 0
          color: Cpp_ThemeManager.colors["pane_background"]
          border.color: Cpp_ThemeManager.colors["pane_caption_border"]
          border.width: 1
          clip: true

          ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
              objectName: "rightViewCaption"
              Layout.fillWidth: true
              implicitHeight: 26
              color: Cpp_ThemeManager.colors["pane_caption_bg_top"]
              border.color: Cpp_ThemeManager.colors["pane_caption_border"]

              Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: Cpp_ThemeManager.colors["pane_caption_border"]
              }
              Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Cpp_ThemeManager.colors["pane_caption_border"]
              }

              RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 6

                Image {
                  Layout.preferredWidth: 14
                  Layout.preferredHeight: 14
                  sourceSize: Qt.size(14, 14)
                  source: Cpp_Misc_IconRegistry.iconByIdOn("strip", root.rightCaptionIcon, 16)
                }

                Label {
                  objectName: "rightViewCaptionTitle"
                  text: root.rightCaptionTitle
                  font.bold: true
                  font.pixelSize: 11
                  color: Cpp_ThemeManager.colors["pane_caption_foreground"]
                  elide: Label.ElideRight
                }

                Item { Layout.fillWidth: true }

                Label {
                  font.pixelSize: 10
                  opacity: 0.85
                  color: Cpp_ThemeManager.colors["pane_caption_foreground"]
                  text: root.rightView === 0 && root.isRawSerial
                        ? ("RX " + (Cpp_Acquisition.serialStats.rxBytes || 0) + " B   TX "
                           + (Cpp_Acquisition.serialStats.txBytes || 0) + " B")
                        : ""
                  visible: text.length > 0
                }
              }
            }

            Item {
              Layout.fillWidth: true
              Layout.fillHeight: true
              Layout.minimumWidth: 0

              StackLayout {
                anchors.fill: parent
                anchors.margins: 4
                currentIndex: mainWindow.workbenchRightView
                clip: true

                // Index 0: Original Console + serial assistant utility bar & bottom send bar
                ColumnLayout {
                  Layout.minimumWidth: 0
                  spacing: 4

                  RowLayout {
                    visible: root.isRawSerial
                    Layout.fillWidth: true
                    spacing: 6

                    Label {
                      Layout.fillWidth: true
                      font.pixelSize: 11
                      elide: Label.ElideRight
                      text: qsTr("RX ") + (Cpp_Acquisition.serialStats.rxBytes || 0) + " B / "
                            + (Cpp_Acquisition.serialStats.rxFrames || 0) + " 帧   TX "
                            + (Cpp_Acquisition.serialStats.txBytes || 0) + " B / "
                            + (Cpp_Acquisition.serialStats.txFrames || 0) + " 帧"
                    }
                    Widgets.PushButton {
                      text: qsTr("存RX.bin")
                      onClicked: saveRxBinDialog.open()
                    }
                    Widgets.PushButton {
                      text: qsTr("存全量bin")
                      onClicked: saveAllBinDialog.open()
                    }
                    Widgets.PushButton {
                      text: qsTr("导出日志")
                      onClicked: saveLogDialog.open()
                    }
                    Widgets.PushButton {
                      text: qsTr("喂给 AI 分析")
                      onClicked: {
                        const hexSummary = Cpp_Acquisition.recentSerialHexForAi()
                        if (aiTab)
                          aiTab.prefillPrompt(qsTr("请分析以下串口收发的帧结构、长度规律、校验字节位置与可能的数据含义，并给出组帧建议（只分析不要直接发送）：\n") + hexSummary)
                        root.openLeftView(1, true)
                      }
                    }
                  }

                  Console {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    headerVisible: false
                    compactToolbar: true
                    flexibleWidth: true
                  }

                  Rectangle {
                    visible: root.isRawSerial
                    Layout.fillWidth: true
                    implicitHeight: root.isRawSerial ? 44 : 0
                    radius: 4
                    color: Cpp_ThemeManager.colors["groupbox_background"]
                    border.color: Cpp_ThemeManager.colors["groupbox_border"]

                    RowLayout {
                      anchors.fill: parent
                      anchors.leftMargin: 8
                      anchors.rightMargin: 8
                      spacing: 6

                      ComboBox {
                        Layout.preferredWidth: 92
                        implicitHeight: 30
                        model: ["Hex", qsTr("文本")]
                        currentIndex: Cpp_Acquisition.rawConfig.txInputMode === "text" ? 1 : 0
                        onActivated: (i) => Cpp_Acquisition.setRawValue("txInputMode", i === 1 ? "text" : "hex")
                      }

                      TextField {
                        id: bottomSendInput
                        objectName: "bottomSendInput"
                        Layout.fillWidth: true
                        implicitHeight: 30
                        placeholderText: qsTr("快捷发送（随当前组帧设置加帧头/校验）")
                        onAccepted: {
                          Cpp_Acquisition.sendSerialText(text, bottomBareBox.checked)
                          text = ""
                        }
                      }

                      CheckBox {
                        id: bottomBareBox
                        text: qsTr("裸发")
                        font.pixelSize: 11
                      }

                      Widgets.PushButton {
                        text: qsTr("发送")
                        enabled: Cpp_Acquisition.serialConnected
                        onClicked: {
                          Cpp_Acquisition.sendSerialText(bottomSendInput.text, bottomBareBox.checked)
                          bottomSendInput.text = ""
                        }
                      }
                    }
                  }
                }

                // Index 1: Values table
                ColumnLayout {
                  Layout.minimumWidth: 0
                  spacing: 4

                  Rectangle {
                    Layout.fillWidth: true
                    visible: Cpp_Acquisition.protocol === "gear"
                    implicitHeight: visible ? traceCol.implicitHeight + 12 : 0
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
                    implicitHeight: 24
                    color: Cpp_ThemeManager.colors["groupbox_background"]
                    border.color: Cpp_ThemeManager.colors["groupbox_border"]
                    RowLayout {
                      anchors.fill: parent
                      anchors.leftMargin: 10
                      anchors.rightMargin: 10
                      Label { text: qsTr("点位名称"); Layout.preferredWidth: 130; font.bold: true; font.pixelSize: 11 }
                      Label { text: qsTr("当前值"); Layout.preferredWidth: 110; font.bold: true; font.pixelSize: 11 }
                      Label { text: qsTr("单位"); Layout.preferredWidth: 60; font.bold: true; font.pixelSize: 11 }
                      Label { text: qsTr("原始 / 状态"); Layout.fillWidth: true; font.bold: true; font.pixelSize: 11 }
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
                      text: qsTr("尚未采集数据 —— 可在左侧「参数表单」试采，或点击下方「只读试采 / 开始采集」")
                      opacity: 0.65
                      wrapMode: Label.WrapAtWordBoundaryOrAnywhere
                    }
                  }
                }

                // Index 2: Real-time curve
                ColumnLayout {
                  Layout.minimumWidth: 0
                  spacing: 6

                  Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 34
                    color: Cpp_ThemeManager.colors["groupbox_background"]
                    border.color: Cpp_ThemeManager.colors["groupbox_border"]
                    RowLayout {
                      anchors.fill: parent
                      anchors.leftMargin: 8
                      anchors.rightMargin: 8
                      spacing: 8
                      Label { text: qsTr("曲线点位："); font.pixelSize: 11 }
                      ComboBox {
                        Layout.preferredWidth: 200
                        implicitHeight: 28
                        model: Cpp_Acquisition.pointConfigs
                        textRole: "name"
                        currentIndex: Cpp_Acquisition.curvePointIndex
                        onActivated: (index) => Cpp_Acquisition.curvePointIndex = index
                      }
                      Item { Layout.fillWidth: true }
                      Label {
                        opacity: 0.75
                        font.pixelSize: 11
                        text: qsTr("调试台与数值表可在顶栏工具栏切换查看")
                      }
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
              }
            }
          }
        }
      }
    }
  }

  // Unified bottom bar: full status info on the left + all acquisition/serial actions on the right
  Rectangle {
    objectName: "workbenchStatusBar"
    Layout.fillWidth: true
    implicitHeight: 42
    color: Cpp_ThemeManager.colors["groupbox_background"]
    border.color: Cpp_ThemeManager.colors["groupbox_border"]

    RowLayout {
      anchors.fill: parent
      anchors.leftMargin: 10
      anchors.rightMargin: 8
      spacing: 8

      Rectangle {
        width: 10; height: 10; radius: 5
        color: (Cpp_Acquisition.acquiring || Cpp_Acquisition.serialConnected)
               ? "#2ecc71" : (Cpp_Acquisition.busy ? "#f39c12" : "#95a5a6")
      }

      Label {
        objectName: "workbenchStatusText"
        text: Cpp_Acquisition.statusText
        Layout.fillWidth: true
        Layout.minimumWidth: 40
        elide: Label.ElideRight
        font.pixelSize: 12
      }

      CheckBox {
        visible: !root.isRawSerial
        text: qsTr("CSV 记录")
        checked: Cpp_Acquisition.csvLogging
        ToolTip.text: Cpp_Acquisition.csvLogging
                      ? qsTr("正在记录到：%1").arg(Cpp_Acquisition.csvFilePath)
                      : qsTr("将工作台点位值按采集周期写入 Documents/SerialAgent/csv 下的 CSV 文件")
        ToolTip.visible: hovered
        onClicked: Cpp_Acquisition.setCsvLogging(checked)
      }

      Widgets.PushButton {
        visible: !root.isRawSerial && !Cpp_Acquisition.acquiring
        enabled: !Cpp_Acquisition.busy
        text: qsTr("只读试采")
        onClicked: root.probeAcqSafe()
      }

      Widgets.PushButton {
        visible: !root.isRawSerial && !Cpp_Acquisition.acquiring
        text: qsTr("开始采集")
        onClicked: root.startAcqSafe()
      }

      Widgets.PushButton {
        visible: !root.isRawSerial && Cpp_Acquisition.acquiring
        text: qsTr("停止采集")
        onClicked: Cpp_Acquisition.stopAcquisition()
      }

      Widgets.PushButton {
        visible: root.isRawSerial && !Cpp_Acquisition.serialConnected
        enabled: !Cpp_Acquisition.busy
        text: qsTr("打开串口")
        onClicked: {
          if (Cpp_IO_Manager.isConnected) Cpp_IO_Manager.disconnectDevice()
          Cpp_Acquisition.openSerialPort()
        }
      }

      Widgets.PushButton {
        visible: root.isRawSerial && Cpp_Acquisition.serialConnected
        text: qsTr("关闭串口")
        onClicked: Cpp_Acquisition.closeSerialPort()
      }
    }
  }

  FileDialog {
    id: saveRxBinDialog
    fileMode: FileDialog.SaveFile
    defaultSuffix: "bin"
    nameFilters: ["二进制文件 (*.bin)"]
    onAccepted: Cpp_Acquisition.saveSerialRawBin(selectedFile.toString(), false)
  }
  FileDialog {
    id: saveAllBinDialog
    fileMode: FileDialog.SaveFile
    defaultSuffix: "bin"
    nameFilters: ["二进制文件 (*.bin)"]
    onAccepted: Cpp_Acquisition.saveSerialRawBin(selectedFile.toString(), true)
  }
  FileDialog {
    id: saveLogDialog
    fileMode: FileDialog.SaveFile
    defaultSuffix: "log"
    nameFilters: ["日志文件 (*.log *.txt)"]
    onAccepted: Cpp_Acquisition.exportSerialLogText(selectedFile.toString())
  }
}
