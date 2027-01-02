// SerialAgent — AI chat & wizard-cards tab (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import "../../Widgets" as Widgets

ColumnLayout {
  id: root

  spacing: 8
  property bool keyBarOpen: false
  signal switchToForm()

  function prefillPrompt(text) {
    inputArea.text = text
    inputArea.forceActiveFocus()
  }

  function sendCurrent() {
    const t = inputArea.text.trim()
    if (t.length === 0 || Cpp_Agent.busy || Cpp_Agent.waitingConfirmation)
      return
    Cpp_Agent.sendUserMessage(t)
    inputArea.text = ""
  }

  RowLayout {
    spacing: 6
    Layout.fillWidth: true

    Rectangle {
      width: 8; height: 8; radius: 4
      color: Cpp_Agent.hasApiKey ? "#2ecc71" : "#e67e22"
      Layout.alignment: Qt.AlignVCenter
    }

    Label {
      text: Cpp_Agent.hasApiKey ? qsTr("已配置模型 Key") : qsTr("未配置 Key（纯向导可用）")
      font.pixelSize: 12
      Layout.fillWidth: true
      elide: Label.ElideRight
    }

    Widgets.PushButton {
      text: root.keyBarOpen ? qsTr("收起") : qsTr("设置 Key")
      onClicked: root.keyBarOpen = !root.keyBarOpen
    }

    Widgets.PushButton {
      text: qsTr("清空")
      onClicked: Cpp_Agent.clearChat()
    }
  }

  Rectangle {
    visible: root.keyBarOpen
    Layout.fillWidth: true
    implicitHeight: keyCol.implicitHeight + 16
    radius: 6
    color: Cpp_ThemeManager.colors["base"]
    border.color: Cpp_ThemeManager.colors["groupbox_border"]

    ColumnLayout {
      id: keyCol
      anchors.fill: parent
      anchors.margins: 8
      spacing: 6

      TextField {
        id: keyInput
        Layout.fillWidth: true
        echoMode: TextInput.PasswordEchoOnEdit
        placeholderText: qsTr("粘贴 DeepSeek API Key（存系统钥匙串）")
      }
      TextField {
        id: urlInput
        Layout.fillWidth: true
        text: Cpp_Agent.baseUrl
        placeholderText: "https://api.deepseek.com"
      }
      TextField {
        id: modelInput
        Layout.fillWidth: true
        text: Cpp_Agent.model
        placeholderText: "deepseek-chat"
      }
      RowLayout {
        Layout.fillWidth: true
        Widgets.PushButton {
          Layout.fillWidth: true
          text: qsTr("保存设置")
          onClicked: {
            if (keyInput.text.trim().length > 0)
              Cpp_Agent.setApiKey(keyInput.text)
            Cpp_Agent.baseUrl = urlInput.text
            Cpp_Agent.model = modelInput.text
            keyInput.text = ""
            root.keyBarOpen = false
          }
        }
        Widgets.PushButton {
          text: qsTr("清除 Key")
          onClicked: Cpp_Agent.clearApiKey()
        }
      }
    }
  }

  Rectangle {
    visible: !Cpp_Agent.hasApiKey
    Layout.fillWidth: true
    implicitHeight: noKeyText.implicitHeight + 28
    radius: 6
    color: Qt.rgba(1.0, 0.62, 0.2, 0.12)
    border.color: Qt.rgba(1.0, 0.62, 0.2, 0.5)

    ColumnLayout {
      anchors.fill: parent
      anchors.margins: 8
      spacing: 6
      Label {
        id: noKeyText
        Layout.fillWidth: true
        wrapMode: Label.WrapAtWordBoundaryOrAnywhere
        font.pixelSize: 12
        text: qsTr("未设置 DeepSeek API Key 时不影响设备采集：可直接点上方「参数表单」使用完整的分步向导。设置 Key 后，也可以在这里用自然语言驱动同一个向导。")
      }
      Widgets.PushButton {
        text: qsTr("切到参数表单向导 →")
        onClicked: root.switchToForm()
      }
    }
  }

  ListView {
    id: chatList

    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    spacing: 6
    model: Cpp_Agent.chatItems

    onCountChanged: Qt.callLater(chatList.positionViewAtEnd)

    footer: ColumnLayout {
      width: chatList.width
      visible: Cpp_Agent.streamingText.length > 0
      spacing: 4
      Rectangle {
        Layout.fillWidth: true
        implicitHeight: streamingLabel.implicitHeight + 16
        radius: 8
        color: Cpp_ThemeManager.colors["groupbox_background"]
        border.color: "#2bbbad"
        Label {
          id: streamingLabel
          anchors.fill: parent
          anchors.margins: 8
          wrapMode: Label.WrapAtWordBoundaryOrAnywhere
          text: Cpp_Agent.streamingText
          textFormat: Label.PlainText
          font.pixelSize: 13
        }
      }
      Label {
        visible: Cpp_Agent.streamingText.length === 0 && Cpp_Agent.busy
        text: qsTr("AI 正在思考…")
        opacity: 0.7
      }
    }

    delegate: Rectangle {
      radius: 8
      property int kindType: {
        const k = modelData.kind
        if (k === "user") return 0
        if (k === "assistant") return 1
        if (k === "confirm") return 2
        if (k === "error") return 3
        return 4
      }

      width: kindType === 0 ? Math.min(chatList.width * 0.86, 520) : chatList.width - 8
      x: kindType === 0 ? Math.max(0, chatList.width - width - 8) : 0
      implicitHeight: contentCol.implicitHeight + 16
      color: {
        if (kindType === 0) return "#1d7a78"
        if (kindType === 2) return Qt.rgba(1.0, 0.65, 0.2, 0.14)
        if (kindType === 3) return Qt.rgba(0.9, 0.2, 0.2, 0.12)
        if (kindType === 4) return "transparent"
        return Cpp_ThemeManager.colors["groupbox_background"]
      }
      border.color: kindType === 2 ? "#d98a1e" : Cpp_ThemeManager.colors["groupbox_border"]
      border.width: kindType === 4 ? 0 : 1

      ColumnLayout {
        id: contentCol
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        Label {
          id: bubbleText
          Layout.fillWidth: true
          text: modelData.text || ""
          wrapMode: Label.WrapAtWordBoundaryOrAnywhere
          font.pixelSize: kindType === 4 ? 11 : 13
          opacity: kindType === 4 ? 0.85 : 1.0
          color: kindType === 0 ? "#ffffff" : Cpp_ThemeManager.colors["text"]
          textFormat: Label.PlainText
        }

        RowLayout {
          visible: kindType === 2 && modelData.status === "pending"
          spacing: 8
          Widgets.PushButton {
            text: qsTr("允许执行")
            onClicked: Cpp_Agent.respondConfirmation(modelData.toolCallId, true)
          }
          Widgets.PushButton {
            text: qsTr("拒绝")
            onClicked: Cpp_Agent.respondConfirmation(modelData.toolCallId, false)
          }
        }

        Label {
          visible: kindType === 2 && modelData.status !== "pending"
          text: modelData.status === "approved" ? qsTr("✓ 已允许执行") : qsTr("✕ 已拒绝")
          opacity: 0.75
          font.pixelSize: 12
        }
      }
    }
  }

  ColumnLayout {
    Layout.fillWidth: true
    spacing: 6

    TextArea {
      id: inputArea
      Layout.fillWidth: true
      Layout.preferredHeight: 56
      wrapMode: TextArea.Wrap
      placeholderText: Cpp_Agent.hasApiKey
                       ? qsTr("描述你的设备，或粘贴一段报文/寄存器表… (Enter 发送, Shift+Enter 换行)")
                       : qsTr("设置 API Key 后可与 AI 对话；现在可直接切到「参数表单」使用向导")
      enabled: !(Cpp_Agent.busy || Cpp_Agent.waitingConfirmation)

      Keys.onReturnPressed: function(event) {
        if (!(event.modifiers & Qt.ShiftModifier)) {
          root.sendCurrent()
          event.accepted = true
        }
      }
    }

    RowLayout {
      Layout.fillWidth: true
      spacing: 8

      Widgets.PushButton {
        Layout.fillWidth: true
        text: Cpp_Agent.busy || Cpp_Agent.waitingConfirmation ? qsTr("AI 处理中…") : qsTr("发送")
        enabled: !(Cpp_Agent.busy || Cpp_Agent.waitingConfirmation)
        onClicked: root.sendCurrent()
      }

      Widgets.PushButton {
        visible: Cpp_Agent.busy || Cpp_Agent.waitingConfirmation
        text: qsTr("停止")
        onClicked: Cpp_Agent.stopTurn()
      }
    }
  }
}
