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

#pragma once

#include <QVariant>
#include <QStringList>

#include "Core/DataModel/Frame.h"

class QStandardItemModel;

namespace DataModel {

class ProjectModel;

inline constexpr int kJoystickSlotChoices = 4;

enum class OutputReplyRole : quint8 {
  Token   = 0,
  Code    = 1,
  Message = 2,
};

void appendOutputValueRows(QStandardItemModel* model, const OutputWidget& widget);
void appendOutputPresentationRows(QStandardItemModel* model, const OutputWidget& widget);
void applyOutputRangeField(int parameter, const QVariant& value, OutputWidget& widget);

void appendOutputJoystickRows(QStandardItemModel* model, const OutputWidget& widget);
[[nodiscard]] QStringList joystickStandardTitles(JoystickInput input);
[[nodiscard]] bool isOutputJoystickField(int parameter);
[[nodiscard]] bool outputJoystickFieldReshapesForm(int parameter);
void applyOutputJoystickField(int parameter, const QVariant& value, OutputWidget& widget);

void appendOutputStateRows(QStandardItemModel* model,
                           const OutputWidget& widget,
                           const ProjectModel& project);
void applyOutputStateTarget(OutputWidget& widget, const ProjectModel& project, int index);
[[nodiscard]] OutputReplyRole outputReplyRole(int parameter);
void applyOutputReplyTarget(OutputWidget& widget,
                            const ProjectModel& project,
                            OutputReplyRole role,
                            int index);

}  // namespace DataModel
