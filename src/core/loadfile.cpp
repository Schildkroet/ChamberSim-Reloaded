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

#include "loadfile.h"

#include "measurement.h"
#include "numeric.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUrl>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>
#include <functional>
#include <utility>

using namespace Qt::StringLiterals;

namespace csr
{

QString percentDecode(const QString &s)
{
    return s.contains(u'%') ? QUrl::fromPercentEncoding(s.toUtf8()) : s;
}

QString percentEncode(const QString &s)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(s));
}

namespace
{

[[nodiscard]] bool isTextual(const Entry &e)
{
    return e.type.isEmpty() || e.type == u"string";
}

Entry readEntry(const QXmlStreamAttributes &a)
{
    return {.name = a.value(u"name"_s).toString(),
            .value = percentDecode(a.value(u"value"_s).toString()),
            .unit = a.value(u"unit"_s).toString(),
            .type = a.value(u"type"_s).toString(),
            .descr = a.value(u"descr"_s).toString()};
}

void writeEntry(QXmlStreamWriter &w, const QString &tag, const Entry &e)
{
    w.writeEmptyElement(tag);
    w.writeAttribute(u"name"_s, e.name);
    w.writeAttribute(u"value"_s, isTextual(e) ? percentEncode(e.value) : e.value);
    if (!e.type.isEmpty() || !e.unit.isEmpty() || !e.descr.isEmpty())
    {
        w.writeAttribute(u"unit"_s, e.unit);
        w.writeAttribute(u"type"_s, e.type);
        w.writeAttribute(u"descr"_s, e.descr);
    }
}

// Copies the remaining content of the current element (without its end tag) to the writer.
void copyChildren(QXmlStreamReader &r, QXmlStreamWriter &w)
{
    int depth = 0;
    while (!r.atEnd())
    {
        switch (r.readNext())
        {
        case QXmlStreamReader::StartElement:
            w.writeStartElement(r.name().toString());
            w.writeAttributes(r.attributes());
            ++depth;
            break;
        case QXmlStreamReader::EndElement:
            if (depth == 0) return;
            w.writeEndElement();
            --depth;
            break;
        case QXmlStreamReader::Characters:
            if (!r.isWhitespace()) w.writeCharacters(r.text().toString());
            break;
        default: break;
        }
    }
}

// Copies the current element with its content to the writer.
void copyElement(QXmlStreamReader &r, QXmlStreamWriter &w)
{
    w.writeStartElement(r.name().toString());
    w.writeAttributes(r.attributes());
    copyChildren(r, w);
    w.writeEndElement();
}

// The entries of a section; its other elements are kept as they are (EntryList::extraXml).
void readList(QXmlStreamReader &r, EntryList &list, QStringView childTag)
{
    QByteArray extra;
    QXmlStreamWriter w(&extra);
    while (r.readNextStartElement())
    {
        if (r.name() == childTag)
        {
            list.entries().push_back(readEntry(r.attributes()));
            r.skipCurrentElement();
        }
        else copyElement(r, w);
    }
    if (!extra.isEmpty()) list.setExtraXml(list.extraXml() + QString::fromUtf8(extra));
}

// Calls `visit(reader)` at the start of every top-level element of `xml` (it may read the element; the rest is skipped).
template <class Visit>
void forEachElement(const QString &xml, Visit visit)
{
    if (xml.isEmpty()) return;
    QXmlStreamReader r(u"<a>"_s + xml + u"</a>"_s);
    r.readNextStartElement();
    while (r.readNextStartElement()) visit(r);
}

[[nodiscard]] bool isNamed(QStringView name, QStringView wanted)
{
    return name.compare(wanted, Qt::CaseInsensitive) == 0;
}

// True if an element `tag` of the section's other elements has a child `child` (an empty group says nothing).
[[nodiscard]] bool hasGroupWith(const EntryList &list, QStringView tag, QStringView child)
{
    bool found = false;
    forEachElement(list.extraXml(),
                   [&](QXmlStreamReader &r)
                   {
                       const bool group = isNamed(r.name(), tag);
                       while (r.readNextStartElement())
                       {
                           found |= group && isNamed(r.name(), child);
                           r.skipCurrentElement();
                       }
                   });
    return found;
}

// The data this program adds to the original's sections: the physical model's burn values of the propellant (physBa, physA0, ...) and
// the parts of a shotshell (shothull, shotwad, shotprimer). In a *.csrload they have sections of their own, the original's
// export leaves them out.
bool isPhysical(const Entry &e)
{
    return e.name.startsWith(u"phys");
}

bool isShotPart(const Entry &e)
{
    return e.name == u"shothull" || e.name == u"shotwad" || e.name == u"shotprimer";
}

// The primer, the additional start pressure and their references (loadbuilder.h): in the caliber section of a *.csrload, not in the export (its ps has the sum).
bool isPrimerEntry(const Entry &e)
{
    return e.name == u"primer" || e.name == u"psadd" || e.name == u"psref" || e.name == u"primerref";
}

// The bullet material (loadspec.h): in the projectile section of a *.csrload, not in the export (the original has no such input).
bool isMaterialEntry(const Entry &e)
{
    return e.name == u"gmaterial";
}

// The entries of `list` for which `wanted` is true, as <tag> with <childTag> children; no element when there are none and `optional`.
template <class Pred>
void writeList(QXmlStreamWriter &w, const QString &tag, const EntryList &list, const QString &childTag, Pred wanted, bool optional = false)
{
    if (optional && std::ranges::none_of(list.entries(), wanted)) return;
    w.writeStartElement(tag);
    for (const Entry &e : list.entries())
        if (wanted(e)) writeEntry(w, childTag, e);
    // the sections of this program's own data (`optional`) share their list with the original's section, which has the other elements
    if (!optional) forEachElement(list.extraXml(), [&](QXmlStreamReader &r) { copyElement(r, w); });
    w.writeEndElement();
}

void writeList(QXmlStreamWriter &w, const QString &tag, const EntryList &list, const QString &childTag)
{
    writeList(w, tag, list, childTag, [](const Entry &) { return true; });
}

}  // namespace

