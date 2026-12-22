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

#include "singleinstance.h"

#include "log.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUuid>

using namespace Qt::StringLiterals;

SingleInstance::SingleInstance(const QString &directory, QObject *parent)
    : QObject(parent)
    , m_directory(directory)
    , m_lock((QDir().mkpath(directory), directory + u"/instance.lock"_s))
{
    m_lock.setStaleLockTime(0);  // a running program holds it for days; the lock of a crashed one is recognised by its process id
}

QString SingleInstance::defaultDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/instance"_s;
}

bool SingleInstance::tryBecomeFirst()
{
    if (!m_lock.tryLock(0)) return false;
    m_watcher = new QFileSystemWatcher({m_directory}, this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &SingleInstance::readRequests);
    QTimer::singleShot(0, this, &SingleInstance::readRequests);  // one that came between the lock and the watcher
    return true;
}

bool SingleInstance::sendToFirst(const QStringList &files, int timeout_ms)
{
    // written under another name and renamed: the first program never sees half a request
    const QString path = m_directory + u'/' + QUuid::createUuid().toString(QUuid::WithoutBraces) + u".request"_s;
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(QJsonArray::fromStringList(files)).toJson(QJsonDocument::Compact));
    if (!f.commit()) return false;
    QElapsedTimer timer;
    timer.start();
    while (QFile::exists(path))
    {
        if (timer.elapsed() > timeout_ms) return !QFile::remove(path);  // not removable: taken in this moment
        QThread::msleep(20);
    }
    return true;
}

void SingleInstance::readRequests()
{
    const QDir dir(m_directory);
    for (const QString &name : dir.entryList({u"*.request"_s}, QDir::Files, QDir::Time | QDir::Reversed))
    {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QJsonArray list = QJsonDocument::fromJson(f.readAll()).array();
        f.close();
        if (!f.remove()) continue;  // the sender gave up and opens the files itself
        QStringList files;
        for (const auto &v : list)
            if (v.isString()) files << v.toString();
        LOG_Info() << "Another start asked for" << files.size() << "file(s)";
        emit requested(files);
    }
}
