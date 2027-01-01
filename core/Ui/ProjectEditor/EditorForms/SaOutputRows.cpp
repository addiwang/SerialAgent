/*
 * SerialAgent — GPLv3-only output-widget form helpers (clean-room replacement).
 *
 * Copyright (C) 2026–2027 SerialAgent contributors
 *
 * This file is free software: you can redistribute it and/or modify it under the
 * terms of the GNU General Public License as published by the Free Software
 * Foundation, either version 3 of the License, or (at your option) any later version.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "ProjectEditor/EditorForms/SaOutputRows.h"

#include <QCoreApplication>
#include <QPair>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QStringList>
#include <QtGlobal>

#include "Core/DataModel/JoystickBinding.h"
#include "DataModel/ProjectModel.h"
#include "ProjectEditor/ProjectEditor.h"
#include "ProjectEditor/ProjectEditorItemIds.h"

using enum DataModel::ProjectEditor::CustomRoles;
using enum DataModel::ProjectEditor::EditorWidget;

namespace {

QString trSa(const char* text)
{
  return QCoreApplication::translate("SaOutputRows", text);
}

void appendItem(QStandardItemModel* model,
                int widgetKind,
                const QVariant& value,
                int parameter,
                const QString& label,
                const QVariant& extra = QVariant(),
                const QString& desc = QString())
{
  if (!model)
    return;

  auto* item = new QStandardItem();
  item->setEditable(true);
  item->setData(true, Active);
  item->setData(widgetKind, WidgetType);
  item->setData(value, EditableValue);
  item->setData(parameter, ParameterType);
  item->setData(label, ParameterName);
  if (extra.isValid())
    item->setData(extra, ComboBoxData);
  if (!desc.isEmpty())
    item->setData(desc, ParameterDescription);
  model->appendRow(item);
}

void appendSection(QStandardItemModel* model, const QString& title)
{
  if (!model)
    return;

  auto* hdr = new QStandardItem();
  hdr->setEditable(false);
  hdr->setData(true, Active);
  hdr->setData(SectionHeader, WidgetType);
  hdr->setData(title, PlaceholderValue);
  model->appendRow(hdr);
}

QVector<QPair<int, QString>> projectDatasets(const DataModel::ProjectModel& project)
{
  QVector<QPair<int, QString>> out;
  for (const auto& group : project.groups()) {
    for (const auto& ds : group.datasets) {
      const QString label = ds.title.isEmpty() ? QString::number(ds.uniqueId) : ds.title;
      out.append(qMakePair(ds.uniqueId, label + QStringLiteral(" (#") + QString::number(ds.uniqueId)
                                             + QStringLiteral(")")));
    }
  }
  return out;
}

QStringList datasetChoices(const DataModel::ProjectModel& project)
{
  QStringList labels{trSa("None")};
  for (const auto& entry : projectDatasets(project))
    labels.append(entry.second);
  return labels;
}

int pickerIndexForDataset(const DataModel::ProjectModel& project, int uniqueId)
{
  if (uniqueId < 0)
    return 0;
  const auto list = projectDatasets(project);
  for (int i = 0; i < list.size(); ++i) {
    if (list[i].first == uniqueId)
      return i + 1;
  }
  return 0;
}

int resolveDatasetIndex(const DataModel::ProjectModel& project, int index)
{
  const auto list = projectDatasets(project);
  if (index <= 0 || index > list.size())
    return -1;
  return list.at(index - 1).first;
}

}  // namespace

namespace DataModel {

void appendOutputValueRows(QStandardItemModel* model, const OutputWidget& widget)
{
  if (widget.type == OutputWidgetType::TextField)
    appendItem(model, ComboBox, static_cast<int>(widget.inputKind), kOutputWidget_InputKind,
               trSa("Input Kind"),
               QStringList{trSa("Text"), trSa("Number")});

  appendSection(model, trSa("Value Range"));
  appendItem(model, FloatField, widget.minValue, kOutputWidget_MinValue, trSa("Minimum"));
  appendItem(model, FloatField, widget.maxValue, kOutputWidget_MaxValue, trSa("Maximum"));
  appendItem(model, FloatField, widget.stepSize, kOutputWidget_StepSize, trSa("Step"));
  appendItem(model, FloatField, widget.initialValue, kOutputWidget_InitialValue, trSa("Initial Value"));
  appendItem(model, IntField, widget.decimals, kOutputWidget_Decimals, trSa("Decimals"));
  appendItem(model, TextField, widget.units, kOutputWidget_Units, trSa("Units"));

  if (widget.type == OutputWidgetType::TextField)
    appendItem(model, CheckBox, widget.quantize, kOutputWidget_Quantize, trSa("Quantize to Step"));
}

void appendOutputPresentationRows(QStandardItemModel* model, const OutputWidget& widget)
{
  appendItem(model, CheckBox, !widget.hideTitle, kOutputWidget_ShowTitle, trSa("Show Title"));

  if (widget.type == OutputWidgetType::Knob) {
    QStringList styles{trSa("Standard"), trSa("Selector")};
    const int styleIdx = widget.style == OutputWidgetStyle::Selector ? 1 : 0;
    appendItem(model, ComboBox, styleIdx, kOutputWidget_Style, trSa("Knob Style"), styles);
    appendItem(model, TextField, widget.positionLabels, kOutputWidget_PositionLabels,
               trSa("Position Labels"));
  }

  if (widget.type == OutputWidgetType::Knob)
    appendItem(model, CheckBox, widget.springReturn, kOutputWidget_SpringReturn,
               trSa("Spring Return"));
}

void applyOutputRangeField(int parameter, const QVariant& value, OutputWidget& widget)
{
  const double v = value.toDouble();
  switch (parameter) {
    case kOutputWidget_MinValue:
      widget.minValue = v;
      if (widget.minValue > widget.maxValue)
        qSwap(widget.minValue, widget.maxValue);
      break;
    case kOutputWidget_MaxValue:
      widget.maxValue = v;
      if (widget.minValue > widget.maxValue)
        qSwap(widget.minValue, widget.maxValue);
      break;
    case kOutputWidget_StepSize:
      widget.stepSize = qMax(0.0, v);
      break;
    case kOutputWidget_InitialValue:
      widget.initialValue = qBound(widget.minValue, v, widget.maxValue);
      break;
    default:
      break;
  }
}

void appendOutputJoystickRows(QStandardItemModel* model, const OutputWidget& widget)
{
  if (widget.type == OutputWidgetType::TextField)
    return;

  appendSection(model, trSa("Joystick Binding"));
  QStringList slotLabels;
  for (int i = 1; i <= kJoystickSlotChoices; ++i)
    slotLabels.append(trSa("Joystick ") + QString::number(i));

  appendItem(model, ComboBox, qBound(0, widget.joystick.slot, kJoystickSlotChoices - 1),
             kOutputWidget_JoystickSlot, trSa("Joystick"), slotLabels);
  appendItem(model, ComboBox, static_cast<int>(widget.joystick.layout), kOutputWidget_JoystickLayout,
             trSa("Layout"), QStringList{trSa("Device"), trSa("Standard")});
  appendItem(model, ComboBox, static_cast<int>(widget.joystick.input), kOutputWidget_JoystickInput,
             trSa("Input"), QStringList{trSa("None"), trSa("Axis"), trSa("Button"), trSa("Hat")});

  if (widget.joystick.input == JoystickInput::Axis) {
    appendItem(model, IntField, widget.joystick.index, kOutputWidget_JoystickIndex, trSa("Axis Index"));
    appendItem(model, ComboBox, static_cast<int>(widget.joystick.mode), kOutputWidget_JoystickMode,
               trSa("Axis Mode"), QStringList{trSa("Position"), trSa("Rate")});
    appendItem(model, FloatField, widget.joystick.deadzone, kOutputWidget_JoystickDeadzone,
               trSa("Deadzone"));
    appendItem(model, CheckBox, widget.joystick.invert, kOutputWidget_JoystickInvert, trSa("Invert"));
  }

  if (widget.joystick.input == JoystickInput::Button || widget.joystick.input == JoystickInput::Hat)
    appendItem(model, CheckBox, widget.joystick.hold, kOutputWidget_JoystickHold, trSa("Hold"));
}

QStringList joystickStandardTitles(JoystickInput input)
{
  switch (input) {
    case JoystickInput::Axis:
      return QStringList{trSa("Left Stick X"), trSa("Left Stick Y"), trSa("Right Stick X"),
                         trSa("Right Stick Y"), trSa("Left Trigger"), trSa("Right Trigger")};
    case JoystickInput::Button: {
      QStringList list;
      for (int i = 1; i <= kJoystickStandardButtons; ++i)
        list.append(trSa("Button ") + QString::number(i));
      return list;
    }
    case JoystickInput::Hat:
      return QStringList{trSa("Up"), trSa("Right"), trSa("Down"), trSa("Left")};
    case JoystickInput::None:
      break;
  }
  return QStringList();
}

bool isOutputJoystickField(int parameter)
{
  return parameter >= kOutputWidget_JoystickSlot && parameter <= kOutputWidget_JoystickHold;
}

bool outputJoystickFieldReshapesForm(int parameter)
{
  return parameter == kOutputWidget_JoystickInput
         || parameter == kOutputWidget_JoystickLayout
         || parameter == kOutputWidget_JoystickMode;
}

void applyOutputJoystickField(int parameter, const QVariant& value, OutputWidget& widget)
{
  auto& b = widget.joystick;
  switch (parameter) {
    case kOutputWidget_JoystickSlot:
      b.slot = qBound(0, value.toInt(), kMaxJoystickSlot);
      break;
    case kOutputWidget_JoystickLayout:
      b.layout = static_cast<JoystickLayout>(
        qBound(0, value.toInt(), static_cast<int>(JoystickLayout::Standard)));
      break;
    case kOutputWidget_JoystickInput:
      b.input = static_cast<JoystickInput>(
        qBound(0, value.toInt(), static_cast<int>(JoystickInput::Hat)));
      break;
    case kOutputWidget_JoystickIndex:
      b.index = qBound(0, value.toInt(), kMaxJoystickInputIndex);
      break;
    case kOutputWidget_JoystickMode:
      b.mode = static_cast<JoystickAxisMode>(
        qBound(0, value.toInt(), static_cast<int>(JoystickAxisMode::Rate)));
      break;
    case kOutputWidget_JoystickRest:
      b.rest = static_cast<JoystickAxisRest>(
        qBound(0, value.toInt(), static_cast<int>(JoystickAxisRest::End)));
      break;
    case kOutputWidget_JoystickInvert:
      b.invert = value.toBool();
      break;
    case kOutputWidget_JoystickDeadzone:
      b.deadzone = qBound(0.0, value.toDouble(), kMaxJoystickDeadzone);
      break;
    case kOutputWidget_JoystickSpeed:
      b.speed = qBound(0.0, value.toDouble(), kMaxJoystickSpeed);
      break;
    case kOutputWidget_JoystickHold:
      b.hold = value.toBool();
      break;
    default:
      return;
  }
  normalize(b);
}

void appendOutputStateRows(QStandardItemModel* model,
                           const OutputWidget& widget,
                           const ProjectModel& project)
{
  appendSection(model, trSa("State Feedback"));
  appendItem(model, ComboBox, static_cast<int>(widget.stateSource), kOutputWidget_StateSource,
             trSa("State Source"),
             QStringList{trSa("None"), trSa("Dataset"), trSa("Table")});
  appendItem(model, ComboBox, pickerIndexForDataset(project, widget.stateDatasetId),
             kOutputWidget_StateTarget, trSa("State Dataset"), datasetChoices(project));
  appendItem(model, TextField, widget.stateOnValue, kOutputWidget_StateOnValue, trSa("On Value"));
  appendItem(model, IntField, widget.stateConfirmMs, kOutputWidget_StateConfirmMs,
             trSa("Confirm Timeout (ms)"));

  appendItem(model, ComboBox, pickerIndexForDataset(project, widget.replyTokenDatasetId),
             kOutputWidget_ReplyToken, trSa("Reply Token Dataset"), datasetChoices(project));
  appendItem(model, ComboBox, pickerIndexForDataset(project, widget.replyCodeDatasetId),
             kOutputWidget_ReplyCode, trSa("Reply Code Dataset"), datasetChoices(project));
  appendItem(model, ComboBox, pickerIndexForDataset(project, widget.replyMessageDatasetId),
             kOutputWidget_ReplyMessage, trSa("Reply Message Dataset"), datasetChoices(project));
}

void applyOutputStateTarget(OutputWidget& widget, const ProjectModel& project, int index)
{
  widget.stateDatasetId = resolveDatasetIndex(project, index);
}

OutputReplyRole outputReplyRole(int parameter)
{
  if (parameter == kOutputWidget_ReplyToken)
    return OutputReplyRole::Token;
  if (parameter == kOutputWidget_ReplyCode)
    return OutputReplyRole::Code;
  return OutputReplyRole::Message;
}

void applyOutputReplyTarget(OutputWidget& widget,
                            const ProjectModel& project,
                            OutputReplyRole role,
                            int index)
{
  const int id = resolveDatasetIndex(project, index);
  switch (role) {
    case OutputReplyRole::Token:
      widget.replyTokenDatasetId = id;
      break;
    case OutputReplyRole::Code:
      widget.replyCodeDatasetId = id;
      break;
    case OutputReplyRole::Message:
      widget.replyMessageDatasetId = id;
      break;
  }
}

}  // namespace DataModel
