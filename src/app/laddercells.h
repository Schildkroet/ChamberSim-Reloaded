/*
 * This file is part of ChamberSim Reloaded.
 *
 * Copyright (C) 2026 Schildkroet
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "solver.h"
#include "theme.h"
#include "unitprefs.h"

#include <QColor>
#include <QCoreApplication>
#include <QString>
#include <QTableWidgetItem>

// Cells of the ladder tables (Charge tab and results), the same text and colors in both.

// Why a ladder step has no results.
inline QString ladderFailureText(csr::SimStatus status)
{
    switch (status)
    {
    case csr::SimStatus::ChargeTooHigh: return QCoreApplication::translate("LadderTable", "charge too high");
    case csr::SimStatus::BulletStuck: return QCoreApplication::translate("LadderTable", "bullet stuck");
    default: return QCoreApplication::translate("LadderTable", "invalid input");
    }
}

// White on red with a warning sign when the pressure is above the permitted one (0: not known).
inline void markOverpressure(QTableWidgetItem *item, double pressure_bar, double permitted_bar)
{
    if (permitted_bar <= 0.0 || pressure_bar <= permitted_bar) return;
    const csr::units::Unit &u = UnitPreferences::instance().unitFor(csr::units::Quantity::Pressure);
    item->setForeground(Qt::white);
    item->setBackground(QColor(theme::kOverpressureFill));
    item->setText(QStringLiteral("⚠ ") + item->text());
    item->setToolTip(QCoreApplication::translate("LadderTable", "Above the permitted maximum pressure %1")
                         .arg(csr::units::format(permitted_bar, u) + QLatin1Char(' ') + QString::fromUtf8(u.symbol)));
}
