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

#include "powdersearchdialog.h"

#include "burnfactors.h"
#include "buttonstyle.h"
#include "qualitydelegate.h"
#include "screenfit.h"
#include "searchfilter.h"
#include "simconfig.h"
#include "unitprefs.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardItemModel>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using csr::units::Quantity;
namespace ps = csr::powdersearch;

namespace
{

enum Column
{
    Powder,
    Charge,
    LoadRatio,
    Pressure,
    Velocity,
    Energy,
    Burnt,
    BarrelTime,
    BurnRate,
    Quality,
    LimitedBy,
    ColumnCount
};
constexpr int kValueRole = Qt::UserRole;
constexpr int kIdRole = Qt::UserRole + 1;  // of the Powder column: the record
constexpr double kHighestPressure_bar = 10000.0;

const csr::units::Unit &unitOf(Quantity q)
{
    return UnitPreferences::instance().unitFor(q);
}

QDoubleSpinBox *spin(Quantity q, double minBase, double maxBase)
{
    const csr::units::Unit &u = unitOf(q);
    auto *s = new QDoubleSpinBox;
    s->setDecimals(u.decimals);
    s->setSuffix(QStringLiteral(" ") + QString::fromUtf8(u.symbol));
    s->setRange(csr::units::toDisplay(minBase, u), csr::units::toDisplay(maxBase, u));
    return s;
}

QDoubleSpinBox *percentSpin(double max, double value)
{
    auto *s = new QDoubleSpinBox;
    s->setDecimals(0);
    s->setSuffix(QStringLiteral(" %"));
    s->setRange(0.0, max);
    s->setValue(value);
    return s;
}

QStandardItem *cell(const QString &text, const QVariant &value)
{
    auto *item = new QStandardItem(text);
    item->setData(value, kValueRole);
    if (value.typeId() == QMetaType::Double) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return item;
}

QStandardItem *cell(double value, Quantity q)
{
    return cell(csr::units::format(value, unitOf(q)), value);
}

QStandardItem *percentCell(double share)
{
    return cell(QLocale().toString(100.0 * share, 'f', 1), share);
}

}  // namespace

