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
#include "recorddialog.h"
#include "tablebrowser.h"

#include <QMainWindow>

#include <array>
#include <vector>
#include <memory>

class LoadView;
class QAction;
class QMenuBar;
class QMimeData;
class TitleBar;
class QPushButton;
class QTabWidget;

QT_BEGIN_NAMESPACE
namespace Ui
{
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openLoad(const QString &file);
    // Files another start of the program asked for (SingleInstance): opens them and brings the window to the front. Waits until no dialog
    // is open.
    void openRequested(const QStringList &files);
    // The local load files (*.csrload, *.grtload) of a drag; empty: nothing this program opens.
    [[nodiscard]] static QStringList loadFilesOf(const QMimeData *data);
    // The loads of the last session: their files are remembered when the program is closed (saveSession), reopened at the next start
    // when the option is set (restoreSession: files that are gone are skipped, the tab that was shown is shown again).
    void saveSession() const;
    void restoreSession();
    // The menu bar (it sits in the title bar row; use this instead of QMainWindow::menuBar()).
    [[nodiscard]] QMenuBar *mainMenu() const noexcept { return m_menuBar; }
    // Draws the window's own title bar and border (frameless window) instead of the system's.
    void setCustomTitleBar(bool on);
    // Opens the own database and attaches the original one (empty: none); `complain` shows a message on errors.
    bool openDatabase(const QString &originalPath, bool complain = true);
    // Applies a reference-runner result (*.json) to the current load.
    bool overlayReference(const QString &jsonPath);
    void showTab(int index);
    void showSettings();
    void showResultTab(int index);
    void showInputTab(int index);
    // Opens the "New load" dialog (needs an open database).
    void newLoad();
    // The "Open load" file dialog; opens every chosen file.
    void openLoadDialog();

    // Database tab: the table shown and its selected record.
    [[nodiscard]] csr::Table currentTable() const;
    // Opens the record dialog (New: empty, Copy/Edit: the selected record) and stores the result.
    void viewRecord(int id);
    void editRecord(RecordDialog::Mode mode);
    // Stores a new (New, Copy) or changed (Edit, `id`) record in the own database and shows it; returns its id or -1.
    int storeRecord(csr::Table table, RecordDialog::Mode mode, int id, const QVariantMap &values,
                    const std::vector<csr::Database::Image> &images = {});
    // Deletes the selected own record after asking (`ask` false: without asking).
    bool deleteRecord(bool ask = true);
    // Writes the selected own record as a project data file (to contribute it); empty `path`: asks for one.
    bool exportRecord(const QString &path = {});
    // Adds the bullets of a manufacturer's bullet file (docs/BULLET_FILE.md) to the own database; returns how many were added.
    int importBullets(const QString &path = {});

protected:
    // Load files dragged onto the window: seen before the input fields, which would take them as text.
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    [[nodiscard]] QString databaseSummary() const;
    void updateRecordButtons();
    [[nodiscard]] TableBrowser *currentBrowser() const;
    void createActions();
    [[nodiscard]] LoadView *currentLoad() const;
    [[nodiscard]] bool maybeSave(LoadView *view);
    void updateTabTitle(LoadView *view);
    void setLoadViewDatabases(bool available);
    void addRecentFile(const QString &path);
    void openManual();
    void updateRecentActions();
    void updateActions();
    void setupLoadView(LoadView *view);
    // Shows a load in a new tab (the tab widget owns it) and makes it the current one.
    void addLoadTab(LoadView *view);
    [[nodiscard]] static QString loadName(const LoadView *view, bool withSuffix);
    void updateFrame();
    [[nodiscard]] Qt::Edges edgesAt(const QPoint &pos) const;
    bool saveLoad(LoadView *view, bool saveAs);

    std::unique_ptr<Ui::MainWindow> ui;
    QMenuBar *m_menuBar;
    TitleBar *m_titleBar;
    bool m_customTitleBar{false};
    QTabWidget *m_tabs;
    QTabWidget *m_dbTabs;
    QPushButton *m_newRecord{nullptr};
    QPushButton *m_newLoad{nullptr};  // Database tab: New load (the first step at the start)
    QPushButton *m_copyRecord{nullptr};
    QPushButton *m_editRecord{nullptr};
    QPushButton *m_deleteRecord{nullptr};
    QPushButton *m_exportRecord{nullptr};
    QPushButton *m_importBullets{nullptr};
    std::array<TableBrowser *, 3> m_browsers{};
    csr::Database m_db;
    int m_untitled{0};
    QAction *m_newLoadAction{nullptr};
    QAction *m_saveAction{nullptr};
    QAction *m_undoAction{nullptr};
    QAction *m_redoAction{nullptr};
    QAction *m_clearReferenceAction{nullptr};
    QAction *m_burnRateAction{nullptr};
    std::vector<QAction *> m_loadActions;    // enabled while a load is shown
    std::vector<QAction *> m_recentActions;  // File menu: last used loads (File > Open recent)
    QMenu *m_recentMenu{nullptr};
};
