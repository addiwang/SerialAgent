// SerialAgent — Device profiles library tab (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Dialogs

import "../../Widgets" as Widgets

ColumnLayout {
  id: root
  spacing: 8

  property string notice: ""

  FileDialog {
    id: saveProjectDialog
    fileMode: FileDialog.SaveFile
    defaultSuffix: "ssproj.json"
    nameFilters: ["Serial Studio Project (*.json *.ssproj.json)", "JSON (*.json)"]
    onAccepted: {
      const ok = Cpp_Acquisition.exportProject(selectedFile.toString(), undefined)
      root.notice = ok ? qsTr("已导出兼容项目文件到：") + selectedFile : qsTr("导出项目文件失败")
    }
  }

  Label {
    Layout.fillWidth: true
    text: qsTr("设备档案库（单设备连接 + 协议 + 点位模板）")
    font: Cpp_Misc_CommonFonts.customUiFont(1.05, true)
    wrapMode: Label.WrapAtWordBoundaryOrAnywhere
  }

  RowLayout {
    spacing: 6
    Layout.fillWidth: true
    TextField {
      id: saveNameInput
      Layout.fillWidth: true
      placeholderText: qsTr("档案名称（如 车间1#温湿度计）")
    }
    Widgets.PushButton {
      text: qsTr("保存")
      onClicked: {
        const ok = Cpp_Acquisition.saveCurrentProfile(saveNameInput.text)
        root.notice = ok ? qsTr("当前配置已保存为设备档案") : qsTr("保存失败：请填写档案名称或检查写入权限")
        if (ok)
          saveNameInput.text = ""
      }
    }
  }

  RowLayout {
    spacing: 6
    Layout.fillWidth: true
    Widgets.PushButton {
      Layout.fillWidth: true
      text: qsTr("导出兼容项目文件 JSON…")
      onClicked: saveProjectDialog.open()
    }
    Widgets.PushButton {
      text: qsTr("刷新")
      onClicked: Cpp_Acquisition.refreshProfiles()
    }
  }

  Label {
    Layout.fillWidth: true
    text: root.notice
    visible: root.notice.length > 0
    font.pixelSize: 11
    wrapMode: Label.WrapAtWordBoundaryOrAnywhere
  }

  ListView {
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    spacing: 6
    model: Cpp_Acquisition.profiles

    delegate: Rectangle {
      width: parent ? parent.width : 0
      implicitHeight: rowCol.implicitHeight + 14
      radius: 6
      color: Cpp_ThemeManager.colors["groupbox_background"]
      border.color: Cpp_ThemeManager.colors["groupbox_border"]

      ColumnLayout {
        id: rowCol
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        Label {
          Layout.fillWidth: true
          text: modelData.name
          font.bold: true
          wrapMode: Label.WrapAtWordBoundaryOrAnywhere
        }

        RowLayout {
          spacing: 8
          Widgets.PushButton {
            text: qsTr("加载到向导")
            onClicked: {
              if (Cpp_Acquisition.loadProfileById(modelData.id))
                root.notice = qsTr("已加载档案：%1").arg(modelData.name)
            }
          }
          Widgets.PushButton {
            visible: !modelData.builtin
            text: qsTr("删除")
            onClicked: Cpp_Acquisition.deleteProfileById(modelData.id)
          }
          Item { Layout.fillWidth: true }
        }
      }
    }
  }
}
