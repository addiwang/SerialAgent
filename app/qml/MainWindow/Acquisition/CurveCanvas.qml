// SerialAgent — Real-time curve canvas (GPL-3.0-or-later)
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls

Canvas {
  id: root

  property var values: []
  property string titleText: ""

  onValuesChanged: requestPaint()
  onWidthChanged: requestPaint()
  onHeightChanged: requestPaint()
  onTitleTextChanged: requestPaint()

  onPaint: {
    const ctx = getContext("2d")
    ctx.clearRect(0, 0, width, height)
    ctx.fillStyle = Cpp_ThemeManager.colors["base"]
    ctx.fillRect(0, 0, width, height)
    ctx.strokeStyle = Cpp_ThemeManager.colors["groupbox_border"]
    ctx.lineWidth = 1
    ctx.strokeRect(0.5, 0.5, width - 1, height - 1)

    const padL = 58, padR = 18, padT = 28, padB = 28
    const w = width - padL - padR
    const h = height - padT - padB
    if (w <= 10 || h <= 10)
      return

    const arr = root.values
    let minV = Infinity, maxV = -Infinity
    if (arr && arr.length > 0) {
      for (let i = 0; i < arr.length; ++i) {
        const v = Number(arr[i])
        if (minV > v) minV = v
        if (maxV < v) maxV = v
      }
    }
    if (!isFinite(minV)) { minV = 0; maxV = 100 }
    if (Math.abs(maxV - minV) < 1e-9) { minV -= 1; maxV += 1 }
    const margin = (maxV - minV) * 0.12
    minV -= margin
    maxV += margin

    ctx.strokeStyle = Cpp_ThemeManager.colors["groupbox_border"]
    ctx.lineWidth = 1
    ctx.font = "11px sans-serif"
    ctx.fillStyle = Cpp_ThemeManager.colors["text"]

    for (let g = 0; g <= 4; ++g) {
      const y = padT + (h * g / 4)
      ctx.beginPath()
      ctx.moveTo(padL, y)
      ctx.lineTo(width - padR, y)
      ctx.stroke()
      const v = maxV - (maxV - minV) * g / 4
      ctx.fillText(v.toFixed(1), 6, y + 4)
    }

    ctx.fillStyle = Cpp_ThemeManager.colors["text"]
    ctx.font = "bold 13px sans-serif"
    if (root.titleText)
      ctx.fillText(root.titleText, padL, 18)

    if (!arr || arr.length === 0) {
      ctx.font = "12px sans-serif"
      ctx.fillText("开始采集后此处显示实时曲线（保留最近 300 个采样点）", padL + 20, padT + h / 2)
      return
    }

    ctx.strokeStyle = "#2bbbad"
    ctx.lineWidth = 2
    ctx.beginPath()
    const n = arr.length
    for (let i = 0; i < n; ++i) {
      const x = padL + (n > 1 ? (w * i / (n - 1)) : w / 2)
      const y = padT + h - h * (Number(arr[i]) - minV) / (maxV - minV)
      if (i === 0) ctx.moveTo(x, y)
      else ctx.lineTo(x, y)
    }
    ctx.stroke()

    const last = Number(arr[n - 1])
    ctx.fillStyle = "#2bbbad"
    ctx.font = "bold 13px sans-serif"
    ctx.fillText(last.toFixed(2), width - padR - 64, 18)
  }
}
