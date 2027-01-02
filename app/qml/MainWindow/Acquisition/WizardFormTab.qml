// SerialAgent — Deterministic parameter form wizard (no AI key required)
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Dialogs

import "../../Widgets" as Widgets

ColumnLayout {
  id: root
  spacing: 8

  property int stageIdx: Cpp_Acquisition.stage
  property bool autoCollapseChecked: true
  signal autoCollapseToggled(bool checked)
  property bool isRawSerial: Cpp_Acquisition.protocol === "serial-232" || Cpp_Acquisition.protocol === "serial-485"

  function protocolComboIndex() {
    const p = Cpp_Acquisition.protocol
    return p === "serial-232" ? 0 : p === "serial-485" ? 1 : p === "modbus-rtu" ? 2 : p === "modbus-tcp" ? 3 : 0
  }

  RowLayout {
    Layout.fillWidth: true
    spacing: 6
    Label {
      Layout.fillWidth: true
      Layout.minimumWidth: 80
      text: qsTr("参数表单向导 · ") + Cpp_Acquisition.stageLabel + qsTr("（无 AI 也可操作）")
      font: Cpp_Misc_CommonFonts.customUiFont(1.0, true)
      elide: Label.ElideRight
    }
    CheckBox {
      text: qsTr("采后收起")
      font.pixelSize: 11
      checked: autoCollapseChecked
      onClicked: autoCollapseToggled(checked)
      ToolTip.text: qsTr("开始采集或打开串口后自动收起左侧参数面板")
      ToolTip.visible: hovered
    }
  }

  function scrollToStage(s) {
    const boxes = isRawSerial
                  ? [ifaceBox, linkBox, serialSendBox, presetsBox, autoReplyBox]
                  : [ifaceBox, linkBox, Cpp_Acquisition.protocol === "gear" ? gearBox : pointsBox, pointsBox, probeBox]
    const box = boxes[Math.max(0, Math.min(4, s))]
    const maxY = Math.max(0, formCol.implicitHeight - formFlick.height)
    formFlick.contentY = Math.max(0, Math.min(box.y, maxY))
  }

  onStageIdxChanged: scrollToStage(stageIdx)

  Flickable {
    id: formFlick
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    contentWidth: width
    contentHeight: formCol.implicitHeight
    boundsBehavior: Flickable.StopAtBounds

    ScrollBar.vertical: ScrollBar {}

    ColumnLayout {
      id: formCol
      width: formFlick.width
      spacing: 8

      RowLayout {
        spacing: 6
        Layout.fillWidth: true
        Widgets.PushButton { text: qsTr("上一步"); onClicked: Cpp_Acquisition.prevStage() }
        Widgets.PushButton { text: qsTr("下一步"); onClicked: Cpp_Acquisition.nextStage() }
        Item { Layout.fillWidth: true }
      }

      // ① Interface
      GroupBox {
        id: ifaceBox
        title: qsTr("① 物理接口与协议")
        Layout.fillWidth: true
        ColumnLayout {
          anchors.fill: parent
          spacing: 6

          ComboBox {
            Layout.fillWidth: true
            model: [qsTr("串口 (RS-232 / RS-485 / USB 转串口)"), qsTr("以太网 (Modbus TCP)")]
            currentIndex: Cpp_Acquisition.transportType
            onActivated: (index) => Cpp_Acquisition.setTransportType(index)
          }

          ComboBox {
            objectName: "protocolSelect"
            Layout.fillWidth: true
            model: [qsTr("RS-232 串口调试"), qsTr("RS-485 总线调试"), "modbus-rtu", "modbus-tcp"]
            currentIndex: protocolComboIndex()
            onActivated: (index) => {
              const vals = ["serial-232", "serial-485", "modbus-rtu", "modbus-tcp"]
              Cpp_Acquisition.setProtocol(vals[index])
            }
          }
        }
      }

      // ② Link params
      GroupBox {
        id: linkBox
        title: qsTr("② 链路参数")
        Layout.fillWidth: true
        ColumnLayout {
          anchors.fill: parent
          spacing: 6

          RowLayout {
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 0
            Label { text: qsTr("串口") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.port
              placeholderText: qsTr("如 /dev/ttyUSB0 或 COM3")
              onEditingFinished: Cpp_Acquisition.setPort(text)
            }
            Widgets.PushButton {
              text: qsTr("刷新")
              onClicked: {
                const ports = Cpp_Acquisition.availableSerialPorts()
                if (Cpp_Acquisition.port.length === 0 && ports.length > 0)
                  Cpp_Acquisition.setPort(ports[0])
                portHint.text = ports.length > 0 ? ports.join(", ") : qsTr("未检测到串口")
              }
            }
            ToolButton {
              text: "▾"
              enabled: !Cpp_Acquisition.serialConnected
              onClicked: { Cpp_Acquisition.refreshSerialPorts(); portPickMenu.open() }
              Menu {
                id: portPickMenu
                y: parent.height
                Repeater {
                  model: Cpp_Acquisition.serialPortNames
                  MenuItem {
                    property string pName: modelData
                    text: pName
                    onTriggered: Cpp_Acquisition.setPort(pName)
                  }
                }
              }
            }
          }

          Label {
            id: portHint
            visible: Cpp_Acquisition.transportType === 0
            Layout.fillWidth: true
            font.pixelSize: 11
            opacity: 0.75
            wrapMode: Label.WrapAtWordBoundaryOrAnywhere
            text: qsTr("点「刷新」查看可用串口；也可直接输入虚拟串口路径")
          }

          GridLayout {
            columns: 2
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 0
            columnSpacing: 8
            rowSpacing: 6

            Label { text: qsTr("波特率") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.baudRate
              onEditingFinished: Cpp_Acquisition.setBaudRate(parseInt(text) || 9600)
            }

            Label { text: qsTr("数据位 / 停止位") }
            RowLayout {
              spacing: 6
              ComboBox {
                model: [7, 8]
                currentIndex: model.indexOf(Cpp_Acquisition.dataBits)
                onActivated: (i) => Cpp_Acquisition.setDataBits(model[i])
              }
              ComboBox {
                model: [1, 2]
                currentIndex: model.indexOf(Cpp_Acquisition.stopBits)
                onActivated: (i) => Cpp_Acquisition.setStopBits(model[i])
              }
            }

            Label { text: qsTr("校验位") }
            ComboBox {
              Layout.fillWidth: true
              model: ["None", "Even", "Odd"]
              currentIndex: model.indexOf(Cpp_Acquisition.parity)
              onActivated: (i) => Cpp_Acquisition.setParity(model[i])
            }

            CheckBox {
              text: qsTr("RS-485 半双工")
              checked: Cpp_Acquisition.rs485HalfDuplex
              onToggled: Cpp_Acquisition.setRs485HalfDuplex(checked)
            }
          }

          RowLayout {
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 0
            spacing: 6
            Label { text: qsTr("流控") }
            ComboBox {
              Layout.fillWidth: true
              enabled: !Cpp_Acquisition.serialConnected
              model: ["none", "rtscts", "xonxoff"]
              currentIndex: Math.max(0, model.indexOf(Cpp_Acquisition.flowControl))
              onActivated: (i) => Cpp_Acquisition.setFlowControl(model[i])
            }
          }

          RowLayout {
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 0
            spacing: 8
            CheckBox {
              text: "RTS"
              font.pixelSize: 11
              checked: Cpp_Acquisition.rawConfig.rtsOn
              onClicked: Cpp_Acquisition.postRtsDtr(checked, Cpp_Acquisition.rawConfig.dtrOn)
            }
            CheckBox {
              text: "DTR"
              font.pixelSize: 11
              checked: Cpp_Acquisition.rawConfig.dtrOn
              onClicked: Cpp_Acquisition.postRtsDtr(Cpp_Acquisition.rawConfig.rtsOn, checked)
            }
            Repeater {
              model: [
                { n: "CTS", on: Cpp_Acquisition.serialStats.cts },
                { n: "DSR", on: Cpp_Acquisition.serialStats.dsr },
                { n: "DCD", on: Cpp_Acquisition.serialStats.dcd },
                { n: "RI", on: Cpp_Acquisition.serialStats.ri }
              ]
              delegate: RowLayout {
                spacing: 3
                property var pinInfo: modelData
                Rectangle { width: 8; height: 8; radius: 4; color: pinInfo.on ? "#2ecc71" : "#8a9096" }
                Label { text: pinInfo.n; font.pixelSize: 10; opacity: 0.85 }
              }
            }
          }

          GridLayout {
            columns: 2
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 1
            columnSpacing: 8
            Label { text: qsTr("主机 IP") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.host
              onEditingFinished: Cpp_Acquisition.setHost(text)
            }
            Label { text: qsTr("TCP 端口") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.tcpPort
              onEditingFinished: Cpp_Acquisition.setTcpPort(parseInt(text) || 502)
            }
          }

          GridLayout {
            columns: 2
            Layout.fillWidth: true
            visible: Cpp_Acquisition.protocol !== "gear" && !isRawSerial
            columnSpacing: 8
            Label { text: qsTr("Modbus 站号") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.unitId
              onEditingFinished: Cpp_Acquisition.setUnitId(parseInt(text) || 1)
            }
            Label { text: qsTr("合批跨洞上限") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.groupGap
              placeholderText: "16"
              onEditingFinished: Cpp_Acquisition.setGroupGap(parseInt(text) || 0)
            }
          }

          RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("采集周期(ms)") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.pollIntervalMs
              onEditingFinished: Cpp_Acquisition.setPollIntervalMs(parseInt(text) || 500)
            }
          }

          RowLayout {
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 0 && !isRawSerial
            Label { text: qsTr("帧间间隔(ms, -1自动)") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.interFrameDelayMs
              onEditingFinished: Cpp_Acquisition.setInterFrameDelayMs(text === "" ? -1 : parseInt(text))
            }
          }
        }
      }

      // RS-232 / RS-485 Serial assistant panels
      GroupBox {
        id: serialSendBox
        title: qsTr("③ 收发组帧与发送控制")
        visible: isRawSerial
        Layout.fillWidth: true

        ColumnLayout {
          anchors.fill: parent
          spacing: 6

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            CheckBox {
              text: qsTr("RX 显示 Hex")
              font.pixelSize: 11
              checked: Cpp_Acquisition.rawConfig.rxHex
              onClicked: Cpp_Acquisition.setRawValue("rxHex", checked)
            }
            ComboBox {
              Layout.preferredWidth: 86
              implicitHeight: 28
              model: ["UTF-8", "ASCII", "GBK", "GB18030"]
              currentIndex: Math.max(0, model.indexOf(Cpp_Acquisition.rawConfig.rxEncoding))
              onActivated: (i) => Cpp_Acquisition.setRawValue("rxEncoding", model[i])
            }
            Label { text: qsTr("切帧ms"); font.pixelSize: 11 }
            TextField {
              Layout.fillWidth: true
              implicitHeight: 28
              enabled: !Cpp_Acquisition.serialConnected
              text: String(Cpp_Acquisition.rawConfig.rxFrameGapMs)
              placeholderText: "-1自动"
              onEditingFinished: Cpp_Acquisition.setRawValue("rxFrameGapMs", parseInt(text))
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label { text: qsTr("输入"); font.pixelSize: 11 }
            ComboBox {
              Layout.preferredWidth: 76
              implicitHeight: 28
              model: ["Hex", qsTr("文本")]
              currentIndex: Cpp_Acquisition.rawConfig.txInputMode === "text" ? 1 : 0
              onActivated: (i) => Cpp_Acquisition.setRawValue("txInputMode", i === 1 ? "text" : "hex")
            }
            Label { text: qsTr("编码"); font.pixelSize: 11 }
            ComboBox {
              Layout.fillWidth: true
              implicitHeight: 28
              model: ["UTF-8", "ASCII", "GBK", "GB18030"]
              currentIndex: Math.max(0, model.indexOf(Cpp_Acquisition.rawConfig.txEncoding))
              onActivated: (i) => Cpp_Acquisition.setRawValue("txEncoding", model[i])
            }
          }

          TextField {
            id: serialTxInput
            Layout.fillWidth: true
            text: ""
            placeholderText: qsTr("Hex 字节或文本指令（支持 \\xAA、\\r、\\n 转义）")
            font.family: "Menlo"
          }

          Label {
            id: previewLabel
            Layout.fillWidth: true
            property string pv: {
              const rc = Cpp_Acquisition.rawConfig // dependency for live refresh
              return Cpp_Acquisition.buildFramePreview(serialTxInput.text, bareCheck.checked)
            }
            text: pv
            font.family: "Menlo"
            font.pixelSize: 10
            wrapMode: Label.WrapAtWordBoundaryOrAnywhere
            maximumLineCount: 3
            elide: Label.ElideRight
            color: pv.startsWith("格式错误") ? "#e74c3c" : Cpp_ThemeManager.colors["text"]
          }

          GridLayout {
            columns: 4
            Layout.fillWidth: true
            columnSpacing: 5
            rowSpacing: 4

            Label { text: qsTr("帧头"); font.pixelSize: 11 }
            TextField {
              Layout.fillWidth: true
              implicitHeight: 26
              text: Cpp_Acquisition.rawConfig.txHeaderHex
              placeholderText: "AA 55"
              onEditingFinished: Cpp_Acquisition.setRawValue("txHeaderHex", text)
            }
            Label { text: qsTr("帧尾"); font.pixelSize: 11 }
            TextField {
              Layout.fillWidth: true
              implicitHeight: 26
              text: Cpp_Acquisition.rawConfig.txTailHex
              placeholderText: "0D 0A"
              onEditingFinished: Cpp_Acquisition.setRawValue("txTailHex", text)
            }

            Label { text: qsTr("校验"); font.pixelSize: 11 }
            ComboBox {
              Layout.columnSpan: 3
              Layout.fillWidth: true
              implicitHeight: 26
              model: ["none", "sum8", "xor8", "crc16-modbus", "crc16-ccitt"]
              currentIndex: Math.max(0, model.indexOf(Cpp_Acquisition.rawConfig.txChecksum))
              onActivated: (i) => Cpp_Acquisition.setRawValue("txChecksum", model[i])
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 8
            CheckBox {
              text: qsTr("含帧头算校验")
              font.pixelSize: 11
              checked: Cpp_Acquisition.rawConfig.txChecksumIncludeHeader
              onClicked: Cpp_Acquisition.setRawValue("txChecksumIncludeHeader", checked)
            }
            CheckBox {
              text: qsTr("CRC 高字节在前")
              font.pixelSize: 11
              checked: Cpp_Acquisition.rawConfig.txCrcHiFirst
              onClicked: Cpp_Acquisition.setRawValue("txCrcHiFirst", checked)
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            CheckBox {
              id: bareCheck
              text: qsTr("本条裸发")
              font.pixelSize: 11
            }
            Widgets.PushButton {
              Layout.fillWidth: true
              text: Cpp_Acquisition.serialConnected ? qsTr("立即发送") : qsTr("（未打开串口）")
              enabled: Cpp_Acquisition.serialConnected
              onClicked: Cpp_Acquisition.sendSerialText(serialTxInput.text, bareCheck.checked)
            }
            Widgets.PushButton {
              text: Cpp_Acquisition.serialConnected ? qsTr("关闭串口") : qsTr("打开串口")
              onClicked: {
                if (Cpp_Acquisition.serialConnected) Cpp_Acquisition.closeSerialPort()
                else Cpp_Acquisition.openSerialPort()
              }
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label { text: qsTr("定时ms"); font.pixelSize: 11 }
            TextField {
              id: rawTimerTf
              Layout.preferredWidth: 60
              implicitHeight: 26
              text: String(Cpp_Acquisition.rawConfig.timerIntervalMs)
              onEditingFinished: Cpp_Acquisition.setRawValue("timerIntervalMs", parseInt(text))
            }
            Label { text: qsTr("次数"); font.pixelSize: 11 }
            TextField {
              id: rawCountTf
              Layout.preferredWidth: 50
              implicitHeight: 26
              text: String(Cpp_Acquisition.rawConfig.timerCount)
              onEditingFinished: Cpp_Acquisition.setRawValue("timerCount", parseInt(text))
            }
            Widgets.PushButton {
              text: Cpp_Acquisition.serialStats.timerActive ? qsTr("停定时") : qsTr("开始定时")
              enabled: Cpp_Acquisition.serialConnected
              onClicked: {
                if (Cpp_Acquisition.serialStats.timerActive)
                  Cpp_Acquisition.stopSerialTimer()
                else
                  Cpp_Acquisition.startSerialTimer(serialTxInput.text, parseInt(rawTimerTf.text) || 1000, parseInt(rawCountTf.text) || 0, bareCheck.checked)
              }
            }
            Label { text: (Cpp_Acquisition.serialStats.timerSentTotal || 0); font.pixelSize: 11; opacity: 0.8 }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label { text: qsTr("批量间隔ms"); font.pixelSize: 11 }
            TextField {
              id: textOfBatchGap
              Layout.preferredWidth: 62
              implicitHeight: 26
              text: String(Cpp_Acquisition.rawConfig.batchGapMs)
              onEditingFinished: Cpp_Acquisition.setRawValue("batchGapMs", parseInt(text))
            }
            Widgets.PushButton {
              Layout.fillWidth: true
              text: Cpp_Acquisition.serialStats.batchActive ? qsTr("停止批量发送") : qsTr("批量发送启用项")
              enabled: Cpp_Acquisition.serialConnected
              onClicked: {
                if (Cpp_Acquisition.serialStats.batchActive)
                  Cpp_Acquisition.stopSerialBatch()
                else
                  Cpp_Acquisition.startSerialBatch([], parseInt(textOfBatchGap.text) || 50)
              }
            }
            Label { text: (Cpp_Acquisition.serialStats.batchSentTotal || 0); font.pixelSize: 11; opacity: 0.8 }
          }
        }
      }

      // Fix helper ids reference by using local aliases on root for those fields
      GroupBox {
        id: presetsBox
        title: qsTr("④ 快捷指令库（随设备档案保存）")
        visible: isRawSerial
        Layout.fillWidth: true

        ColumnLayout {
          anchors.fill: parent
          spacing: 5

          ListView {
            id: presetsList
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(210, Math.max(46, (Cpp_Acquisition.quickPresets.length || 0) * 66 + 8))
            clip: true
            spacing: 4
            model: Cpp_Acquisition.quickPresets

            delegate: Rectangle {
              id: pcard
              property var pData: modelData
              property int pIdx: index
              width: presetsList.width
              implicitHeight: 62
              radius: 5
              color: Cpp_ThemeManager.colors["base"]
              border.color: Cpp_ThemeManager.colors["groupbox_border"]

              ColumnLayout {
                anchors.fill: parent
                anchors.margins: 4
                spacing: 3

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 4
                  CheckBox {
                    checked: pcard.pData.enabled !== false
                    onClicked: Cpp_Acquisition.updateQuickPreset(pcard.pIdx, "enabled", checked)
                  }
                  TextField {
                    Layout.fillWidth: true
                    implicitHeight: 24
                    text: pcard.pData.name || ""
                    onEditingFinished: Cpp_Acquisition.updateQuickPreset(pcard.pIdx, "name", text)
                  }
                  ToolButton {
                    text: "↑"
                    implicitWidth: 24
                    implicitHeight: 24
                    onClicked: Cpp_Acquisition.moveQuickPreset(pcard.pIdx, Math.max(0, pcard.pIdx - 1))
                  }
                  ToolButton {
                    text: "✕"
                    implicitWidth: 24
                    implicitHeight: 24
                    onClicked: Cpp_Acquisition.removeQuickPreset(pcard.pIdx)
                  }
                }

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 4
                  TextField {
                    Layout.fillWidth: true
                    implicitHeight: 25
                    text: pcard.pData.text || ""
                    placeholderText: pcard.pData.inputMode === "text" ? "AT\\r\\n" : "01 03 00 00"
                    onEditingFinished: Cpp_Acquisition.updateQuickPreset(pcard.pIdx, "text", text)
                  }
                  ComboBox {
                    Layout.preferredWidth: 64
                    implicitHeight: 25
                    model: ["hex", "text"]
                    currentIndex: pcard.pData.inputMode === "text" ? 1 : 0
                    onActivated: (i) => Cpp_Acquisition.updateQuickPreset(pcard.pIdx, "inputMode", model[i])
                  }
                  Widgets.PushButton {
                    implicitHeight: 25
                    text: qsTr("发送")
                    enabled: Cpp_Acquisition.serialConnected
                    onClicked: Cpp_Acquisition.sendQuickPreset(pcard.pIdx)
                  }
                }
              }
            }

            Label {
              anchors.centerIn: parent
              visible: Cpp_Acquisition.quickPresets.length === 0
              text: qsTr("暂无预置指令，点下方「＋添加」")
              font.pixelSize: 11
              opacity: 0.6
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Widgets.PushButton { Layout.fillWidth: true; text: qsTr("＋添加"); onClicked: Cpp_Acquisition.addQuickPreset() }
            Widgets.PushButton { text: qsTr("导入…"); onClicked: importPresetsDialog.open() }
            Widgets.PushButton { text: qsTr("导出…"); onClicked: exportPresetsDialog.open() }
          }
        }
      }

      GroupBox {
        id: autoReplyBox
        title: qsTr("⑤ 自动应答规则（模拟下位机）")
        visible: isRawSerial
        Layout.fillWidth: true

        ColumnLayout {
          anchors.fill: parent
          spacing: 5

          ListView {
            id: rulesList
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(210, Math.max(44, (Cpp_Acquisition.autoReplyRules.length || 0) * 66 + 8))
            clip: true
            spacing: 4
            model: Cpp_Acquisition.autoReplyRules

            delegate: Rectangle {
              id: rcard
              property var rData: modelData
              property int rIdx: index
              width: rulesList.width
              implicitHeight: 62
              radius: 5
              color: Cpp_ThemeManager.colors["base"]
              border.color: Cpp_ThemeManager.colors["groupbox_border"]

              ColumnLayout {
                anchors.fill: parent
                anchors.margins: 4
                spacing: 3

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 4
                  CheckBox {
                    checked: rcard.rData.enabled !== false
                    onClicked: Cpp_Acquisition.updateAutoReplyRule(rcard.rIdx, "enabled", checked)
                  }
                  ComboBox {
                    Layout.preferredWidth: 82
                    implicitHeight: 24
                    model: ["prefix", "contains", "exact"]
                    currentIndex: Math.max(0, model.indexOf(rcard.rData.matchType))
                    onActivated: (i) => Cpp_Acquisition.updateAutoReplyRule(rcard.rIdx, "matchType", model[i])
                  }
                  Label { text: qsTr("延时"); font.pixelSize: 10 }
                  TextField {
                    Layout.preferredWidth: 48
                    implicitHeight: 24
                    text: String(rcard.rData.delayMs || 0)
                    onEditingFinished: Cpp_Acquisition.updateAutoReplyRule(rcard.rIdx, "delayMs", parseInt(text) || 0)
                  }
                  Label { text: qsTr("中%1").arg(rcard.rData.hitCount || 0); font.pixelSize: 10 }
                  Item { Layout.fillWidth: true }
                  ToolButton {
                    text: "✕"
                    implicitWidth: 22
                    implicitHeight: 24
                    onClicked: Cpp_Acquisition.removeAutoReplyRule(rcard.rIdx)
                  }
                }

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 4
                  TextField {
                    Layout.fillWidth: true
                    implicitHeight: 25
                    text: rcard.rData.matchHex || ""
                    placeholderText: qsTr("匹配 hex")
                    onEditingFinished: Cpp_Acquisition.updateAutoReplyRule(rcard.rIdx, "matchHex", text)
                  }
                  TextField {
                    Layout.fillWidth: true
                    implicitHeight: 25
                    text: rcard.rData.replyHex || ""
                    placeholderText: qsTr("回复 hex")
                    onEditingFinished: Cpp_Acquisition.updateAutoReplyRule(rcard.rIdx, "replyHex", text)
                  }
                  CheckBox {
                    text: "CRC"
                    font.pixelSize: 10
                    checked: rcard.rData.appendCrc16 === true
                    onClicked: Cpp_Acquisition.updateAutoReplyRule(rcard.rIdx, "appendCrc16", checked)
                  }
                }
              }
            }

            Label {
              anchors.centerIn: parent
              visible: Cpp_Acquisition.autoReplyRules.length === 0
              text: qsTr("未配置自动应答（电脑可作为模拟下位机）")
              font.pixelSize: 11
              opacity: 0.6
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Widgets.PushButton { text: qsTr("＋添加规则"); onClicked: Cpp_Acquisition.addAutoReplyRule() }
            Widgets.PushButton { text: qsTr("清零命中"); onClicked: Cpp_Acquisition.clearAutoReplyHits() }
            Item { Layout.fillWidth: true }
          }
        }
      }

      GroupBox {
        id: rs485Box
        title: qsTr("⑥ RS-485 专属参数")
        visible: Cpp_Acquisition.protocol === "serial-485"
        Layout.fillWidth: true

        ColumnLayout {
          anchors.fill: parent
          spacing: 6

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            CheckBox {
              text: qsTr("本地回显滤除")
              font.pixelSize: 11
              enabled: !Cpp_Acquisition.serialConnected
              checked: Cpp_Acquisition.rawConfig.echoFilterEnabled
              onClicked: Cpp_Acquisition.setRawValue("echoFilterEnabled", checked)
            }
            Label { text: qsTr("窗口ms"); font.pixelSize: 11 }
            TextField {
              Layout.preferredWidth: 56
              implicitHeight: 26
              enabled: !Cpp_Acquisition.serialConnected
              text: String(Cpp_Acquisition.rawConfig.echoWindowMs)
              onEditingFinished: Cpp_Acquisition.setRawValue("echoWindowMs", parseInt(text))
            }
            Label { text: qsTr("总线静默ms"); font.pixelSize: 11 }
            TextField {
              Layout.preferredWidth: 56
              implicitHeight: 26
              enabled: !Cpp_Acquisition.serialConnected
              text: String(Cpp_Acquisition.rawConfig.minBusIdleMs)
              onEditingFinished: Cpp_Acquisition.setRawValue("minBusIdleMs", parseInt(text))
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label { text: qsTr("方向"); font.pixelSize: 11 }
            ComboBox {
              Layout.fillWidth: true
              implicitHeight: 28
              enabled: !Cpp_Acquisition.serialConnected
              model: ["auto", "rts"]
              currentIndex: Cpp_Acquisition.rawConfig.rs485Direction === "rts" ? 1 : 0
              onActivated: (i) => Cpp_Acquisition.setRawValue("rs485Direction", model[i])
              ToolTip.text: qsTr("auto=USB-485 硬件自动方向；rts=软件 RTS 控制 DE 方向")
              ToolTip.visible: hovered
            }
            Label { text: qsTr("RTS前/后ms"); font.pixelSize: 11 }
            TextField {
              Layout.preferredWidth: 44
              implicitHeight: 26
              enabled: !Cpp_Acquisition.serialConnected
              text: String(Cpp_Acquisition.rawConfig.rtsLeadMs)
              onEditingFinished: Cpp_Acquisition.setRawValue("rtsLeadMs", parseInt(text))
            }
            TextField {
              Layout.preferredWidth: 44
              implicitHeight: 26
              enabled: !Cpp_Acquisition.serialConnected
              text: String(Cpp_Acquisition.rawConfig.rtsTrailMs)
              onEditingFinished: Cpp_Acquisition.setRawValue("rtsTrailMs", parseInt(text))
            }
          }
        }
      }

      FileDialog {
        id: importPresetsDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON (*.json)"]
        onAccepted: Cpp_Acquisition.importQuickPresets(selectedFile.toString())
      }
      FileDialog {
        id: exportPresetsDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: ["JSON (*.json)"]
        onAccepted: Cpp_Acquisition.exportQuickPresets(selectedFile.toString())
      }

      // Gear plugin panel
      GroupBox {
        id: gearBox
        title: qsTr("③ Gear 插件（本地沙箱运行）")
        visible: false
        Layout.fillWidth: true

        ColumnLayout {
          anchors.fill: parent
          spacing: 6

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            ComboBox {
              id: gearPickBox
              Layout.fillWidth: true
              model: Cpp_Acquisition.gearLabels
              currentIndex: Cpp_Acquisition.selectedGearIndex
              displayText: Cpp_Acquisition.selectedGearLabel
              onActivated: (index) => Cpp_Acquisition.selectGearAtIndex(index)
            }
            ComboBox {
              id: verPickBox
              Layout.preferredWidth: 86
              model: Cpp_Acquisition.gearVersionLabels
              currentIndex: Cpp_Acquisition.selectedGearVersionIndex
              displayText: Cpp_Acquisition.selectedGearVersionLabel
              onActivated: (i) => Cpp_Acquisition.selectGearVersionAt(i)
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Widgets.PushButton {
              text: qsTr("导入 .wasm…")
              onClicked: gearFileDialog.open()
            }
            Widgets.PushButton {
              text: qsTr("刷新库")
              onClicked: Cpp_Acquisition.refreshGearLibrary()
            }
            Item { Layout.fillWidth: true }
          }

          Label {
            Layout.fillWidth: true
            text: Cpp_Acquisition.gearMetaText
            wrapMode: Label.WrapAtWordBoundaryOrAnywhere
            font.pixelSize: 11
          }

          CheckBox {
            Layout.fillWidth: true
            text: qsTr("poll_output 非 JSON 字节写回串口")
            checked: Cpp_Acquisition.gearPollWritesSerial
            onToggled: Cpp_Acquisition.setGearPollWritesSerial(checked)
          }

          Label {
            Layout.fillWidth: true
            visible: Cpp_Acquisition.transportType === 0 && Cpp_Acquisition.port.length === 0
            text: qsTr("串口留空时「开始采集」进入纯定时模式（靠 timer_interval 运行 poll_output）")
            wrapMode: Label.WrapAtWordBoundaryOrAnywhere
            font.pixelSize: 10
            opacity: 0.75
          }

          Label { text: qsTr("离线回放（无需硬件）"); font.bold: true }
          TextField {
            id: replayHexField
            Layout.fillWidth: true
            placeholderText: qsTr("粘贴十六进制帧，如 AA 55 19 3C 7F")
            font.family: "Menlo"
          }
          Widgets.PushButton {
            Layout.fillWidth: true
            text: qsTr("回放试采（喂给沙箱 Gear）")
            enabled: !Cpp_Acquisition.busy && !Cpp_Acquisition.acquiring
            onClicked: Cpp_Acquisition.replayGearHex(replayHexField.text)
          }
        }
      }

      FileDialog {
        id: gearFileDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["Wasm Gear (*.wasm)", "所有文件 (*)"]
        onAccepted: Cpp_Acquisition.importGearWasm(selectedFile.toString())
      }

      FileDialog {
        id: importPointsDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["点位表 (*.csv *.json)", "CSV (*.csv)", "JSON (*.json)"]
        onAccepted: Cpp_Acquisition.importPointsFile(selectedFile.toString())
      }

      FileDialog {
        id: exportPointsDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "csv"
        nameFilters: ["CSV (*.csv)"]
        onAccepted: Cpp_Acquisition.exportPointsToFile(selectedFile.toString())
      }

      // ③ Points editor
      GroupBox {
        id: pointsBox
        title: qsTr("③ 点位表（只读寄存器/线圈）")
        visible: Cpp_Acquisition.protocol !== "gear" && !isRawSerial
        Layout.fillWidth: true
        ColumnLayout {
          anchors.fill: parent
          spacing: 6

          Repeater {
            model: Cpp_Acquisition.pointConfigs
            delegate: Rectangle {
              id: card
              property var cfg: modelData
              property int rowIdx: index

              Layout.fillWidth: true
              implicitHeight: cardCol.implicitHeight + 12
              radius: 6
              color: Cpp_ThemeManager.colors["base"]
              border.color: Cpp_ThemeManager.colors["groupbox_border"]

              ColumnLayout {
                id: cardCol
                anchors.fill: parent
                anchors.margins: 6
                spacing: 5

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 5
                  TextField {
                    Layout.fillWidth: true
                    text: card.cfg.name || ""
                    placeholderText: qsTr("名称")
                    onEditingFinished: Cpp_Acquisition.updatePoint(card.rowIdx, "name", text)
                  }
                  ComboBox {
                    Layout.preferredWidth: 62
                    model: [1, 2, 3, 4]
                    currentIndex: model.indexOf(Number(card.cfg["function"]))
                    onActivated: (i) => Cpp_Acquisition.updatePoint(card.rowIdx, "function", model[i])
                  }
                  Widgets.PushButton {
                    Layout.preferredWidth: 38
                    text: "✕"
                    onClicked: Cpp_Acquisition.removePoint(card.rowIdx)
                  }
                }

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 5
                  TextField {
                    Layout.preferredWidth: 66
                    text: card.cfg.address !== undefined ? String(card.cfg.address) : ""
                    placeholderText: qsTr("地址")
                    onEditingFinished: Cpp_Acquisition.updatePoint(card.rowIdx, "address", parseInt(text) || 0)
                  }
                  ComboBox {
                    Layout.preferredWidth: 106
                    model: ["UINT16", "INT16", "UINT32", "INT32", "FLOAT32"]
                    currentIndex: model.indexOf(card.cfg.dataType)
                    onActivated: (i) => Cpp_Acquisition.updatePoint(card.rowIdx, "dataType", model[i])
                  }
                  TextField {
                    Layout.fillWidth: true
                    text: card.cfg.scale !== undefined ? String(card.cfg.scale) : ""
                    placeholderText: qsTr("缩放")
                    onEditingFinished: Cpp_Acquisition.updatePoint(card.rowIdx, "scale", parseFloat(text) || 1.0)
                  }
                }

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 5
                  TextField {
                    Layout.preferredWidth: 80
                    text: card.cfg.offset !== undefined ? String(card.cfg.offset) : ""
                    placeholderText: qsTr("偏移")
                    onEditingFinished: Cpp_Acquisition.updatePoint(card.rowIdx, "offset", parseFloat(text) || 0)
                  }
                  TextField {
                    Layout.preferredWidth: 80
                    text: card.cfg.unit || ""
                    placeholderText: qsTr("单位")
                    onEditingFinished: Cpp_Acquisition.updatePoint(card.rowIdx, "unit", text)
                  }
                  Label {
                    Layout.fillWidth: true
                    text: qsTr("偏移 / 单位")
                    font.pixelSize: 10
                    opacity: 0.6
                    elide: Label.ElideRight
                  }
                }
              }
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Widgets.PushButton {
              Layout.fillWidth: true
              text: qsTr("＋ 添加点位")
              onClicked: Cpp_Acquisition.addDefaultPoint()
            }
            Widgets.PushButton {
              text: qsTr("导入点位表…")
              onClicked: importPointsDialog.open()
            }
            Widgets.PushButton {
              text: qsTr("导出 CSV…")
              onClicked: exportPointsDialog.open()
            }
          }
        }
      }

      // ④ Probe action
      GroupBox {
        id: probeBox
        title: isRawSerial ? qsTr("⑦ 串口试听") : (Cpp_Acquisition.protocol === "gear" ? qsTr("Gear 试采") : qsTr("④ 只读试采（不写设备）"))
        Layout.fillWidth: true
        ColumnLayout {
          anchors.fill: parent
          spacing: 6
          Widgets.PushButton {
            Layout.fillWidth: true
            text: isRawSerial ? (Cpp_Acquisition.busy ? qsTr("正在试听…") : qsTr("试听串口 1.2 秒"))
                             : (Cpp_Acquisition.busy ? qsTr("正在试采…") : qsTr("执行一次只读试采"))
            enabled: !Cpp_Acquisition.busy && !Cpp_Acquisition.acquiring
            onClicked: {
              if (Cpp_IO_Manager.isConnected)
                Cpp_IO_Manager.disconnectDevice()
              Cpp_Acquisition.runProbe()
            }
          }
          Label {
            Layout.fillWidth: true
            wrapMode: Label.WrapAtWordBoundaryOrAnywhere
            font.pixelSize: 12
            visible: Cpp_Acquisition.protocol !== "gear"
            text: Cpp_Acquisition.lastTxHex.length > 0
                  ? qsTr("TX: %1\nRX: %2").arg(Cpp_Acquisition.lastTxHex).arg(Cpp_Acquisition.lastRxHex)
                  : qsTr("试采后会在这里显示最近一次原始收发十六进制字节")
          }
        }
      }
    }
  }
}
