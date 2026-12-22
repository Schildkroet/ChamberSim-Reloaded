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

#include "powdersearch.h"

#include "burnfactors.h"
#include "loadbuilder.h"
#include "numeric.h"
#include "simconfig.h"

#include <QSqlQuery>

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

using namespace Qt::StringLiterals;

namespace csr::powdersearch
{

namespace
{

constexpr double kChargeStep_g = 0.01 * kGrainToGram;
constexpr int kFullSteps = 2000;

// The limit a result exceeds. A bullet that stays in the barrel is far below all of them.
std::optional<Limit> exceeded(const SimResult &r, const Target &t)
{
    if (r.status == SimStatus::ChargeTooHigh) return Limit::LoadRatio;
    if (r.status != SimStatus::Ok) return std::nullopt;
    if (t.velocity_ms > 0.0 && r.muzzleVelocity_ms > t.velocity_ms) return Limit::Velocity;
    if (r.maxPressure_bar > t.maxPressure_bar) return Limit::Pressure;
    return std::nullopt;
}

}  // namespace

std::optional<Match> search(const LoadFile &load, const QVariantMap &propellant, const Target &target, const Calibration &cal)
{
    LoadFile lf = load;
    applyPropellant(lf, propellant);
    SimInput in = SimInput::fromLoad(lf);
    if (in.shotshell || !(target.maxPressure_bar > 0.0) || !(target.maxLoadRatio > 0.0)) return std::nullopt;

    const double full_g = in.bulkDensity_kgm3 * 1e-3 * freeCaseVolume_cm3(in, cal);  // the charge that fills the case
    if (!std::isfinite(full_g) || full_g <= 0.0) return std::nullopt;
    const auto run = [&](double charge_g, int steps)
    {
        in.charge_g = charge_g;
        return simulate(in, cal, steps);
    };

    // the Physical Model chooses its own steps, the number is only the output grid; the Original's result depends on it
    const int searchSteps = cal.model == SolverModel::Physical ? 200 : kFullSteps;

    // pressure and velocity rise with the charge: bisection between "nothing" and the fullest case allowed
    double low = 0.0, high = target.maxLoadRatio * full_g;
    Limit limit = Limit::LoadRatio;
    const SimResult fullest = run(high, searchSteps);
    if (fullest.status == SimStatus::InvalidInput) return std::nullopt;
    if (const auto over = exceeded(fullest, target))
    {
        limit = *over;
        while (high - low > 0.25 * kChargeStep_g)
        {
            const double mid = 0.5 * (low + high);
            if (const auto l = exceeded(run(mid, searchSteps), target))
            {
                high = mid;
                limit = *l;
            }
            else low = mid;
        }
    }
    else low = high;
    if (target.velocity_ms > 0.0 && limit != Limit::Velocity) return std::nullopt;  // does not reach it

    // rounded down; the full output grid can put the result a trace above the limit
    auto n = static_cast<long>(std::floor(low / kChargeStep_g + 1e-9));
    for (int tries = 0; tries < 20 && n > 0; ++tries, --n)
    {
        SimResult r = run(static_cast<double>(n) * kChargeStep_g, kFullSteps);
        if (exceeded(r, target)) continue;
        if (r.status != SimStatus::Ok || r.loadRatio < target.minLoadRatio || r.burntFraction < target.minBurnt) return std::nullopt;
        return Match{.charge_g = in.charge_g, .limit = limit, .result = std::move(r), .physicalValues = in.physicalBurn.has_value()};
    }
    return std::nullopt;
}

std::vector<Candidate> candidates(const Database &db, bool physical)
{
    struct Best
    {
        std::tuple<bool, QString, int> rank;  // the project's or own (Physical Model), lot, id
        Candidate candidate;
    };
    std::map<QString, Best> best;
    QSqlQuery q(db.handle());
    if (!q.exec(
            u"SELECT id, mname, pname, lotid, Qlty, Ba, Qex, k, a0, z1, z2 FROM propellant WHERE geloescht = 0 AND Ba > 0 AND Qex > 0"_s))
        return {};
    while (q.next())
    {
        const auto value = [&q](int i) { return q.value(i).toDouble(); };
        Candidate c{.id = q.value(0).toInt(),
                    .maker = q.value(1).toString().trimmed(),
                    .name = q.value(2).toString().trimmed(),
                    .lot = q.value(3).toString(),
                    .quality = value(4),
                    .Brp = burnFactors(value(5), value(6), value(7), value(8), value(9), value(10)).Brp};
        // spaces do not count: the original writes "RS 40", the project data "RS40"
        QString key = c.maker.toLower() + u'\n' + c.name.toLower();
        key.remove(u' ');
        std::tuple rank{physical && c.id >= Database::kProjectIdBase, c.lot, c.id};
        const auto it = best.find(key);
        if (it == best.end()) best.emplace(key, Best{std::move(rank), std::move(c)});
        else if (rank > it->second.rank) it->second = {std::move(rank), std::move(c)};
    }
    std::vector<Candidate> out;
    out.reserve(best.size());
    for (auto &[key, b] : best) out.push_back(std::move(b.candidate));
    return out;
}

}  // namespace csr::powdersearch
