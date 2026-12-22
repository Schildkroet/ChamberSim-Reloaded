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

#include <QLockFile>
#include <QObject>
#include <QString>
#include <QStringList>

class QFileSystemWatcher;

// One running program per user: a second start hands its files to the first one and ends. Uses files in one directory (no Qt Network):
// a lock file says whether another program runs, a request file (*.request, a JSON list of paths) carries the files. The first program
// deletes a request when it has read it, which tells the second one that it was received.
class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(const QString &directory = defaultDirectory(), QObject *parent = nullptr);

    [[nodiscard]] static QString defaultDirectory();

    // True when no other program holds the lock: this one is the first and listens for requests from now on.
    [[nodiscard]] bool tryBecomeFirst();
    // Hands the files (absolute paths; none: only come to the front) to the first program. False if it does not answer in time.
    [[nodiscard]] bool sendToFirst(const QStringList &files, int timeout_ms = 3000);

signals:
    // Another start asked for these files (may be empty).
    void requested(const QStringList &files);

private:
    void readRequests();

    QString m_directory;
    QLockFile m_lock;
    QFileSystemWatcher *m_watcher{nullptr};
};
