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

#include "powdersearch.h"

#include <QDialog>

#include <optional>
#include <vector>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QStandardItemModel;
class QTableView;
class SearchFilterProxy;

// Tools > Powder search: simulates the load with every propellant of the database and lists the largest charge of each that stays within the
// limits entered. One powder per pass of the event loop, so the window stays usable and the search can be stopped.
class PowderSearchDialog : public QDialog
{
    Q_OBJECT
public:
    // `current`: the result shown for the load, its pressure is the default limit.
    PowderSearchDialog(const csr::Database &db, const csr::LoadFile &load, const csr::SimResult &current, const csr::Calibration &cal,
                       QWidget *parent = nullptr);
    ~PowderSearchDialog() override;

    [[nodiscard]] csr::powdersearch::Target target() const;
    void setTarget(const csr::powdersearch::Target &target);
    void start();
    void stop();
    [[nodiscard]] bool isRunning() const noexcept { return m_running; }
    [[nodiscard]] int resultCount() const;
    void selectResult(int row);  // row as shown

    struct Choice
    {
        int id{};
        double charge_g{};
    };
    // The selected result ("Use in this load").
    [[nodiscard]] std::optional<Choice> choice() const;

private:
    void step();
    void addResult(const csr::powdersearch::Candidate &c, const csr::powdersearch::Match &m);
    void updateState();

    const csr::Database &m_db;
    const csr::LoadFile m_load;
    const csr::Calibration m_calibration;
    double m_loadBrp{};
    std::vector<csr::powdersearch::Candidate> m_candidates;
    csr::powdersearch::Target m_target;  // of the running search
    std::size_t m_next{};
    bool m_running{false};

    QDoubleSpinBox *m_pressure;
    QCheckBox *m_useVelocity;
    QDoubleSpinBox *m_velocity;
    QDoubleSpinBox *m_minRatio;
    QDoubleSpinBox *m_maxRatio;
    QDoubleSpinBox *m_minBurnt;
    QCheckBox *m_similar;
    QDoubleSpinBox *m_similarRange;
    QStandardItemModel *m_model;
    SearchFilterProxy *m_proxy;
    QTableView *m_view;
    QProgressBar *m_progress;
    QLabel *m_state;
    QPushButton *m_search;
    QPushButton *m_use;
};
