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

  Label {
    Layout.fillWidth: true
    text: qsTr("参数表单向导 · 当前：") + Cpp_Acquisition.stageLabel + qsTr("（无 AI 也可完整操作）")
    font: Cpp_Misc_CommonFonts.customUiFont(1.05, true)
    wrapMode: Label.WrapAtWordBoundaryOrAnywhere
  }

  function scrollToStage(s) {
    const boxes = [ifaceBox, linkBox, Cpp_Acquisition.protocol === "gear" ? gearBox : pointsBox, pointsBox, probeBox]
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
            Layout.fillWidth: true
            model: ["modbus-rtu", "modbus-tcp", "gear"]
            currentIndex: Math.max(0, model.indexOf(Cpp_Acquisition.protocol))
            onActivated: (index) => Cpp_Acquisition.setProtocol(model[index])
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
            visible: Cpp_Acquisition.protocol !== "gear"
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
            visible: Cpp_Acquisition.transportType === 0
            Label { text: qsTr("帧间间隔(ms, -1自动)") }
            TextField {
              Layout.fillWidth: true
              text: Cpp_Acquisition.interFrameDelayMs
              onEditingFinished: Cpp_Acquisition.setInterFrameDelayMs(text === "" ? -1 : parseInt(text))
            }
          }
        }
      }

      // Gear plugin panel
      GroupBox {
        id: gearBox
        title: qsTr("③ Gear 插件（本地沙箱运行）")
        visible: Cpp_Acquisition.protocol === "gear"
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
        visible: Cpp_Acquisition.protocol !== "gear"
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
        title: qsTr("④ 只读试采（不写设备）")
        Layout.fillWidth: true
        ColumnLayout {
          anchors.fill: parent
          spacing: 6
          Widgets.PushButton {
            Layout.fillWidth: true
            text: Cpp_Acquisition.busy ? qsTr("正在试采…") : qsTr("执行一次只读试采")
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
