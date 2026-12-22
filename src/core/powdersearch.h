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

#include "database.h"
#include "loadfile.h"
#include "solver.h"

#include <QString>
#include <QVariantMap>

#include <optional>
#include <vector>

// The powder search: for each propellant, the largest charge that keeps a load within the given limits, and its result.
namespace csr::powdersearch
{

struct Target
{
    double maxPressure_bar{};
    double velocity_ms{};      // the charge must reach it, no more; 0: as fast as the other limits allow
    double minLoadRatio{0.8};  // charge / (bulk density x free case volume)
    double maxLoadRatio{1.0};
    double minBurnt{};  // burnt fraction at the muzzle
};

// What keeps the charge from being larger.
enum class Limit
{
    Pressure,
    Velocity,
    LoadRatio
};

struct Match
{
    double charge_g{};
    Limit limit{Limit::Pressure};
    SimResult result;
    bool physicalValues{};  // the powder has burn values of its own for the Physical Model
};

// The load with the powder `propellant` (a database record) and the largest charge within the target; nullopt when no charge meets all of it,
// for a shotshell and for a record without burn values. The charge is a multiple of 0.01 grain, rounded down.
[[nodiscard]] std::optional<Match> search(const LoadFile &load, const QVariantMap &propellant, const Target &target,
                                          const Calibration &cal = activeCalibration());

struct Candidate
{
    int id{};
    QString maker, name, lot;
    double quality{};  // 0: unknown
    double Brp{};      // burn factor (burnfactors.h)
};

// The propellants of the database that can be simulated, one per powder: the newest lot; with `physical` the project's and the user's records
// before the original's (whose burn values the Physical Model has to scale).
[[nodiscard]] std::vector<Candidate> candidates(const Database &db, bool physical);

}  // namespace csr::powdersearch