PowderSearchDialog::PowderSearchDialog(const csr::Database &db, const csr::LoadFile &load, const csr::SimResult &current,
                                       const csr::Calibration &cal, QWidget *parent)
    : QDialog(parent)
    , m_db(db)
    , m_load(load)
    , m_calibration(cal)
    , m_useVelocity(new QCheckBox(tr("Muzzle velocity:")))
    , m_velocity(spin(Quantity::Velocity, 1.0, 3000.0))
    , m_minRatio(percentSpin(120.0, 80.0))
    , m_maxRatio(percentSpin(120.0, 100.0))
    , m_minBurnt(percentSpin(100.0, 0.0))
    , m_similar(new QCheckBox(tr("Only powders with a similar burn rate:")))
    , m_similarRange(percentSpin(200.0, 20.0))
    , m_model(new QStandardItemModel(0, ColumnCount, this))
    , m_proxy(new SearchFilterProxy(this))
    , m_view(new QTableView)
    , m_progress(new QProgressBar)
    , m_state(new QLabel)
    , m_search(new QPushButton(tr("Search")))
    , m_use(new QPushButton(tr("Use in this load")))
{
    setWindowTitle(tr("Powder search"));
    resizeWithinScreen(this, QSettings().value(QStringLiteral("powdersearch/size"), QSize(1080, 680)).toSize());

    // never above the permitted pressure of the cartridge; the default is the pressure of the load as it is
    const csr::SimInput in = csr::SimInput::fromLoad(load);
    const double permitted = in.maxPressure_bar > 0.0 ? in.maxPressure_bar : kHighestPressure_bar;
    m_pressure = spin(Quantity::Pressure, 1.0, permitted);
    const bool simulated = current.status == csr::SimStatus::Ok;
    m_pressure->setValue(
        csr::units::toDisplay(simulated ? std::min(current.maxPressure_bar, permitted) : permitted, unitOf(Quantity::Pressure)));
    if (in.maxPressure_bar > 0.0)
        m_pressure->setToolTip(
            tr("At most the permitted pressure of the cartridge, %1 %2")
                .arg(csr::units::format(permitted, unitOf(Quantity::Pressure)), QString::fromUtf8(unitOf(Quantity::Pressure).symbol)));
    m_velocity->setValue(csr::units::toDisplay(simulated ? current.muzzleVelocity_ms : 800.0, unitOf(Quantity::Velocity)));
    m_velocity->setEnabled(false);
    m_useVelocity->setToolTip(tr("Lists the charge that gives this velocity; powders that cannot reach it are left out"));
    m_loadBrp = csr::burnFactors(in.vivacityBa, in.heatQex_kJkg, in.kappa, in.a0, in.z1, in.z2).Brp;
    m_similarRange->setPrefix(QStringLiteral("± "));
    m_similarRange->setEnabled(false);
    m_similar->setEnabled(m_loadBrp > 0.0);
    m_similar->setObjectName(QStringLiteral("similarBurnRate"));
    m_similar->setToolTip(tr("Compares the combined burn factor (Brp) with the one of the load's powder"));
    connect(m_useVelocity, &QCheckBox::toggled, m_velocity, &QWidget::setEnabled);
    connect(m_similar, &QCheckBox::toggled, m_similarRange, &QWidget::setEnabled);

    auto *grid = new QGridLayout;
    grid->addWidget(new QLabel(tr("Maximum pressure:")), 0, 0);
    grid->addWidget(m_pressure, 0, 1);
    grid->addWidget(m_useVelocity, 1, 0);
    grid->addWidget(m_velocity, 1, 1);
    grid->addWidget(new QLabel(tr("Load ratio from:")), 0, 2);
    grid->addWidget(m_minRatio, 0, 3);
    grid->addWidget(new QLabel(tr("to:")), 0, 4);
    grid->addWidget(m_maxRatio, 0, 5);
    grid->addWidget(new QLabel(tr("Burnt at the muzzle, at least:")), 1, 2);
    grid->addWidget(m_minBurnt, 1, 3);
    grid->addWidget(m_similar, 2, 0, 1, 2);
    grid->addWidget(m_similarRange, 2, 2);
    grid->addWidget(m_search, 2, 5);
    grid->setColumnStretch(6, 1);
    grid->setHorizontalSpacing(12);

    const auto withUnit = [](const QString &name, Quantity q)
    { return QStringLiteral("%1 [%2]").arg(name, QString::fromUtf8(unitOf(q).symbol)); };
    m_model->setHorizontalHeaderLabels({tr("Powder"), withUnit(tr("Charge"), Quantity::BulletMass), tr("Load ratio [%]"),
                                        withUnit(tr("Pressure"), Quantity::Pressure), withUnit(tr("Velocity"), Quantity::Velocity),
                                        withUnit(tr("Energy"), Quantity::Energy), tr("Burnt [%]"),
                                        withUnit(tr("Barrel time"), Quantity::Time), tr("Burn rate [%]"), tr("Quality"), tr("Limited by")});
    m_model->horizontalHeaderItem(BurnRate)->setToolTip(tr("Difference of the combined burn factor (Brp) from the load's powder"));
    m_model->horizontalHeaderItem(LimitedBy)->setToolTip(tr("Why the charge is not larger"));
    m_proxy->setSourceModel(m_model);
    m_proxy->setSortRole(kValueRole);
    m_proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_view->setModel(m_proxy);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setAlternatingRowColors(true);
    m_view->setSortingEnabled(true);
    m_view->sortByColumn(Velocity, Qt::DescendingOrder);
    m_view->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 8);
    m_view->verticalHeader()->hide();
    m_view->setItemDelegateForColumn(Quality, new QualityDelegate(m_view, kValueRole));
    m_view->horizontalHeader()->resizeSections(QHeaderView::ResizeToContents);
    m_view->setColumnWidth(Powder, 230);

    auto *note =
        new QLabel(tr("The charges are simulated, not tested loads, and the powder values of some powders are rough. Compare every "
                      "charge with published load data and start well below it. Powders marked with * have no values of their own "
                      "for the Physical Model and are less accurate."));
    note->setWordWrap(true);
    note->setForegroundRole(QPalette::PlaceholderText);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->addButton(m_use, QDialogButtonBox::AcceptRole);
    markPrimary(m_use);
    m_search->setDefault(true);
    m_use->setAutoDefault(false);

    auto *progressRow = new QHBoxLayout;
    progressRow->addWidget(m_progress, 1);
    progressRow->addWidget(m_state);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(m_view, 1);
    layout->addLayout(progressRow);
    layout->addWidget(note);
    layout->addWidget(buttons);

    connect(m_search, &QPushButton::clicked, this, [this] { m_running ? stop() : start(); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_view, &QTableView::doubleClicked, this, &QDialog::accept);
    connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged, this, &PowderSearchDialog::updateState);
    connect(this, &QDialog::finished, this, &PowderSearchDialog::stop);
    updateState();
}

PowderSearchDialog::~PowderSearchDialog()
{
    QSettings().setValue(QStringLiteral("powdersearch/size"), size());
}

ps::Target PowderSearchDialog::target() const
{
    return {.maxPressure_bar = csr::units::fromDisplay(m_pressure->value(), unitOf(Quantity::Pressure)),
            .velocity_ms = m_useVelocity->isChecked() ? csr::units::fromDisplay(m_velocity->value(), unitOf(Quantity::Velocity)) : 0.0,
            .minLoadRatio = m_minRatio->value() / 100.0,
            .maxLoadRatio = m_maxRatio->value() / 100.0,
            .minBurnt = m_minBurnt->value() / 100.0};
}

