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

#include "chronograph.h"

#include "numeric.h"
#include "zipfile.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <utility>

using namespace Qt::StringLiterals;

namespace csr
{

namespace
{

// Metres per second for the unit texts the chronographs print; 0 = unknown.
double velocityFactor(QString unit)
{
    unit = unit.trimmed().toLower();
    if (unit == u"ft/s" || unit == u"fps") return kMetersPerFoot;
    if (unit == u"m/s" || unit == u"mps") return 1.0;
    if (unit == u"km/h" || unit == u"kph") return 1.0 / 3.6;
    if (unit == u"mph") return 0.44704;
    return 0.0;
}

// A decimal number with '.' or ',' as separator; with both ("1,397.6", "1.397,6") the last one is the decimal separator and the other
// one groups thousands.
std::optional<double> number(QString text)
{
    text = text.trimmed();
    if (text.isEmpty()) return std::nullopt;
    const qsizetype lastComma = text.lastIndexOf(u','), lastDot = text.lastIndexOf(u'.');
    if (lastComma >= 0 && lastDot >= 0) text.remove(lastComma < lastDot ? u',' : u'.');
    text.replace(u',', u'.');
    bool ok = false;
    const double v = text.toDouble(&ok);
    if (!ok) return std::nullopt;
    return v;
}

QStringList splitLine(const QString &line, QChar separator)
{
    QStringList fields = line.split(separator);
    for (QString &f : fields) f = f.trimmed();
    return fields;
}

// lupdate files the tr() calls below under the namespace; the context here has to be the same
QString tr(const char *text)
{
    return QCoreApplication::translate("csr", text);
}

QString unknownFile()
{
    return tr("Not a file of a chronograph or pressure system this program knows.");
}

// The file if it has shots; series without any are dropped.
std::optional<ChronographFile> withShots(ChronographFile file, QString *error)
{
    std::erase_if(file.series, [](const ChronographSeries &s) { return s.shots.empty(); });
    if (!file.series.empty()) return file;
    if (error) *error = tr("The file contains no shots.");
    return std::nullopt;
}

std::optional<ChronographFile> readMagnetoSpeed(const QStringList &lines, QString *error)
{
    ChronographFile file{.format = ChronographFormat::MagnetoSpeed, .series = {}};
    for (const QString &line : lines)
    {
        const QStringList f = splitLine(line, u',');
        if (f.size() >= 4 && f[0].compare(u"Series", Qt::CaseInsensitive) == 0 && f[2].compare(u"Shots:", Qt::CaseInsensitive) == 0)
        {
            file.series.push_back({.name = tr("Series %1").arg(f[1]), .shots = {}});
            continue;
        }
        if (f.size() < 4 || file.series.empty()) continue;  // statistics, headers, the "----" end mark
        bool seriesOk = false, shotOk = false;
        f[0].toInt(&seriesOk);
        f[1].toInt(&shotOk);
        const auto v = number(f[2]);
        const double factor = velocityFactor(f[3]);
        if (!seriesOk || !shotOk || !v || factor <= 0.0) continue;
        if (*v > 0.0) file.series.back().shots.push_back({.velocity_ms = *v * factor});
    }
    std::erase_if(file.series, [](const ChronographSeries &s) { return s.shots.empty(); });
    if (file.series.empty())
    {
        if (error) *error = tr("The file contains no shots.");
        return std::nullopt;
    }
    return file;
}

// The column of the muzzle velocity in the header of a Labradar table: "V0" (Report.csv) or "V0.00m" (LX); -1 if there is none.
int labradarVelocityColumn(const QStringList &header)
{
    for (qsizetype i = 0; i < header.size(); ++i)
        if (header[i] == u"V0" || header[i].startsWith(u"V0.")) return static_cast<int>(i);
    return -1;
}

// "0013" -> "SR0013"; a name the shooter gave the series stays as it is.
QString labradarSeriesName(const QString &value)
{
    const bool number = !value.isEmpty() && std::all_of(value.begin(), value.end(), [](QChar c) { return c.isDigit(); });
    return number ? u"SR"_s + value : value;
}

// The separator of a Labradar file, found by its table header: "Shot ID;V0;..." (Report.csv, LX with ';') or
// "Shot Number,V0.00m,..." (LX with ','). A null QChar if the lines have no such table.
QChar labradarSeparator(const QStringList &lines)
{
    for (const QString &l : lines)
    {
        const QString t = l.trimmed();
        if (t.startsWith(u"Shot ID;")) return u';';
        if (t.startsWith(u"Shot Number,")) return u',';
    }
    return {};
}

// The unit of a "Stats - Average;251.26;m/s" line (Average, Max, Min: the muzzle velocity); 0 for any other line. The unit is the last
// field, as a value written with a decimal comma splits into two fields of a ',' file.
double labradarStatsFactor(const QStringList &f)
{
    if (f[0] != u"Stats - Average" && f[0] != u"Stats - Max" && f[0] != u"Stats - Min") return 0.0;
    for (qsizetype i = f.size() - 1; i > 1; --i)
        if (!f[i].isEmpty()) return velocityFactor(f[i]);
    return 0.0;
}

std::optional<ChronographFile> readLabradar(const QStringList &lines, QChar separator, QString *error)
{
    ChronographFile file{.format = ChronographFormat::Labradar, .series = {}};
    ChronographSeries series;
    double unitsFactor = 0.0;  // from a "Units velocity" line
    double statsFactor = 0.0;  // from the "Stats - " lines
    double rowFactor = 0.0;    // from the unit row below the table header (";m/s;m/s;...")
    double factor = 0.0;       // the one used, chosen at the first shot
    int v0 = -1;
    bool inTable = false;
    for (const QString &line : lines)
    {
        const QStringList f = splitLine(line, separator);
        if (f.isEmpty()) continue;
        if (!inTable)
        {
            if ((f[0] == u"Series No" || f[0] == u"Series Number") && f.size() > 1) series.name = labradarSeriesName(f[1]);
            else if (f[0] == u"Units velocity" && f.size() > 1) unitsFactor = velocityFactor(f[1]);
            else if (f[0].startsWith(u"Stats - ") && statsFactor <= 0.0) statsFactor = labradarStatsFactor(f);
            else if (f[0] == u"Shot ID" || f[0] == u"Shot Number")
            {
                v0 = labradarVelocityColumn(f);
                if (v0 < 0)
                {
                    if (error) *error = tr("The file has no V0 column.");
                    return std::nullopt;
                }
                inTable = true;
            }
            continue;
        }
        bool idOk = false;
        f[0].toInt(&idOk);
        if (!idOk)
        {
            // The LX writes the units in a row below the table header (empty first field); Report.csv has a "Units velocity" line.
            if (f[0].isEmpty() && rowFactor <= 0.0 && v0 < f.size()) rowFactor = velocityFactor(f[v0]);
            continue;
        }
        if (factor <= 0.0)
        {
            // All unit sources come before the first shot: a "Units velocity" line, else the unit row, else the "Stats - " lines.
            factor = unitsFactor > 0.0 ? unitsFactor : rowFactor > 0.0 ? rowFactor : statsFactor;
            if (factor <= 0.0)
            {
                if (error) *error = tr("The velocity unit of the file is unknown.");
                return std::nullopt;
            }
        }
        if (v0 >= f.size()) continue;
        if (const auto v = number(f[v0]); v && *v > 0.0) series.shots.push_back({.velocity_ms = *v * factor});
    }
    if (series.shots.empty())
    {
        if (error) *error = tr("The file contains no shots.");
        return std::nullopt;
    }
    if (series.name.isEmpty()) series.name = tr("Series");
    file.series.push_back(std::move(series));
    return file;
}

// ---- Garmin Xero ----------------------------------------------------------------------------------------------------------------------

// The Xero C1 Pro writes a FIT file (file type 54, "shot session"): a header, definition and data messages, a CRC. Only the messages
// 387 (chrono shot session, not needed) and 388 (chrono shot data: field 0 = speed in m/s * 1000, field 1 = shot number) matter. The
// layout of every message is announced by a definition message, so the file is read generically, without Garmin's SDK.
constexpr int kFitFileId = 0;
constexpr int kFitChronoShotData = 388;
constexpr int kFitShotSessionFile = 54;
constexpr qint64 kFitEpochOffset = 631065600;  // seconds from 1970-01-01 to the FIT epoch 1989-12-31

bool isFit(const QByteArray &d)
{
    return d.size() >= 14 && d.mid(8, 4) == ".FIT" && (static_cast<unsigned char>(d[0]) == 12 || static_cast<unsigned char>(d[0]) == 14);
}

struct FitField
{
    int number{};
    int size{};
};

struct FitDefinition
{
    int global{};
    bool bigEndian{};
    std::vector<FitField> fields;
    int developerBytes{};
};

// An unsigned integer of `size` bytes (1, 2 or 4); the other sizes are not used by the fields read here.
std::optional<std::uint32_t> fitUnsigned(const unsigned char *p, int size, bool bigEndian)
{
    if (size != 1 && size != 2 && size != 4) return std::nullopt;
    std::uint32_t v = 0;
    for (int i = 0; i < size; ++i) v |= static_cast<std::uint32_t>(p[bigEndian ? size - 1 - i : i]) << (8 * i);
    return v;
}

std::optional<ChronographFile> readGarminFit(const QByteArray &data, QString *error)
{
    const auto fail = [&](const QString &message) -> std::optional<ChronographFile>
    {
        if (error) *error = message;
        return std::nullopt;
    };
    const auto *bytes = reinterpret_cast<const unsigned char *>(data.constData());
    const qint64 headerSize = bytes[0];
    const std::optional<std::uint32_t> dataSize = fitUnsigned(bytes + 4, 4, false);
    if (!dataSize || headerSize + static_cast<qint64>(*dataSize) > data.size()) return fail(tr("The FIT file is truncated."));
    const qint64 end = headerSize + *dataSize;

    std::array<std::optional<FitDefinition>, 16> definitions;
    std::vector<double> speeds;
    std::vector<int> numbers;
    std::optional<int> fileType;
    std::optional<std::uint32_t> startTime;
    qint64 pos = headerSize;
    while (pos < end)
    {
        const int header = bytes[pos++];
        const bool compressed = (header & 0x80) != 0;
        if (!compressed && (header & 0x40))  // definition message
        {
            if (pos + 5 > end) return fail(tr("The FIT file is damaged."));
            FitDefinition def;
            def.bigEndian = bytes[pos + 1] != 0;
            def.global = static_cast<int>(*fitUnsigned(bytes + pos + 2, 2, def.bigEndian));
            const int count = bytes[pos + 4];
            pos += 5;
            if (pos + 3 * count > end) return fail(tr("The FIT file is damaged."));
            for (int i = 0; i < count; ++i, pos += 3) def.fields.push_back({.number = bytes[pos], .size = bytes[pos + 1]});
            if (header & 0x20)  // developer fields: only their sizes are needed
            {
                if (pos >= end) return fail(tr("The FIT file is damaged."));
                const int devCount = bytes[pos++];
                if (pos + 3 * devCount > end) return fail(tr("The FIT file is damaged."));
                for (int i = 0; i < devCount; ++i, pos += 3) def.developerBytes += bytes[pos + 1];
            }
            definitions[header & 0x0f] = std::move(def);
            continue;
        }
        const auto &def = definitions[compressed ? (header >> 5) & 0x03 : header & 0x0f];
        if (!def) return fail(tr("The FIT file is damaged."));
        qint64 size = def->developerBytes;
        for (const FitField &f : def->fields) size += f.size;
        if (pos + size > end) return fail(tr("The FIT file is damaged."));
        const unsigned char *p = bytes + pos;
        if (def->global == kFitFileId || def->global == kFitChronoShotData)
        {
            double speed = -1.0;
            int number = -1;
            for (const FitField &f : def->fields)
            {
                const auto value = fitUnsigned(p, f.size, def->bigEndian);
                if (def->global == kFitFileId && f.number == 0 && value) fileType = static_cast<int>(*value);
                if (def->global == kFitChronoShotData && value)
                {
                    if (f.number == 0 && f.size == 4 && *value != 0xFFFFFFFFu) speed = *value / 1000.0;
                    if (f.number == 1 && f.size == 2 && *value != 0xFFFFu) number = static_cast<int>(*value);
                    if (f.number == 253 && f.size == 4 && !startTime && *value != 0xFFFFFFFFu) startTime = *value;
                }
                p += f.size;
            }
            if (def->global == kFitChronoShotData && speed > 0.0)  // a 0 is a missed shot
            {
                speeds.push_back(speed);
                numbers.push_back(number);
            }
        }
        pos += size;
    }
    if (fileType && *fileType != kFitShotSessionFile) return fail(tr("This FIT file is not a shot session of a chronograph."));
    if (speeds.empty()) return fail(tr("The file contains no shots."));

    // in the order of the shot numbers (the file normally has them in order already)
    std::vector<std::size_t> order(speeds.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::ranges::stable_sort(order, [&](std::size_t a, std::size_t b) { return numbers[a] < numbers[b]; });
    ChronographSeries series;
    series.name = tr("Series");
    if (startTime)
        series.name = u"Xero "_s + QLocale().toString(QDateTime::fromSecsSinceEpoch(kFitEpochOffset + *startTime), QLocale::ShortFormat);
    for (std::size_t i : order) series.shots.push_back({.velocity_ms = speeds[i]});
    return ChronographFile{.format = ChronographFormat::GarminXero, .series = {std::move(series)}};
}

// A CSV line split at the commas outside double quotes (the app quotes numbers that have a decimal comma: "696,7"); quotes removed, a
// doubled one inside a quoted field is a quote.
QStringList splitQuoted(const QString &line, QChar separator = u',')
{
    QStringList fields;
    QString current;
    bool quoted = false;
    for (qsizetype i = 0; i < line.size(); ++i)
    {
        const QChar c = line[i];
        if (quoted && c == u'"' && i + 1 < line.size() && line[i + 1] == u'"')
        {
            current += c;
            ++i;
        }
        else if (c == u'"') quoted = !quoted;
        else if (c == separator && !quoted)
        {
            fields << current.trimmed();
            current.clear();
        }
        else current += c;
    }
    fields << current.trimmed();
    return fields;
}

// The velocity unit in the speed column of the Xero CSV header ("SPEED (MPS)", localized: "Tempo (MPS)", "TEMPO (MPS)"); 0 if the
// line is not that header.
double xeroHeaderFactor(const QStringList &f)
{
    if (f.size() < 2 || f[0] != u"#") return 0.0;
    const qsizetype open = f[1].indexOf(u'(');
    const qsizetype close = f[1].indexOf(u')');
    return open >= 0 && close > open ? velocityFactor(f[1].mid(open + 1, close - open - 1)) : 0.0;
}

// The Garmin Xero app's CSV, in any language of the app: a title line, then "#,SPEED (MPS),Δ AVG (MPS),KE (J),..." and one line per
// shot (number first, speed second) up to a line that starts with "-"; the unit is the one in the header (MPS, FPS, KPH, MPH).
std::optional<ChronographFile> readGarminCsv(const QStringList &lines, QString *error)
{
    ChronographSeries series;
    double factor = 0.0;
    for (const QString &line : lines)
    {
        const QStringList f = splitQuoted(line);
        if (factor <= 0.0)
        {
            factor = xeroHeaderFactor(f);
            const QString title = line.trimmed();
            if (factor <= 0.0 && series.name.isEmpty() && !title.isEmpty()) series.name = QString(title).remove(u'"');
            continue;
        }
        if (f[0].startsWith(u'-')) break;  // the end of the shot table
        bool numberOk = false;
        f[0].toInt(&numberOk);
        const auto v = f.size() > 1 ? number(f[1]) : std::nullopt;
        if (numberOk && v && *v > 0.0) series.shots.push_back({.velocity_ms = *v * factor});
    }
    if (factor <= 0.0)
    {
        if (error) *error = tr("The velocity unit of the file is unknown.");
        return std::nullopt;
    }
    if (series.shots.empty())
    {
        if (error) *error = tr("The file contains no shots.");
        return std::nullopt;
    }
    if (series.name.isEmpty()) series.name = tr("Series");
    return ChronographFile{.format = ChronographFormat::GarminXero, .series = {std::move(series)}};
}

// ---- Garmin ShotView workbook ---------------------------------------------------------------------------------------------------------

// The Garmin app exports its sessions as an .xlsx workbook: one sheet per session with a title line ("Rifle session started at 11:45"),
// the header "#, Speed (mps), Δ AVG (mps), KE (J), ..." and one row per shot (number first, speed second; a shot without speed has an
// empty cell), then statistics. Read generically: the zip, the shared strings, the sheets in workbook order.
const QString kRelationshipsNs = u"http://schemas.openxmlformats.org/officeDocument/2006/relationships"_s;

// "B12" -> column 1 (zero based); -1 if the reference has no letters.
int cellColumn(const QString &ref)
{
    int column = 0, letters = 0;
    for (const QChar c : ref)
    {
        if (!c.isLetter()) break;
        column = column * 26 + (c.toUpper().unicode() - u'A' + 1);
        ++letters;
    }
    return letters > 0 ? column - 1 : -1;
}

QStringList xlsxSharedStrings(const QByteArray &xml)
{
    QStringList strings;
    QXmlStreamReader r(xml);
    QString current;
    bool inItem = false, inText = false, inPhonetic = false;
    while (!r.atEnd())
    {
        switch (r.readNext())
        {
        case QXmlStreamReader::StartElement:
            if (r.name() == u"si")
            {
                inItem = true;
                current.clear();
            }
            else if (r.name() == u"rPh") inPhonetic = true;
            else if (r.name() == u"t" && inItem && !inPhonetic) inText = true;
            break;
        case QXmlStreamReader::Characters:
            if (inText) current += r.text();
            break;
        case QXmlStreamReader::EndElement:
            if (r.name() == u"t") inText = false;
            else if (r.name() == u"rPh") inPhonetic = false;
            else if (r.name() == u"si")
            {
                strings << current;
                inItem = false;
            }
            break;
        default: break;
        }
    }
    return strings;
}

using SheetCells = std::map<int, std::map<int, QString>>;  // row -> column -> text

SheetCells xlsxSheetCells(const QByteArray &xml, const QStringList &strings)
{
    SheetCells cells;
    QXmlStreamReader r(xml);
    int row = 0, column = -1;
    QString type, value;
    bool inCell = false, inValue = false;
    while (!r.atEnd())
    {
        switch (r.readNext())
        {
        case QXmlStreamReader::StartElement:
            if (r.name() == u"c")
            {
                inCell = true;
                type = r.attributes().value(u"t"_s).toString();
                value.clear();
                const QString ref = r.attributes().value(u"r"_s).toString();
                column = cellColumn(ref);
                row = ref.mid(ref.indexOf(QRegularExpression(u"\\d"_s))).toInt();
            }
            else if (inCell && (r.name() == u"v" || r.name() == u"t")) inValue = true;
            break;
        case QXmlStreamReader::Characters:
            if (inValue) value += r.text();
            break;
        case QXmlStreamReader::EndElement:
            if (r.name() == u"v" || r.name() == u"t") inValue = false;
            else if (r.name() == u"c")
            {
                inCell = false;
                if (type == u"s")
                {
                    bool ok = false;
                    const int index = value.toInt(&ok);
                    value = ok && index >= 0 && index < strings.size() ? strings[index] : QString();
                }
                if (column >= 0 && row > 0 && !value.trimmed().isEmpty()) cells[row][column] = value.trimmed();
            }
            break;
        default: break;
        }
    }
    return cells;
}

// The title of an Athlon Rangecraft session: above the shot table are rows "label | value" (the last one without a value when the shooter
// wrote no note), above those a row with the title alone. Empty if there is none ("Temperature:" is a label).
QString athlonTitle(const SheetCells &cells, SheetCells::const_iterator header)
{
    std::vector<const std::map<int, QString> *> above;
    for (auto it = cells.begin(); it != header; ++it) above.push_back(&it->second);
    std::size_t n = above.size();
    if (n > 1 && above[n - 1]->size() == 1 && above[n - 2]->size() == 2) --n;
    while (n > 0 && above[n - 1]->size() == 2) --n;
    if (n == 0 || above[n - 1]->size() != 1) return {};
    const QString title = above[n - 1]->begin()->second.section(u'\n', 0, 0).trimmed();
    return title.endsWith(u':') ? QString() : title;
}

// `athlon` is set for a sheet of the Athlon Rangecraft app ("SHOT #", in any language) instead of the Garmin's ("#").
std::optional<ChronographSeries> xlsxSession(const SheetCells &cells, const QString &sheetName, bool &athlon)
{
    const auto cell = [&](int row, int column) -> QString
    {
        const auto r = cells.find(row);
        if (r == cells.end()) return {};
        const auto c = r->second.find(column);
        return c == r->second.end() ? QString() : c->second;
    };
    // the header: "#" and a speed column with its unit in brackets
    int headerRow = 0;
    double factor = 0.0;
    for (const auto &[row, columns] : cells)
    {
        const QString speed = cell(row, 1);
        const qsizetype open = speed.indexOf(u'('), close = speed.indexOf(u')');
        if (cell(row, 0).endsWith(u'#') && open >= 0 && close > open)
        {
            athlon = cell(row, 0).size() > 1;
            factor = velocityFactor(speed.mid(open + 1, close - open - 1));
            headerRow = row;
            break;
        }
    }
    if (headerRow == 0 || factor <= 0.0) return std::nullopt;
    ChronographSeries series;
    for (auto it = cells.upper_bound(headerRow); it != cells.end(); ++it)
    {
        if (!number(cell(it->first, 0))) break;  // the end of the shot table (a blank line, then the statistics)
        if (const auto v = number(cell(it->first, 1)); v && *v > 0.0)
            series.shots.push_back({.name = athlon ? cell(it->first, 8) : QString(), .velocity_ms = *v * factor});
    }
    if (series.shots.empty()) return std::nullopt;
    if (athlon)
    {
        series.name = athlonTitle(cells, cells.find(headerRow));
        if (series.name.isEmpty()) series.name = sheetName;
        return series;
    }
    // "Rifle session started at 11:45" + the date of the sheet name ("..._2026-10-31_11-45_1")
    series.name = cell(1, 0);
    if (series.name.isEmpty()) series.name = sheetName;
    if (const auto m = QRegularExpression(u"(\\d{4}-\\d{2}-\\d{2})"_s).match(sheetName); m.hasMatch())
        series.name += u", "_s + m.captured(1);
    return series;
}

std::optional<ChronographFile> readXlsx(const QByteArray &data, QString *error)
{
    const auto fail = [&](const QString &message) -> std::optional<ChronographFile>
    {
        if (error) *error = message;
        return std::nullopt;
    };
    const auto workbook = zipEntry(data, u"xl/workbook.xml"_s);
    if (!workbook) return fail(unknownFile());

    // sheet name and relationship id, in the order of the workbook
    std::vector<std::pair<QString, QString>> sheets;
    QXmlStreamReader wb(*workbook);
    while (!wb.atEnd())
        if (wb.readNext() == QXmlStreamReader::StartElement && wb.name() == u"sheet")
            sheets.emplace_back(wb.attributes().value(u"name"_s).toString(), wb.attributes().value(kRelationshipsNs, u"id"_s).toString());
    std::map<QString, QString> targets;  // relationship id -> path inside the archive
    if (const auto rels = zipEntry(data, u"xl/_rels/workbook.xml.rels"_s))
    {
        QXmlStreamReader rr(*rels);
        while (!rr.atEnd())
            if (rr.readNext() == QXmlStreamReader::StartElement && rr.name() == u"Relationship")
            {
                QString target = rr.attributes().value(u"Target"_s).toString();
                target = target.startsWith(u'/') ? target.mid(1) : u"xl/"_s + target;
                targets[rr.attributes().value(u"Id"_s).toString()] = target;
            }
    }
    const auto sharedStrings = zipEntry(data, u"xl/sharedStrings.xml"_s);
    const QStringList strings = sharedStrings ? xlsxSharedStrings(*sharedStrings) : QStringList();

    ChronographFile file{.format = ChronographFormat::GarminXero, .series = {}};
    for (const auto &[name, id] : sheets)
    {
        const auto target = targets.find(id);
        const auto xml = target != targets.end() ? zipEntry(data, target->second) : std::nullopt;
        if (!xml) continue;
        bool athlon = false;
        if (auto session = xlsxSession(xlsxSheetCells(*xml, strings), name, athlon))
        {
            file.series.push_back(std::move(*session));
            if (athlon) file.format = ChronographFormat::Athlon;
        }
    }
    if (file.series.empty()) return fail(tr("The file contains no shots."));
    return file;
}

// ---- Caldwell, ProChrono, FX Connect --------------------------------------------------------------------------------------------------

bool same(const QString &a, QLatin1StringView b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

// The factor of a Caldwell table header ("#","FPS","Time"); 0 for any other line.
double caldwellFactor(const QStringList &f)
{
    return f.size() >= 3 && f[0] == u"#" ? velocityFactor(f[1]) : 0.0;
}

// Caldwell: every table header starts a series, its AVG line ends it. A reading of 100 or less is a false trigger (as in the original).
std::optional<ChronographFile> readCaldwell(const QStringList &lines, QString *error)
{
    ChronographFile file{.format = ChronographFormat::Caldwell, .series = {}};
    double factor = 0.0;
    for (const QString &line : lines)
    {
        const QStringList f = splitQuoted(line);
        if (f.size() < 3) continue;
        if (f[0] == u"#")
        {
            factor = caldwellFactor(f);
            if (factor > 0.0) file.series.push_back({.name = tr("Series %1").arg(file.series.size() + 1), .shots = {}});
        }
        else if (same(f[0], "AVG"_L1)) factor = 0.0;
        else if (const auto v = number(f[1]); factor > 0.0 && number(f[0]).value_or(0.0) > 0.0 && v && *v > 100.0)
            file.series.back().shots.push_back({.velocity_ms = *v * factor});
    }
    return withShots(std::move(file), error);
}

bool isProChronoHeader(const QStringList &f)
{
    return f.size() >= 3 && same(f[0], "Shot List"_L1) && same(f[1], "Index"_L1) && same(f[2], "velocity"_L1);
}

// ProChrono: "name,<title>", then "Shot List,Index,velocity,Temperature,Pressure,Weight,Energy,PF,Note" tables. No velocity unit.
std::optional<ChronographFile> readProChrono(const QStringList &lines, QString *error)
{
    ChronographFile file{.format = ChronographFormat::ProChrono, .series = {}, .unitUnknown = true};
    QString title;
    for (const QString &line : lines)
    {
        const QStringList f = splitQuoted(line);
        if (f.size() >= 2 && file.series.empty() && same(f[0], "name"_L1)) title = f[1];
        else if (isProChronoHeader(f)) file.series.push_back({.name = title.isEmpty() ? tr("Series") : title, .shots = {}});
        else if (f.size() >= 3 && !file.series.empty() && f[1].toInt() > 0)
            if (const auto v = number(f[2]); v && *v > 0.0)
                file.series.back().shots.push_back({.name = f.value(8), .velocity_ms = *v * kMetersPerFoot});
    }
    return withShots(std::move(file), error);
}

// The columns of an FX Connect file by name (lower case); empty if the line is not its header. `separator` is ',' or ';'.
std::map<QString, qsizetype> fxColumns(const QString &header, QChar &separator)
{
    for (const QChar s : {u',', u';'})
    {
        std::map<QString, qsizetype> columns;
        const QStringList f = splitQuoted(header, s);
        for (qsizetype i = 0; i < f.size(); ++i) columns.try_emplace(f[i].toLower(), i);
        if (columns.contains(u"string_id"_s) && columns.contains(u"shot"_s) && (columns.contains(u"mps"_s) || columns.contains(u"fps"_s)))
        {
            separator = s;
            return columns;
        }
    }
    return {};
}

// FX Chronograph Pro (FX Connect app): one line per shot, a series is a string_id; "excluded" shots are kept as ignored.
std::optional<ChronographFile> readFxConnect(const QStringList &lines, QString *error)
{
    ChronographFile file{.format = ChronographFormat::FxChronograph, .series = {}};
    std::map<QString, qsizetype> columns;
    std::map<QString, std::size_t> seriesOf;  // string_id -> index
    QChar separator = u',';
    for (const QString &line : lines)
    {
        if (columns.empty())
        {
            columns = fxColumns(line, separator);
            continue;
        }
        const QStringList f = splitQuoted(line, separator);
        const auto text = [&](const QString &column)
        {
            const auto it = columns.find(column);
            return it == columns.end() ? QString() : f.value(it->second);
        };
        const double metric = number(text(u"mps"_s)).value_or(0.0);
        const double velocity = metric > 0.0 ? metric : number(text(u"fps"_s)).value_or(0.0) * kMetersPerFoot;
        if (!(velocity > 0.0)) continue;
        const auto [it, added] = seriesOf.try_emplace(text(u"string_id"_s), file.series.size());
        if (added)
        {
            QStringList name{text(u"ammo"_s), text(u"string"_s)};  // the same ammunition can have several strings
            name.removeAll(QString());
            file.series.push_back({.name = name.isEmpty() ? tr("Series") : name.join(u", "_s), .shots = {}});
        }
        const QString excluded = text(u"excluded"_s).toLower();
        QStringList remark{text(u"tag"_s), text(u"exclude_reason"_s), text(u"notes"_s)};
        remark.removeAll(QString());
        file.series[it->second].shots.push_back({.name = remark.join(u", "_s),
                                                 .velocity_ms = velocity,
                                                 .ignored = excluded == u"yes" || excluded == u"true" || excluded == u"1"});
    }
    return withShots(std::move(file), error);
}

// ---- pressure systems -----------------------------------------------------------------------------------------------------------------

// PressureTrace II (*.ptc): "Key = Value" lines, "Shot Number" starts a shot; velocity in ft/s, peak pressure in psi. The points of the
// curves (lines without '=') are not read; after [End Data] come notes.
std::optional<ChronographFile> readPressureTrace(const QStringList &lines, QString *error)
{
    ChronographSeries series{.name = tr("Series"), .shots = {}};
    for (const QString &line : lines)
    {
        if (line.trimmed().startsWith("[End Data]"_L1, Qt::CaseInsensitive)) break;
        const qsizetype eq = line.indexOf(u'=');
        if (eq < 0) continue;
        const QString key = line.left(eq).trimmed(), value = line.mid(eq + 1).trimmed();
        if (same(key, "Shot Number"_L1)) series.shots.emplace_back();
        else if (series.shots.empty())
        {
            if (same(key, "Barrel"_L1) && !value.isEmpty()) series.name = value;
        }
        else if (same(key, "Muzzle Velocity"_L1))
            series.shots.back().velocity_ms = std::max(number(value).value_or(0.0), 0.0) * kMetersPerFoot;
        else if (same(key, "Peak Pressure"_L1)) series.shots.back().pressure_bar = std::max(number(value).value_or(0.0), 0.0) * kBarPerPsi;
    }
    std::erase_if(series.shots, [](const Shot &s) { return s.velocity_ms <= 0.0 && s.pressure_bar <= 0.0; });
    return withShots({.format = ChronographFormat::PressureTrace, .series = {std::move(series)}}, error);
}

// GRTrace (*.grtrace): JSON with every value a string (percent-encoded texts); one trace per shot with charge [grain], velocity [m/s] and peak
// pressure [bar]. Consecutive traces with the same charge are one series.
std::optional<ChronographFile> readGRTrace(const QJsonArray &traces, QString *error)
{
    ChronographFile file{.format = ChronographFormat::GRTrace, .series = {}};
    double last_gr = -1.0;
    for (const auto &value : traces)
    {
        const QJsonObject trace = value.toObject();
        const auto text = [&](QLatin1StringView key) { return QUrl::fromPercentEncoding(trace.value(key).toString().toUtf8()).trimmed(); };
        const auto positive = [&](QLatin1StringView key)
        {
            const QJsonValue v = trace.value(key);
            const double d = v.isDouble() ? v.toDouble() : v.toString().toDouble();
            return std::isfinite(d) && d > 0.0 ? d : 0.0;
        };
        const Shot shot{.velocity_ms = positive("Velocity"_L1), .pressure_bar = positive("pmax_bar"_L1)};
        if (shot.velocity_ms <= 0.0 && shot.pressure_bar <= 0.0) continue;
        const double charge_gr = positive("PowderCharge"_L1);
        if (file.series.empty() || charge_gr != last_gr)
        {
            last_gr = charge_gr;
            QString name = text("Name"_L1);
            if (name.isEmpty()) name = text("Designation"_L1);
            file.series.push_back({.name = name.isEmpty() ? tr("Series") : name,
                                   .shots = {},
                                   .charge_g = charge_gr > 0.0 ? std::optional(charge_gr * kGrainToGram) : std::nullopt});
        }
        file.series.back().shots.push_back(shot);
    }
    return withShots(std::move(file), error);
}

}  // namespace

std::vector<double> ChronographSeries::velocities_ms() const
{
    std::vector<double> v;
    v.reserve(shots.size());
    for (const Shot &s : shots) v.push_back(s.velocity_ms);
    return v;
}

void velocitiesAreMetric(ChronographFile &file)
{
    if (!std::exchange(file.unitUnknown, false)) return;
    for (ChronographSeries &s : file.series)
        for (Shot &shot : s.shots) shot.velocity_ms /= kMetersPerFoot;
}

QString formatName(ChronographFormat f)
{
    switch (f)
    {
    case ChronographFormat::MagnetoSpeed: return u"MagnetoSpeed"_s;
    case ChronographFormat::Labradar: return u"Labradar"_s;
    case ChronographFormat::GarminXero: return u"Garmin Xero"_s;
    case ChronographFormat::Athlon: return u"Athlon Rangecraft"_s;
    case ChronographFormat::Caldwell: return u"Caldwell"_s;
    case ChronographFormat::ProChrono: return u"ProChrono"_s;
    case ChronographFormat::FxChronograph: return u"FX Chronograph"_s;
    case ChronographFormat::PressureTrace: return u"PressureTrace II"_s;
    case ChronographFormat::GRTrace: return u"GRTrace"_s;
    default: return {};
    }
}

std::optional<ChronographFile> readChronograph(const QByteArray &data, QString *error)
{
    if (isFit(data)) return readGarminFit(data, error);
    if (isZip(data)) return readXlsx(data, error);
    QByteArray bytes = data;
    bytes.remove(0, bytes.startsWith("\xEF\xBB\xBF") ? 3 : 0);
    bytes.replace('\0', "");  // the Labradar pads its lines with NUL bytes
    if (bytes.trimmed().startsWith('{'))
        if (const auto traces = QJsonDocument::fromJson(bytes).object().value("Traces"_L1); traces.isArray())
            return readGRTrace(traces.toArray(), error);
    const QStringList lines = QString::fromUtf8(bytes).remove(u'\uFEFF').split(u'\n');
    const bool xero = std::ranges::any_of(lines, [](const QString &l) { return xeroHeaderFactor(splitQuoted(l)) > 0.0; });
    if (xero) return readGarminCsv(lines, error);
    const auto anyLine = [&](auto &&matches) { return std::ranges::any_of(lines, matches); };
    if (anyLine([](const QString &l) { return caldwellFactor(splitQuoted(l)) > 0.0; })) return readCaldwell(lines, error);
    if (anyLine([](const QString &l) { return isProChronoHeader(splitQuoted(l)); })) return readProChrono(lines, error);
    if (QChar s; anyLine([&](const QString &l) { return !fxColumns(l, s).empty(); })) return readFxConnect(lines, error);
    const auto keyLine = [](QLatin1StringView key)
    { return [key](const QString &l) { return l.contains(u'=') && same(l.section(u'=', 0, 0).trimmed(), key); }; };
    if (anyLine(keyLine("Shot Number"_L1)) && anyLine(keyLine("Peak Pressure"_L1))) return readPressureTrace(lines, error);
    if (const QChar separator = labradarSeparator(lines); !separator.isNull()) return readLabradar(lines, separator, error);
    const bool magneto = std::ranges::any_of(lines, [](const QString &l)
                                             { return l.contains(u"Shots:", Qt::CaseInsensitive) && l.trimmed().startsWith(u"Series"); });
    if (magneto) return readMagnetoSpeed(lines, error);
    if (error) *error = unknownFile();
    return std::nullopt;
}

}  // namespace csr
