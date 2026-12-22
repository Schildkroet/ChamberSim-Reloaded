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

#include "settingsdialog.h"
#include "solverprefs.h"

#include "appfont.h"
#include "session.h"
#include "database.h"
#include "dialogframe.h"
#include "titlebar.h"
#include "unitprefs.h"
#include "units.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
    , m_fontSize(new QSpinBox)
    , m_titleBar(new QCheckBox)
    , m_originalTitleBar(TitleBar::stored())
    , m_rounded(new QCheckBox)
    , m_originalRounded(DialogFrame::roundedStored())
    , m_reopen(new QCheckBox(tr("Open the loads of the last session at start")))
    , m_originalReopen(session::reopen())
    , m_unitSystem(new QComboBox)
    , m_calibration(new QComboBox)
    , m_calibrationInfo(new QLabel)
    , m_forceModelForGrtFiles(new QCheckBox(tr("Force the selected model for GRT files (*.grtload)")))
    , m_originalProfile(SolverPreferences::instance().profile())
    , m_originalForceModel(SolverPreferences::instance().forceModelForGrtFiles())
    , m_logLevel(new QComboBox)
    , m_logConsole(new QCheckBox(tr("Write to the console (stderr)")))
    , m_logFile(new QCheckBox(tr("Write to the log file")))
    , m_originalLog(csr::log::config())
    , m_database(new QLineEdit)
    , m_databaseInfo(new QLabel)
    , m_originalSize(appfont::storedSize())
    , m_originalSystem(static_cast<int>(UnitPreferences::instance().system()))
{
    setWindowTitle(tr("Settings"));
    m_fontSize->setRange(appfont::kMinSize, appfont::kMaxSize);
    m_fontSize->setSuffix(tr(" pt"));
    m_fontSize->setValue(m_originalSize);

    // Two groups with the same grid: label | control | reset button, so the fields line up.
    const auto makeForm = [](QGroupBox *box)
    {
        auto *grid = new QGridLayout(box);
        grid->setColumnStretch(1, 1);
        grid->setHorizontalSpacing(12);
        grid->setVerticalSpacing(8);
        return grid;
    };

    auto *appearance = new QGroupBox(tr("Appearance"));
    auto *appearanceGrid = makeForm(appearance);
    auto *fontLabel = new QLabel(tr("Font size:"));
    fontLabel->setBuddy(m_fontSize);
    auto *reset = new QPushButton(tr("Default (%1 pt)").arg(appfont::systemSize()));
    connect(reset, &QPushButton::clicked, this, [this] { m_fontSize->setValue(appfont::systemSize()); });
    appearanceGrid->addWidget(fontLabel, 0, 0);
    appearanceGrid->addWidget(m_fontSize, 0, 1);
    appearanceGrid->addWidget(reset, 0, 2);
    m_titleBar->setChecked(m_originalTitleBar);
    auto *titleBarLabel = new QLabel(tr("Custom Title Bar:"));
    titleBarLabel->setBuddy(m_titleBar);
    appearanceGrid->addWidget(titleBarLabel, 1, 0);
    appearanceGrid->addWidget(m_titleBar, 1, 1, 1, 2);
    // rounded corners of the dialogs (they have their own frame with the custom title bar); square without a compositing window manager
    m_rounded->setObjectName(QStringLiteral("roundedDialogs"));
    m_rounded->setChecked(m_originalRounded);
    m_rounded->setToolTip(DialogFrame::roundedCornersPossible()
                              ? tr("Dialogs have rounded corners (with the custom title bar). Applies to dialogs opened afterwards.")
                              : tr("Rounded corners need a compositing window manager, which is not running: the corners stay square."));
    m_rounded->setEnabled(DialogFrame::roundedCornersPossible());
    auto *roundedLabel = new QLabel(tr("Rounded Dialog Corners:"));
    roundedLabel->setBuddy(m_rounded);
    appearanceGrid->addWidget(roundedLabel, 2, 0);
    appearanceGrid->addWidget(m_rounded, 2, 1, 1, 2);

    // start-up: the loads that were open when the program was closed
    m_reopen->setObjectName(QStringLiteral("reopenLastLoads"));
    m_reopen->setChecked(m_originalReopen);
    m_reopen->setToolTip(tr("The files of the open loads are remembered when the program is closed and opened again at the next start "
                            "(not when load files are given on the command line)"));
    auto *startup = new QGroupBox(tr("Start-up"));
    auto *startupGrid = makeForm(startup);
    auto *startupLabel = new QLabel(tr("Last loads:"));
    startupLabel->setBuddy(m_reopen);
    startupGrid->addWidget(startupLabel, 0, 0);
    startupGrid->addWidget(m_reopen, 0, 1, 1, 2);

    for (const csr::units::System sys : {csr::units::System::Original, csr::units::System::Metric, csr::units::System::Imperial})
        m_unitSystem->addItem(csr::units::systemName(sys), static_cast<int>(sys));
    m_unitSystem->setCurrentIndex(std::max(0, m_unitSystem->findData(m_originalSystem)));
    auto *units = new QGroupBox(tr("Units"));
    auto *unitGrid = makeForm(units);
    auto *systemLabel = new QLabel(tr("Unit system:"));
    systemLabel->setBuddy(m_unitSystem);
    auto *resetUnits = new QPushButton(tr("Reset per-field units"));
    resetUnits->setToolTip(tr("Forget the units chosen for single fields; every field follows the unit system again"));
    connect(resetUnits, &QPushButton::clicked, this, [] { UnitPreferences::instance().resetFieldUnits(); });
    unitGrid->addWidget(systemLabel, 0, 0);
    unitGrid->addWidget(m_unitSystem, 0, 1);
    unitGrid->addWidget(resetUnits, 0, 2);

    // the solver: the own physical model (the default), the original's equations with constants fitted to published load data, or the
    // original program's constants
    for (const csr::CalibrationProfile profile :
         {csr::CalibrationProfile::Physical, csr::CalibrationProfile::Published, csr::CalibrationProfile::Original})
        m_calibration->addItem(SolverPreferences::name(profile), static_cast<int>(profile));
    m_calibration->setCurrentIndex(std::max(0, m_calibration->findData(static_cast<int>(SolverPreferences::instance().profile()))));
    m_calibration->setMinimumWidth(110);
    m_calibrationInfo->setWordWrap(true);
    m_calibrationInfo->setForegroundRole(QPalette::PlaceholderText);
    const auto showCalibrationInfo = [this] {
        m_calibrationInfo->setText(
            SolverPreferences::description(static_cast<csr::CalibrationProfile>(m_calibration->currentData().toInt())));
    };
    connect(m_calibration, &QComboBox::currentIndexChanged, this,
            [=, this]
            {
                showCalibrationInfo();
                fitWrappedLabels();
            });
    showCalibrationInfo();
    auto *solver = new QGroupBox(tr("Solver"));
    auto *solverGrid = makeForm(solver);
    auto *calibrationLabel = new QLabel(tr("Model:"));
    calibrationLabel->setBuddy(m_calibration);
    solverGrid->addWidget(calibrationLabel, 0, 0);
    solverGrid->addWidget(m_calibration, 0, 1, 1, 2);
    solverGrid->addWidget(m_calibrationInfo, 1, 1, 1, 2);
    // loads of the original program: its model and the file's own values, so the results match what GRT shows for the file
    m_forceModelForGrtFiles->setObjectName(QStringLiteral("forceModelForGrtFiles"));
    m_forceModelForGrtFiles->setChecked(SolverPreferences::instance().forceModelForGrtFiles());
    m_forceModelForGrtFiles->setToolTip(
        tr("Off: a load whose file is a *.grtload of Gordon's Reloading Tool is simulated with GRT Original and the "
           "burn values in the file, whatever model is chosen above: the results are close to those of the "
           "original program. On: these files use the chosen model too. Loads saved as *.csrload always use the chosen model."));
    auto *grtFilesLabel = new QLabel(tr("GRT files:"));
    grtFilesLabel->setBuddy(m_forceModelForGrtFiles);
    solverGrid->addWidget(grtFilesLabel, 2, 0);
    solverGrid->addWidget(m_forceModelForGrtFiles, 2, 1, 1, 2);

    auto *database = new QGroupBox(tr("Database"));
    auto *databaseGrid = makeForm(database);
    auto *databaseLabel = new QLabel(tr("Original database:"));
    databaseLabel->setBuddy(m_database);
    m_database->setObjectName(QStringLiteral("originalDatabase"));
    m_database->setClearButtonEnabled(true);
    m_database->setPlaceholderText(tr("GordonsReloadingTool.plain.db"));
    m_database->setToolTip(tr("The decrypted database of Gordon's Reloading Tool. It is only read; new records go "
                              "into the program's own database, and both appear as one database."));
    auto *browse = new QPushButton(tr("Browse"));
    connect(browse, &QPushButton::clicked, this,
            [this]
            {
                const QString start = m_database->text().isEmpty() ? QString() : QFileInfo(m_database->text()).absolutePath();
                const QString f = QFileDialog::getOpenFileName(this, tr("Original database"), start,
                                                               tr("SQLite databases (*.db *.sqlite);;All files (*)"));
                if (!f.isEmpty()) m_database->setText(f);
            });
    m_databaseInfo->setWordWrap(true);
    m_databaseInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    databaseGrid->addWidget(databaseLabel, 0, 0);
    databaseGrid->addWidget(m_database, 0, 1);
    databaseGrid->addWidget(browse, 0, 2);
    databaseGrid->addWidget(m_databaseInfo, 1, 1, 1, 2);

    for (const auto level :
         {csr::log::Level::Debug, csr::log::Level::Info, csr::log::Level::Warn, csr::log::Level::Error, csr::log::Level::Off})
        m_logLevel->addItem(level == csr::log::Level::Off ? tr("Off") : csr::log::levelName(level), static_cast<int>(level));
    m_logLevel->setCurrentIndex(std::max(0, m_logLevel->findData(static_cast<int>(m_originalLog.level))));
    m_logLevel->setToolTip(tr("Messages of this level and above are logged: Debug (everything), Info, Warning, Error"));
    m_logConsole->setChecked(m_originalLog.console);
    m_logFile->setChecked(m_originalLog.file);
    auto *logging = new QGroupBox(tr("Logging"));
    auto *logGrid = makeForm(logging);
    auto *logLabel = new QLabel(tr("Log level:"));
    logLabel->setBuddy(m_logLevel);
    auto *logPath = new QLabel(QStringLiteral("<small>%1</small>").arg(csr::log::activePath().toHtmlEscaped()));
    logPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    logPath->setWordWrap(true);
    auto *openLog = new QPushButton(tr("Open log file"));
    connect(openLog, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl::fromLocalFile(csr::log::activePath())); });
    auto *clearLog = new QPushButton(tr("Clear log file"));
    connect(clearLog, &QPushButton::clicked, this, [] { csr::log::clearFile(); });
    logGrid->addWidget(logLabel, 0, 0);
    logGrid->addWidget(m_logLevel, 0, 1);
    logGrid->addWidget(m_logConsole, 1, 1, 1, 2);
    logGrid->addWidget(m_logFile, 2, 1);
    logGrid->addWidget(openLog, 2, 2);
    logGrid->addWidget(logPath, 3, 1);
    logGrid->addWidget(clearLog, 3, 2);

    // the buttons share one width, the controls share the middle column
    const int buttonWidth = std::max({reset->sizeHint().width(), resetUnits->sizeHint().width(), browse->sizeHint().width()});
    reset->setMinimumWidth(buttonWidth);
    resetUnits->setMinimumWidth(buttonWidth);
    browse->setMinimumWidth(buttonWidth);
    openLog->setMinimumWidth(buttonWidth);
    clearLog->setMinimumWidth(buttonWidth);
    m_logLevel->setMinimumWidth(110);
    m_fontSize->setMinimumWidth(110);
    m_unitSystem->setMinimumWidth(110);
    m_fontSize->setAlignment(Qt::AlignRight);
    const int labelWidth = std::max({fontLabel->sizeHint().width(), systemLabel->sizeHint().width(), databaseLabel->sizeHint().width(),
                                     titleBarLabel->sizeHint().width(), roundedLabel->sizeHint().width(), logLabel->sizeHint().width(),
                                     calibrationLabel->sizeHint().width(), startupLabel->sizeHint().width()}) +
                           36;
    // 48 px from the labels to the fields (the grid's 12 px plus this margin)
    for (QLabel *l : {fontLabel, titleBarLabel, roundedLabel, startupLabel, systemLabel, calibrationLabel, databaseLabel, logLabel})
        l->setContentsMargins(0, 0, 36, 0);
    fontLabel->setMinimumWidth(labelWidth);
    startupLabel->setMinimumWidth(labelWidth);
    systemLabel->setMinimumWidth(labelWidth);
    databaseLabel->setMinimumWidth(labelWidth);
    logLabel->setMinimumWidth(labelWidth);
    calibrationLabel->setMinimumWidth(labelWidth);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &SettingsDialog::apply);
    connect(buttons, &QDialogButtonBox::accepted, this,
            [this]
            {
                apply();
                accept();
            });
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addWidget(appearance);
    layout->addWidget(startup);
    layout->addWidget(units);
    layout->addWidget(solver);
    layout->addWidget(database);
    layout->addWidget(logging);
    layout->addStretch(1);
    layout->addWidget(buttons);
    setMinimumWidth(620);
}