// ---- EntryList ------------------------------------------------------------

const Entry *EntryList::find(QStringView name) const noexcept
{
    const auto it = std::ranges::find_if(m_entries, [&](const Entry &e) { return e.name == name; });
    return it == m_entries.end() ? nullptr : &*it;
}

Entry *EntryList::find(QStringView name) noexcept
{
    return const_cast<Entry *>(std::as_const(*this).find(name));
}

QString EntryList::text(QStringView name, const QString &fallback) const
{
    const Entry *e = find(name);
    return e ? e->value : fallback;
}

double EntryList::number(QStringView name, double fallback) const
{
    const Entry *e = find(name);
    if (!e) return fallback;
    return parseFinite(e->value).value_or(fallback);
}

bool EntryList::flag(QStringView name, bool fallback) const
{
    const Entry *e = find(name);
    if (!e) return fallback;
    return e->value.compare(u"true", Qt::CaseInsensitive) == 0 || e->value == u"1";
}

void EntryList::set(QStringView name, const QString &value)
{
    if (Entry *e = find(name)) e->value = value;
    else m_entries.push_back({.name = name.toString(), .value = value, .unit = {}, .type = {}, .descr = {}});
}

void EntryList::set(QStringView name, double value)
{
    set(name, QString::number(value, 'g', 17));
}

// ---- LoadFile -------------------------------------------------------------

std::optional<LoadFile> LoadFile::read(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
    {
        if (error) *error = f.errorString();
        return std::nullopt;
    }
    return parse(f.readAll(), error);
}

std::optional<LoadFile> LoadFile::parse(const QByteArray &xml, QString *error)
{
    QXmlStreamReader r(xml);
    LoadFile lf;
    bool found = false;

    if (!r.readNextStartElement() || (r.name() != u"ChamberSimReloaded" && r.name() != u"GordonsReloadingTool"))
    {
        if (error) *error = QCoreApplication::translate("csr::LoadFile", "Not a ChamberSim Reloaded or GRT load file");
        return std::nullopt;
    }
    lf.source = r.name() == u"ChamberSimReloaded" ? FileFormat::Reload : FileFormat::Original;
    const QStringView loadTag = lf.source == FileFormat::Reload ? u"load" : u"InnerBallistikInput";
    lf.appVersion = r.attributes().value(u"version"_s).toString();
    if (lf.source == FileFormat::Reload) lf.formatVersion = std::max(r.attributes().value(u"format"_s).toInt(), 1);

    while (r.readNextStartElement())
    {
        if (r.name() != loadTag)
        {
            r.skipCurrentElement();
            continue;
        }
        found = true;
        while (r.readNextStartElement())
        {
            const auto tag = r.name();
            if (tag == u"title")
            {
                lf.title = percentDecode(r.readElementText());
            }
            else if (tag == u"config")
            {
                lf.config.entries().push_back(readEntry(r.attributes()));
                r.skipCurrentElement();
            }
            else if (tag == u"caliber")
            {
                readList(r, lf.caliber, u"input");
            }
            else if (tag == u"caliberfile")
            {
                readList(r, lf.caliberFile, u"var");
            }
            else if (tag == u"gun")
            {
                readList(r, lf.gun, u"input");
            }
            else if (tag == u"projectile")
            {
                readList(r, lf.projectile, u"input");
            }
            else if (tag == u"propellant")
            {
                readList(r, lf.propellant, u"input");
            }
            else if (tag == u"shotshell")
            {
                readList(r, lf.caliber, u"input");
            }
            else if (tag == u"physical")
            {
                readList(r, lf.propellant, u"input");
            }
            else if (tag == u"appendix")
            {
                QByteArray inner;
                QXmlStreamWriter w(&inner);
                w.setAutoFormatting(true);
                w.setAutoFormattingIndent(2);
                copyChildren(r, w);
                lf.appendixXml = QString::fromUtf8(inner);
            }
            else
            {
                r.skipCurrentElement();
            }
        }
    }

    if (r.hasError())
    {
        if (error) *error = r.errorString();
        return std::nullopt;
    }
    if (!found)
    {
        if (error) *error = QCoreApplication::translate("csr::LoadFile", "The file contains no load data (<%1> is missing)").arg(loadTag);
        return std::nullopt;
    }
    return lf;
}

