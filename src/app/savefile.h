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

#include <QCoreApplication>
#include <QFileInfo>
#include <QMessageBox>
#include <QString>
#include <QWidget>

// The file dialog asks before it replaces a file, but only for the name that was typed. When the program has added the suffix, `path` is
// another file than `chosen`: asks if that one exists. True: write it.
[[nodiscard]] inline bool confirmReplace(QWidget *parent, const QString &title, const QString &chosen, const QString &path)
{
    if (path == chosen || !QFileInfo::exists(path)) return true;
    return QMessageBox::question(parent, title,
                                 QCoreApplication::translate("SaveFile", "%1 already exists. Replace it?").arg(QFileInfo(path).fileName()),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}