void SettingsDialog::fitWrappedLabels()
{
    for (QLabel *label : findChildren<QLabel *>())
        if (label->wordWrap() && label->width() > 0) label->setMinimumHeight(label->heightForWidth(label->width()));
}

// The wrapped labels only get their final height once the layout has a width. Doing that after the window exists raises the
// minimum height of the dialog behind the window system's back (Windows: "Unable to set geometry"), so lay out first.
void SettingsDialog::setVisible(bool visible)
{
    if (visible && !isVisible())
    {
        resize(size().expandedTo(sizeHint()));
        layout()->activate();
        fitWrappedLabels();
        layout()->invalidate();
        layout()->activate();
        resize(size().expandedTo(minimumSizeHint()));
    }
    QDialog::setVisible(visible);
}

void SettingsDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    fitWrappedLabels();
}

void SettingsDialog::setOriginalDatabase(const QString &path, const QString &summary)
{
    if (!m_applied) m_originalDatabase = path;
    m_databasePath = path;
    m_database->setText(path);
    m_databaseInfo->setText(tr("<small>%1<br>New records are stored in the program's own database:<br>%2</small>")
                                .arg(summary.toHtmlEscaped(), csr::Database::defaultOwnPath().toHtmlEscaped()));
}

QString SettingsDialog::originalDatabase() const
{
    return m_database->text().trimmed();
}