FileFormat formatForPath(const QString &path)
{
    return QFileInfo(path).suffix().compare(QLatin1String(kOriginalSuffix), Qt::CaseInsensitive) == 0 ? FileFormat::Original
                                                                                                      : FileFormat::Reload;
}

QByteArray LoadFile::toXml(FileFormat format) const
{
    const bool original = format == FileFormat::Original;
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(true);
    w.setAutoFormattingIndent(2);
    w.writeStartDocument(u"1.0"_s, true);
    if (original)
    {
        w.writeStartElement(u"GordonsReloadingTool"_s);
        if (!appVersion.isEmpty()) w.writeAttribute(u"version"_s, appVersion);
    }
    else
    {
        w.writeStartElement(u"ChamberSimReloaded"_s);
        w.writeAttribute(u"format"_s, QString::number(kLoadFormatVersion));
        if (const QString v = QCoreApplication::applicationVersion(); !v.isEmpty()) w.writeAttribute(u"version"_s, v);
    }
    w.writeStartElement(original ? u"InnerBallistikInput"_s : u"load"_s);
    w.writeTextElement(u"title"_s, percentEncode(title));
    for (const Entry &e : config.entries()) writeEntry(w, u"config"_s, e);
    writeList(w, u"caliber"_s, caliber, u"input"_s, [&](const Entry &e) { return !isShotPart(e) && !(original && isPrimerEntry(e)); });
    writeList(w, u"caliberfile"_s, caliberFile, u"var"_s);
    writeList(w, u"gun"_s, gun, u"input"_s);
    EntryList prj = projectile;
    if (original) prj.set(u"gfrictionUnlock"_s, u"true"_s);  // the original applies gfriction only when this is on; here it always applies
    writeList(w, u"projectile"_s, prj, u"input"_s, [&](const Entry &e) { return !(original && isMaterialEntry(e)); });
    writeList(w, u"propellant"_s, propellant, u"input"_s, std::not_fn(isPhysical));
    if (!original)
    {
        writeList(w, u"shotshell"_s, caliber, u"input"_s, isShotPart, true);
        writeList(w, u"physical"_s, propellant, u"input"_s, isPhysical, true);
    }
    w.writeStartElement(u"appendix"_s);
    if (!appendixXml.isEmpty())
    {
        // appendix content is already well-formed XML: splice it in verbatim
        QXmlStreamReader ar(u"<a>"_s + (original ? withoutIgnoredShots(appendixXml) : appendixXml) + u"</a>"_s);
        ar.readNextStartElement();
        copyChildren(ar, w);
    }
    w.writeEndElement();  // appendix
    w.writeEndElement();  // load
    w.writeEndElement();  // root
    w.writeEndDocument();
    return out;
}

bool LoadFile::write(const QString &path, QString *error) const
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(toXml(formatForPath(path))) < 0 || !f.commit())
    {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

bool hasGasLeakage(const LoadFile &load)
{
    return hasGroupWith(load.gun, u"leakagegroup", u"leakage");
}

bool hasCustomLadderSteps(const LoadFile &load)
{
    // an element, or (older files) an input with the encoded steps
    return hasGroupWith(load.propellant, u"laddersteps", u"var") || load.propellant.text(u"laddersteps").contains(u"mcstep");
}

void removeCustomLadderSteps(LoadFile &load)
{
    QByteArray kept;
    QXmlStreamWriter w(&kept);
    forEachElement(load.propellant.extraXml(),
                   [&](QXmlStreamReader &r)
                   {
                       if (isNamed(r.name(), u"laddersteps")) r.skipCurrentElement();
                       else copyElement(r, w);
                   });
    load.propellant.setExtraXml(QString::fromUtf8(kept));
    std::erase_if(load.propellant.entries(), [](const Entry &e) { return e.name == u"laddersteps"; });
}

}  // namespace csr