void PowderSearchDialog::setTarget(const ps::Target &t)
{
    m_pressure->setValue(csr::units::toDisplay(t.maxPressure_bar, unitOf(Quantity::Pressure)));
    m_useVelocity->setChecked(t.velocity_ms > 0.0);
    if (t.velocity_ms > 0.0) m_velocity->setValue(csr::units::toDisplay(t.velocity_ms, unitOf(Quantity::Velocity)));
    m_minRatio->setValue(100.0 * t.minLoadRatio);
    m_maxRatio->setValue(100.0 * t.maxLoadRatio);
    m_minBurnt->setValue(100.0 * t.minBurnt);
}

void PowderSearchDialog::start()
{
    m_model->removeRows(0, m_model->rowCount());
    m_target = target();
    m_candidates = ps::candidates(m_db, m_calibration.model == csr::SolverModel::Physical);
    if (m_similar->isChecked())
        std::erase_if(m_candidates, [this, range = m_similarRange->value() / 100.0](const ps::Candidate &c)
                      { return !(std::abs(c.Brp / m_loadBrp - 1.0) <= range); });
    m_next = 0;
    m_progress->setRange(0, std::max(1, static_cast<int>(m_candidates.size())));
    m_progress->setValue(0);
    m_running = true;
    updateState();
    QTimer::singleShot(0, this, &PowderSearchDialog::step);
}

void PowderSearchDialog::stop()
{
    if (!m_running) return;
    m_running = false;
    updateState();
}

void PowderSearchDialog::step()
{
    if (!m_running) return;
    if (m_next < m_candidates.size())
    {
        const ps::Candidate &c = m_candidates[m_next++];
        if (const auto record = m_db.record(csr::Table::Propellant, c.id))
            if (const auto match = ps::search(m_load, *record, m_target, m_calibration)) addResult(c, *match);
        m_progress->setValue(static_cast<int>(m_next));
    }
    if (m_next >= m_candidates.size()) m_running = false;
    else QTimer::singleShot(0, this, &PowderSearchDialog::step);
    updateState();
}

void PowderSearchDialog::addResult(const ps::Candidate &c, const ps::Match &m)
{
    const bool rough = m_calibration.model == csr::SolverModel::Physical && !m.physicalValues;
    QString name = QStringLiteral("%1 %2").arg(c.maker, c.name).trimmed();
    auto *powder = cell(rough ? name + QStringLiteral(" *") : name, name);
    powder->setData(c.id, kIdRole);
    if (!c.lot.isEmpty()) powder->setToolTip(tr("Lot %1").arg(c.lot));
    const double difference = m_loadBrp > 0.0 ? c.Brp / m_loadBrp - 1.0 : 0.0;
    const QString limit = m.limit == ps::Limit::Pressure   ? tr("Pressure")
                          : m.limit == ps::Limit::Velocity ? tr("Velocity")
                                                           : tr("Load ratio");
    const csr::SimResult &r = m.result;
    m_model->appendRow(
        {powder, cell(m.charge_g, Quantity::BulletMass), percentCell(r.loadRatio), cell(r.maxPressure_bar, Quantity::Pressure),
         cell(r.muzzleVelocity_ms, Quantity::Velocity), cell(r.muzzleEnergy_J, Quantity::Energy), percentCell(r.burntFraction),
         cell(r.muzzleTime_ms, Quantity::Time),
         cell((difference > 0.0 ? QStringLiteral("+") : QString()) + QLocale().toString(100.0 * difference, 'f', 0), difference),
         cell(c.quality > 0.0 ? QLocale().toString(c.quality, 'f', 2) : QStringLiteral("-"), c.quality), cell(limit, limit)});
}

void PowderSearchDialog::updateState()
{
    m_search->setText(m_running ? tr("Stop") : tr("Search"));
    m_use->setEnabled(choice().has_value());
    if (m_candidates.empty()) m_state->setText({});
    else m_state->setText(tr("%n powders meet the limits", nullptr, m_model->rowCount()));
}

int PowderSearchDialog::resultCount() const
{
    return m_proxy->rowCount();
}

void PowderSearchDialog::selectResult(int row)
{
    m_view->selectRow(row);
}

std::optional<PowderSearchDialog::Choice> PowderSearchDialog::choice() const
{
    const QModelIndexList rows = m_view->selectionModel()->selectedRows();
    if (rows.isEmpty()) return std::nullopt;
    const int row = rows.front().row();
    return Choice{.id = m_proxy->index(row, Powder).data(kIdRole).toInt(),
                  .charge_g = m_proxy->index(row, Charge).data(kValueRole).toDouble()};
}