// Cancel, Esc and the window's close button: undoes what Apply has done.
void SettingsDialog::reject()
{
    if (m_applied)
    {
        appfont::apply(*qobject_cast<QApplication *>(QCoreApplication::instance()), m_originalSize);
        appfont::storeSize(m_originalSize);
        UnitPreferences::instance().setSystem(static_cast<csr::units::System>(m_originalSystem));
        SolverPreferences::instance().setProfile(m_originalProfile);
        SolverPreferences::instance().setForceModelForGrtFiles(m_originalForceModel);
        csr::log::setConfig(m_originalLog);
        csr::log::storeConfig(m_originalLog);
        session::setReopen(m_originalReopen);
        DialogFrame::storeRounded(m_originalRounded);
        if (TitleBar::stored() != m_originalTitleBar)
        {
            TitleBar::store(m_originalTitleBar);
            emit customTitleBarChanged(m_originalTitleBar);
        }
        if (m_databasePath != m_originalDatabase)
        {
            m_databasePath = m_originalDatabase;
            emit originalDatabaseChosen(m_originalDatabase);
        }
    }
    QDialog::reject();
}

int SettingsDialog::fontSize() const
{
    return m_fontSize->value();
}

csr::log::Config SettingsDialog::logConfig() const
{
    csr::log::Config c = csr::log::config();  // keeps a custom file path
    c.level = static_cast<csr::log::Level>(m_logLevel->currentData().toInt());
    c.console = m_logConsole->isChecked();
    c.file = m_logFile->isChecked();
    return c;
}

