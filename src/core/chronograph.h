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

#include "measurement.h"

#include <QByteArray>
#include <QString>

#include <optional>
#include <vector>

namespace csr
{

enum class ChronographFormat
{
    Unknown,
    MagnetoSpeed,
    Labradar,
    GarminXero,
    Athlon,
    Caldwell,
    ProChrono,
    FxChronograph,
    PressureTrace,
    GRTrace
};

// One series of a chronograph or pressure file: the shots in order (missed shots are left out) with what the file knows of them: velocity,
// peak pressure, remark, left out by the shooter (ignored).
struct ChronographSeries
{
    QString name;
    std::vector<Shot> shots;
    std::optional<double> charge_g{};  // only a GRTrace file knows the powder charge

    [[nodiscard]] std::vector<double> velocities_ms() const;
};

struct ChronographFile
{
    ChronographFormat format{ChronographFormat::Unknown};
    std::vector<ChronographSeries> series;
    bool unitUnknown{false};  // the file does not name the velocity unit: read as ft/s, see velocitiesAreMetric()
};

// For a file with `unitUnknown`: its velocities are m/s, not ft/s.
void velocitiesAreMetric(ChronographFile &file);

[[nodiscard]] QString formatName(ChronographFormat f);

// Reads a chronograph export. Recognised: the Garmin Xero C1 Pro's FIT shot session file (binary; chrono shot data messages), the
// CSV the Garmin Xero app exports ("#,SPEED (MPS),..." table) and its Excel workbook (.xlsx, one sheet = one session = one series), MagnetoSpeed CSV ("Series, n, Shots:, count" blocks with one
// "series, shot, speed, unit" line per shot; one file can hold several series) and the Labradar "Report.csv"
// ("Series No", "Units velocity" and a "Shot ID;V0;..." table, V0 = muzzle velocity). Also (layouts as documented by the readers of
// GRTMultiPlatform, XquiziT Arms): Athlon Rangecraft workbooks, Caldwell, ProChrono and FX Connect CSV files, and the pressure files of
// PressureTrace II (*.ptc) and GRTrace (*.grtrace), of which velocity and peak pressure are read, not the pressure curves.
// nullopt with `error` set if the data is none of them or has no shots.
[[nodiscard]] std::optional<ChronographFile> readChronograph(const QByteArray &data, QString *error = nullptr);

}  // namespace csr
