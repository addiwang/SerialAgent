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
 */

import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls

import "../../Widgets" as Widgets
import "../../Commands" as Commands

Rectangle {
  id: root

  //
  // Custom signals
  //
  signal projectEditorClicked()
  property var mwPalette: null
  property var dashboard: null
  property bool autoHide: false
  property bool toolbarEnabled: true
  property bool dashboardVisible: false
  property bool workbenchActive: false
  signal openProfilesRequested()
  readonly property bool dashboardMode: !showContent && dashboardVisible
  readonly property bool showContent: toolbarEnabled && !(autoHide && dashboardVisible)

  //
  // Calculate offset based on platform
  //
  property int titlebarHeight: Cpp_NativeWindow.titlebarHeight(mainWindow)
  Connections {
    target: mainWindow
    function onVisibilityChanged() {
      root.titlebarHeight = Cpp_NativeWindow.titlebarHeight(mainWindow)
    }
  }

  //
  // Animated toolbar content height
  //
  property int toolbarContentHeight: showContent ? (workbenchActive ? 72 : 80) : 0
  Behavior on toolbarContentHeight {
    NumberAnimation {
      duration: 250
      easing.type: Easing.OutCubic
    }
  }

  Layout.minimumHeight: titlebarHeight + toolbarContentHeight
  Layout.maximumHeight: titlebarHeight + toolbarContentHeight

  //
  // Command registry plumbing
  //
  Commands.AppCommandBindings {
    id: _tbAppBindings

    mwPalette: root.mwPalette
    dashboard: root.dashboard
    dashboardVisible: root.dashboardVisible
  } Commands.DashboardCommandBindings {
    id: _tbDashBindings
  } Commands.CommandModel {
    id: _tbModel

    context: "app"
    bindingSets: [_tbAppBindings, _tbDashBindings]
  }

  //
  // Top toolbar section
  //
  Rectangle {
    anchors {
      top: parent.top
      left: parent.left
      right: parent.right
    }

    Behavior on color {
      ColorAnimation { duration: 250; easing.type: Easing.OutCubic }
    }

    height: root.titlebarHeight
    color: (app.runtimeMode || root.dashboardMode)
           ? Cpp_ThemeManager.colors["dashboard_background"]
           : Cpp_ThemeManager.colors["toolbar_top"]
  }

  //
  // Titlebar text
  //
  Label {
    anchors {
      topMargin: 6
      top: parent.top
      horizontalCenter: parent.horizontalCenter
    }

    Behavior on color {
      ColorAnimation { duration: 250; easing.type: Easing.OutCubic }
    }

    text: mainWindow.title
    visible: root.titlebarHeight > 0
    font: Cpp_Misc_CommonFonts.customUiFont(1.07, true)

    color: (app.runtimeMode || root.dashboardMode)
           ? Cpp_ThemeManager.colors["text"]
           : Cpp_ThemeManager.colors["titlebar_text"]
  }

  //
  // Toolbar background
  //
  Rectangle {
    anchors.fill: parent
    gradient: Gradient {
      GradientStop {
        position: 0
        color: Cpp_ThemeManager.colors["toolbar_top"]

        Behavior on color {
          ColorAnimation { duration: 250; easing.type: Easing.OutCubic }
        }
      }

      GradientStop {
        position: 1
        color: Cpp_ThemeManager.colors["toolbar_bottom"]

        Behavior on color {
          ColorAnimation { duration: 250; easing.type: Easing.OutCubic }
        }
      }
    }

    anchors.topMargin: root.titlebarHeight
  }

  //
  // Theme material over the gradient; loads nothing for a colour-only theme
  //
  Widgets.MaterialSurface {
    surface: "toolbar"
    anchors.fill: parent
    anchors.topMargin: root.titlebarHeight
  }

  //
  // Toolbar border
  //
  Rectangle {
    anchors {
      left: parent.left
      right: parent.right
      bottom: parent.bottom
    }

    height: 1
    visible: !app.runtimeMode && opacity > 0
    opacity: root.showContent ? 1 : 0
    color: Cpp_ThemeManager.colors["toolbar_border"]

    Behavior on opacity {
      NumberAnimation {
        duration: 250
        easing.type: Easing.OutCubic
      }
    }
  }

  //
  // Drag main window with the toolbar
  //
  DragHandler {
    target: null
    onActiveChanged: {
      if (active)
        mainWindow.startSystemMove()
    }
  }

  //
  // Command toolbar (registry-driven ribbon)
  //
  Widgets.CommandToolbar {
    id: _commandToolbar

    visible: opacity > 0 && root.showContent && !root.workbenchActive
    enabled: root.showContent
    opacity: root.showContent ? 1 : 0

    Behavior on opacity {
      NumberAnimation {
        duration: 200
        easing.type: Easing.InOutQuad
      }
    }

    anchors {
      rightMargin: 4
      left: parent.left
      right: connectSection.left
      verticalCenter: parent.verticalCenter
      verticalCenterOffset: root.titlebarHeight / 2
    }

    height: 64 + 16

    model: _tbModel
    surface: "main-toolbar"
  }


  function runAppCmd(cmdId) {
    const entry = _tbModel.binding(cmdId)
    if (entry && entry.run)
      entry.run()
  }

  component WorkbenchBtn: Widgets.ToolbarButton {
    property string iconRef: ""
    property string tipText: ""
    toolbarButton: true
    horizontalLayout: false
    iconSize: 26
    icon.source: iconRef.length > 0 ? Cpp_Misc_IconRegistry.iconByIdOn("strip", iconRef, iconSize) : ""
    font: Cpp_Misc_CommonFonts.customUiFont(0.85, false)
    maxButtonWidth: 108
    implicitHeight: 64
    Layout.alignment: Qt.AlignVCenter
    ToolTip.text: tipText
    ToolTip.visible: tipText.length > 0 && _hoverHandler.hovered
    HoverHandler { id: _hoverHandler }
  }

  // Workbench icon toolbar using original Serial Studio ToolbarButton style & colors
  RowLayout {
    id: t1Bar
    visible: root.workbenchActive && root.showContent
    anchors.left: parent.left
    anchors.leftMargin: 8
    anchors.right: connectSection.left
    anchors.rightMargin: 8
    anchors.top: parent.top
    anchors.topMargin: root.titlebarHeight
    height: 72
    spacing: 4

    // Panel switchers in top bar: 参数表单 / AI 助手 / 设备档案
    WorkbenchBtn {
      text: qsTr("参数表单")
      iconRef: "commands/project-setup"
      tipText: qsTr("显示参数表单；再次点击收起左侧面板")
      checked: mainWindow.workbenchPanelOpen && mainWindow.workbenchView === 0
      onClicked: {
        if (mainWindow.workbenchPanelOpen && mainWindow.workbenchView === 0)
          mainWindow.workbenchPanelOpen = false
        else {
          mainWindow.workbenchView = 0
          mainWindow.workbenchPanelOpen = true
        }
      }
    }
    WorkbenchBtn {
      text: qsTr("AI 助手")
      iconRef: "commands/ai"
      tipText: qsTr("切换到 AI 助手面板；再次点击收起")
      checked: mainWindow.workbenchPanelOpen && mainWindow.workbenchView === 1
      onClicked: {
        if (mainWindow.workbenchPanelOpen && mainWindow.workbenchView === 1)
          mainWindow.workbenchPanelOpen = false
        else {
          mainWindow.workbenchView = 1
          mainWindow.workbenchPanelOpen = true
        }
      }
    }
    WorkbenchBtn {
      text: qsTr("设备档案")
      iconRef: "panes/details"
      tipText: qsTr("切换到设备档案库；再次点击收起")
      checked: mainWindow.workbenchPanelOpen && mainWindow.workbenchView === 2
      onClicked: {
        if (mainWindow.workbenchPanelOpen && mainWindow.workbenchView === 2)
          mainWindow.workbenchPanelOpen = false
        else {
          mainWindow.workbenchView = 2
          mainWindow.workbenchPanelOpen = true
        }
      }
    }

    Rectangle {
      width: 1
      Layout.preferredHeight: 36
      Layout.leftMargin: 4
      Layout.rightMargin: 4
      Layout.alignment: Qt.AlignVCenter
      color: Cpp_ThemeManager.colors["toolbar_border"]
      opacity: 0.6
    }

    // Right workbench view switchers: 调试台 / 数值表 / 实时曲线 (indices 0 / 1 / 2)
    WorkbenchBtn {
      text: qsTr("调试台")
      iconRef: "widgets/terminal"
      tipText: qsTr("右侧切换到调试台（报文收发、日志与串口调试工具）")
      checked: mainWindow.workbenchRightView === 0
      onClicked: mainWindow.workbenchRightView = 0
    }
    WorkbenchBtn {
      text: qsTr("数值表")
      iconRef: "widgets/datagrid"
      tipText: qsTr("右侧切换到数值表")
      checked: mainWindow.workbenchRightView === 1
      onClicked: mainWindow.workbenchRightView = 1
    }
    WorkbenchBtn {
      text: qsTr("实时曲线")
      iconRef: "widgets/plot"
      tipText: qsTr("右侧切换到实时曲线")
      checked: mainWindow.workbenchRightView === 2
      onClicked: mainWindow.workbenchRightView = 2
    }
    WorkbenchBtn {
      text: qsTr("大屏看板")
      iconRef: "editor/dashboard-widgets"
      tipText: qsTr("打开原有完整仪表盘（专家/组态模式）")
      onClicked: app.mainWindowShowDashboard()
    }

    Rectangle {
      width: 1
      Layout.preferredHeight: 36
      Layout.leftMargin: 4
      Layout.rightMargin: 4
      Layout.alignment: Qt.AlignVCenter
      color: Cpp_ThemeManager.colors["toolbar_border"]
      opacity: 0.6
    }

    // Direct action shortcuts (no menus duplicated with macOS top menu bar)
    WorkbenchBtn {
      text: qsTr("保存")
      iconRef: "editor/save"
      tipText: qsTr("保存当前配置为设备档案：%1").arg(Cpp_Acquisition.profileName)
      onClicked: Cpp_Acquisition.saveCurrentProfile("")
    }
    WorkbenchBtn {
      text: qsTr("打开项目")
      iconRef: "editor/open"
      tipText: qsTr("打开原项目文件")
      onClicked: root.runAppCmd("project.open")
    }
    WorkbenchBtn {
      text: qsTr("设置")
      iconRef: "console/settings"
      tipText: qsTr("偏好设置")
      onClicked: app.showSettingsDialog()
    }
    WorkbenchBtn {
      text: qsTr("帮助")
      iconRef: "commands/help"
      tipText: qsTr("打开帮助中心")
      onClicked: app.showHelpCenter()
    }

    // Non-macOS only extras menu (macOS already has these in the top system menu bar)
    WorkbenchBtn {
      visible: Qt.platform.os !== "osx"
      text: qsTr("更多 ▾")
      iconRef: "commands/tools"
      tipText: qsTr("更多应用工具")
      onClicked: moreMenu.open()
      Menu {
        id: moreMenu
        y: parent.height
        MenuItem { text: qsTr("宏"); onTriggered: root.runAppCmd("app.macros") }
        MenuItem { text: qsTr("扩展"); onTriggered: root.runAppCmd("app.extensions") }
        MenuItem { text: qsTr("远程仪表板"); onTriggered: root.runAppCmd("app.remoteAttach") }
        MenuItem { text: qsTr("命令面板"); onTriggered: root.runAppCmd("palette.open") }
        MenuItem { text: qsTr("问题中心"); onTriggered: root.runAppCmd("app.problems") }
        MenuItem { text: qsTr("示例…"); onTriggered: root.runAppCmd("app.examples") }
        MenuItem { text: qsTr("打开 CSV…"); onTriggered: root.runAppCmd("csv.open") }
        MenuItem { text: qsTr("打开 MDF4…"); onTriggered: root.runAppCmd("mdf4.open") }
        MenuItem { text: qsTr("项目编辑器"); onTriggered: root.runAppCmd("app.projectEditor") }
      }
    }

    Item { Layout.fillWidth: true }
  }

  //
  // Right-pinned section (Connect, or Activate while an official build has no license)
  //
  RowLayout {
    id: connectSection

    spacing: 4
    visible: opacity > 0
    opacity: root.showContent ? 1 : 0

    Behavior on opacity {
      NumberAnimation {
        duration: 200
        easing.type: Easing.InOutQuad
      }
    }

    anchors {
      rightMargin: 4
      right: parent.right
      verticalCenter: parent.verticalCenter
      verticalCenterOffset: root.titlebarHeight / 2
    }

    //
    // License activation, shown in place of Connect while an official build has no license
    // or running trial (spec 0128)
    //
    Widgets.ToolbarButton {
      readonly property var entry: _tbModel.binding("license.activate")

      text: qsTr("Activate")
      onClicked: entry.run()
      objectName: "license.activate"
      Layout.alignment: Qt.AlignVCenter
      ToolTip.text: qsTr("Manage license and activate Serial Studio Pro")
      visible: Cpp_CommercialBuild && !app.proVersion && !Cpp_IO_Manager.isConnected
      icon.source: Cpp_Misc_IconRegistry.iconByIdOn("strip", "commands/activate", 32)
    }

    //
    // Remote dashboard button (shown instead of Connect while a mirror view is attached)
    //
    Widgets.ToolbarButton {
      readonly property var entry: _tbModel.binding("app.remoteAttach")

      onClicked: entry.run()
      text: qsTr("Remote Dashboard")
      objectName: "app.remoteAttach"
      visible: Cpp_API_Mirror.attached
      Layout.alignment: Qt.AlignVCenter
      ToolTip.text: qsTr("Manage the remote dashboard connection")
      icon.source: Cpp_Misc_IconRegistry.iconByIdOn("strip", "commands/remote-attach", 32)
    }

    //
    // Connect/Disconnect button, wrapped so the tooltip still explains a disabled state
    //
    Item {
      id: _connectSlot

      readonly property var entry: _tbModel.binding("io.toggleConnection")

      Layout.alignment: Qt.AlignVCenter
      implicitWidth: _connectButton.implicitWidth
      implicitHeight: _connectButton.implicitHeight
      Layout.minimumWidth: _connectButton.implicitWidth
      Layout.maximumWidth: _connectButton.implicitWidth
      visible: !Cpp_API_Mirror.attached && entry !== null && entry.visible !== false

      HoverHandler {
        id: _connectHover

        enabled: !_connectButton.enabled
      }

      ToolTip {
        delay: 700
        text: _connectButton.ToolTip.text
        visible: _connectHover.hovered && text !== ""
      }

      Widgets.ToolbarButton {
        id: _connectButton

        clickSound: false
        objectName: "io.toggleConnection"
        readonly property var entry: _connectSlot.entry
        readonly property bool connecting: Cpp_IO_Manager.isConnecting

        anchors.fill: parent
        implicitWidth: metrics.width + 16
        font: Cpp_Misc_CommonFonts.boldUiFont
        checked: entry !== null && entry.checked === true
        ToolTip.text: entry !== null && entry.tooltip !== undefined ? entry.tooltip : ""
        text: connecting ? qsTr("Connecting…") : (checked ? qsTr("Disconnect") : qsTr("Connect"))
        icon.source: Cpp_Misc_IconRegistry.iconByIdOn("strip", checked ? "commands/connect"
                                                                : "commands/disconnect", 32)

        enabled: entry !== null && entry.enabled !== false

        onClicked: entry.run()

        TextMetrics {
          id: metrics

          text: " " + qsTr("Disconnect") + " "
          font: Cpp_Misc_CommonFonts.boldUiFont
        }
      }
    }

    Item {
      implicitWidth: 1
    }
  }
}