void SettingsDialog::apply()
{
    m_applied = true;
    const csr::log::Config log = logConfig();
    csr::log::setConfig(log);
    csr::log::storeConfig(log);
    LOG_Info() << "Logging set to" << csr::log::levelName(log.level) << "console" << log.console << "file" << log.file;
    const int applied = appfont::apply(*qobject_cast<QApplication *>(QCoreApplication::instance()), m_fontSize->value());
    appfont::storeSize(applied);
    m_fontSize->setValue(applied);
    session::setReopen(m_reopen->isChecked());
    UnitPreferences::instance().setSystem(static_cast<csr::units::System>(m_unitSystem->currentData().toInt()));
    SolverPreferences::instance().setProfile(static_cast<csr::CalibrationProfile>(m_calibration->currentData().toInt()));
    SolverPreferences::instance().setForceModelForGrtFiles(m_forceModelForGrtFiles->isChecked());
    if (m_rounded->isEnabled()) DialogFrame::storeRounded(m_rounded->isChecked());
    if (m_titleBar->isChecked() != TitleBar::stored())
    {
        TitleBar::store(m_titleBar->isChecked());
        emit customTitleBarChanged(m_titleBar->isChecked());
    }
    if (originalDatabase() != m_databasePath)
    {
        m_databasePath = originalDatabase();
        emit originalDatabaseChosen(m_databasePath);
    }
}
