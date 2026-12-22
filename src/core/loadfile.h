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

#include <QString>
#include <QStringView>

#include <optional>
#include <utility>
#include <vector>

namespace csr
{

// Text values of the file format are percent-encoded (UTF-8); decode leaves text without '%' as it is.
[[nodiscard]] QString percentDecode(const QString &s);
[[nodiscard]] QString percentEncode(const QString &s);

// One <input .../> (or <var .../>, <config .../>) element.
// Strings are stored percent-decoded; they are re-encoded on write.
struct Entry
{
    QString name;
    QString value;
    QString unit;
    QString type;
    QString descr;
};

// An ordered list of entries with typed lookup helpers.
class EntryList
{
public:
    [[nodiscard]] const Entry *find(QStringView name) const noexcept;
    [[nodiscard]] Entry *find(QStringView name) noexcept;
    [[nodiscard]] QString text(QStringView name, const QString &fallback = {}) const;
    // The value as a finite number; `fallback` if missing, not a number, NaN or infinite.
    [[nodiscard]] double number(QStringView name, double fallback = 0.0) const;
    [[nodiscard]] bool flag(QStringView name, bool fallback = false) const;

    // Updates the value if the entry exists, appends a new entry otherwise.
    void set(QStringView name, const QString &value);
    void set(QStringView name, double value);

    [[nodiscard]] const std::vector<Entry> &entries() const noexcept { return m_entries; }
    std::vector<Entry> &entries() noexcept { return m_entries; }

    // The section's other child elements, verbatim: data of the original this program does not use (<leakagegroup> in <gun>,
    // <laddersteps> in <propellant>). Written back unchanged in both formats.
    [[nodiscard]] const QString &extraXml() const noexcept { return m_extraXml; }
    void setExtraXml(QString xml) { m_extraXml = std::move(xml); }

private:
    std::vector<Entry> m_entries;
    QString m_extraXml;
};

// The two file formats of a load. *.csrload is this program's own (<ChamberSimReloaded format="2"><load>), *.grtload is the
// original program's (<GordonsReloadingTool><InnerBallistikInput>): both are read, the original's is only written as an export.
// This program's data that the original does not know (physical burn values, shotshell parts) has its own sections
// (<physical>, <shotshell>) in *.csrload; the export leaves it out. In memory it is in the propellant / caliber entries.
// Version of this program's own format (the format attribute): 2 = the caliber section has the hidden reference start pressure psref (loadbuilder.h);
// a load of version 1 (and one of the original) gets it when it is opened (ensurePrimer), so its results stay exactly the same.
inline constexpr int kLoadFormatVersion = 2;

enum class FileFormat
{
    Reload,
    Original,
};

inline constexpr auto kReloadSuffix = "csrload";
inline constexpr auto kOriginalSuffix = "grtload";

// The format a file name stands for: *.grtload is the original's, everything else this program's.
[[nodiscard]] FileFormat formatForPath(const QString &path);

// In-memory form of a load file (*.csrload, or the original's *.grtload).
struct LoadFile
{
    QString appVersion;
    FileFormat source = FileFormat::Reload;  // the format it was read from (a new load is in this program's)
    int formatVersion =
        kLoadFormatVersion;  // format attribute of a *.csrload that was read (1: before psref); a new load has the current one
    QString title;
    EntryList config;
    EntryList caliber;
    EntryList caliberFile;  // <caliberfile><var .../></caliberfile>, the full CIP record
    EntryList gun;
    EntryList projectile;
    EntryList propellant;
    QString appendixXml;  // notes, measurements, pictures: kept verbatim (inner XML)

    [[nodiscard]] static std::optional<LoadFile> read(const QString &path, QString *error = nullptr);
    [[nodiscard]] static std::optional<LoadFile> parse(const QByteArray &xml, QString *error = nullptr);

    // Writes the format the file name stands for (see formatForPath).
    [[nodiscard]] bool write(const QString &path, QString *error = nullptr) const;
    [[nodiscard]] QByteArray toXml(FileFormat format = FileFormat::Reload) const;
};

// Data of the original that is kept in the file but not simulated: openings in the barrel (gas leakage), and a charge difference of its
// own for every ladder step (this program uses the same one, laddermc, for all of them).
[[nodiscard]] bool hasGasLeakage(const LoadFile &load);
[[nodiscard]] bool hasCustomLadderSteps(const LoadFile &load);
// Removes the custom steps: the original would use them instead of a charge step that was changed here.
void removeCustomLadderSteps(LoadFile &load);

}  // namespace csr
