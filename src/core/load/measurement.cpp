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

#include "measurement.h"

#include "loadfile.h"

#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace csr
{

namespace
{

QString number(double v)
{
    return QString::number(v, 'g', 17);
}

RawAttributes rawAttributes(const QXmlStreamAttributes &a)
{
    RawAttributes out;
    out.reserve(static_cast<std::size_t>(a.size()));
    for (const QXmlStreamAttribute &x : a) out.emplace_back(x.qualifiedName().toString(), x.value().toString());
    return out;
}

QString attribute(const RawAttributes &a, QStringView name)
{
    const auto it = std::ranges::find_if(a, [&](const auto &p) { return p.first == name; });
    return it == a.end() ? QString() : it->second;
}

// Writes the attributes in their original order; `own` replaces values (and is appended where missing).
void writeAttributes(QXmlStreamWriter &w, const RawAttributes &raw, const RawAttributes &own)
{
    for (const auto &[name, value] : raw)
    {
        const auto it = std::ranges::find_if(own, [&](const auto &p) { return p.first == name; });
        w.writeAttribute(name, it == own.end() ? value : it->second);
    }
    for (const auto &[name, value] : own)
        if (std::ranges::none_of(raw, [&](const auto &p) { return p.first == name; })) w.writeAttribute(name, value);
}

// Copies the element the reader is positioned on (a StartElement) with everything inside it.
void copyElement(QXmlStreamReader &r, QXmlStreamWriter &w)
{
    int depth = 0;
    do
    {
        if (r.isStartElement()) ++depth;
        if (r.isEndElement()) --depth;
        w.writeCurrentToken(r);
        if (depth == 0) break;
    } while (!r.atEnd() && (r.readNext(), true));
}

MeasuredCharge readCharge(QXmlStreamReader &r)
{
    MeasuredCharge c;
    c.attributes = rawAttributes(r.attributes());
    c.name = percentDecode(attribute(c.attributes, u"name"));
    c.note = percentDecode(attribute(c.attributes, u"note"));
    c.charge_kg = attribute(c.attributes, u"value").toDouble();
    QXmlStreamWriter extra(&c.extraXml);
    while (r.readNextStartElement())
    {
        if (r.name() == u"shot")
        {
            const RawAttributes a = rawAttributes(r.attributes());
            c.shots.push_back({.name = percentDecode(attribute(a, u"name")),
                               .velocity_ms = attribute(a, u"velocity").toDouble(),
                               .pressure_bar = attribute(a, u"pressure").toDouble(),
                               .ignored = attribute(a, u"ignored") == u"true"});
            r.skipCurrentElement();
        }
        else
        {
            copyElement(r, extra);
        }
    }
    return c;
}

void writeBlock(QXmlStreamWriter &w, const Measurement &m)
{
    w.writeStartElement(u"Measurement"_s);
    // the optional attributes are written only while set
    RawAttributes raw = m.attributes;
    std::erase_if(raw, [](const auto &p)
                  { return p.first == u"ignored" || p.first == u"temperature" || p.first == u"airpressure" || p.first == u"humidity"; });
    RawAttributes own{{u"title"_s, percentEncode(m.title)}};
    if (m.ignored) own.emplace_back(u"ignored"_s, u"true"_s);
    if (m.temperature_c) own.emplace_back(u"temperature"_s, number(*m.temperature_c));
    if (m.airPressure_bar) own.emplace_back(u"airpressure"_s, number(*m.airPressure_bar));
    if (m.humidity_percent) own.emplace_back(u"humidity"_s, number(*m.humidity_percent));
    writeAttributes(w, raw, own);
    for (const MeasuredCharge &c : m.charges)
    {
        w.writeStartElement(u"charge"_s);
        writeAttributes(w, c.attributes,
                        {{u"name"_s, percentEncode(c.name)}, {u"note"_s, percentEncode(c.note)}, {u"value"_s, number(c.charge_kg)}});
        for (const Shot &s : c.shots)
        {
            w.writeEmptyElement(u"shot"_s);
            w.writeAttribute(u"name"_s, percentEncode(s.name));
            w.writeAttribute(u"velocity"_s, number(s.velocity_ms));
            w.writeAttribute(u"pressure"_s, number(s.pressure_bar));
            if (s.ignored) w.writeAttribute(u"ignored"_s, u"true"_s);
        }
        if (!c.extraXml.isEmpty())
        {
            QXmlStreamReader er(u"<x>"_s + c.extraXml + u"</x>"_s);
            er.readNextStartElement();  // <x>
            while (er.readNextStartElement()) copyElement(er, w);
        }
        w.writeEndElement();
    }
    w.writeEndElement();
}

}  // namespace

MeasuredCharge MeasuredCharge::create(const QString &name, double charge_g)
{
    MeasuredCharge c;
    c.name = name;
    c.setCharge_g(charge_g);
    c.attributes = {{u"name"_s, {}},
                    {u"showinreport"_s, u"true"_s},
                    {u"expanded"_s, u"true"_s},
                    {u"expandedstats"_s, u"false"_s},
                    {u"note"_s, {}},
                    {u"value"_s, {}},
                    {u"menu"_s, {}},
                    {u"menuvalue"_s, {}},
                    {u"menuunit"_s, u"m"_s},
                    {u"source"_s, {}},
                    {u"sourceoptions"_s, u"%7B%7D"_s}};
    return c;
}

ShotStatistics statistics(std::span<const double> values)
{
    ShotStatistics s;
    double sum = 0.0;
    for (double v : values)
    {
        if (!(v > 0.0)) continue;
        s.min = s.count == 0 ? v : std::min(s.min, v);
        s.max = s.count == 0 ? v : std::max(s.max, v);
        sum += v;
        ++s.count;
    }
    if (s.count == 0) return s;
    s.mean = sum / s.count;
    if (s.count > 1)
    {
        double sq = 0.0;
        for (double v : values)
            if (v > 0.0) sq += (v - s.mean) * (v - s.mean);
        s.sd = std::sqrt(sq / (s.count - 1));
    }
    return s;
}

ShotStatistics velocityStatistics(const MeasuredCharge &charge)
{
    std::vector<double> v;
    for (const Shot &s : charge.shots)
        if (!s.ignored) v.push_back(s.velocity_ms);
    return statistics(v);
}

ShotStatistics pressureStatistics(const MeasuredCharge &charge)
{
    std::vector<double> v;
    for (const Shot &s : charge.shots)
        if (!s.ignored) v.push_back(s.pressure_bar);
    return statistics(v);
}

std::vector<Measurement> readMeasurements(const QString &appendixXml)
{
    std::vector<Measurement> out;
    QXmlStreamReader r(u"<a>"_s + appendixXml + u"</a>"_s);
    if (!r.readNextStartElement()) return out;
    while (r.readNextStartElement())
    {
        if (r.name() != u"Measurement")
        {
            r.skipCurrentElement();
            continue;
        }
        Measurement m;
        m.attributes = rawAttributes(r.attributes());
        m.title = percentDecode(attribute(m.attributes, u"title"));
        m.ignored = attribute(m.attributes, u"ignored") == u"true";
        const auto optional = [&](QStringView name) -> std::optional<double>
        {
            bool ok = false;
            const double v = attribute(m.attributes, name).toDouble(&ok);
            return ok ? std::optional<double>(v) : std::nullopt;
        };
        m.temperature_c = optional(u"temperature");
        m.airPressure_bar = optional(u"airpressure");
        m.humidity_percent = optional(u"humidity");
        while (r.readNextStartElement())
        {
            if (r.name() == u"charge") m.charges.push_back(readCharge(r));
            else r.skipCurrentElement();
        }
        out.push_back(std::move(m));
    }
    return out;
}

QString writeMeasurements(const QString &appendixXml, std::span<const Measurement> series)
{
    QString out;
    QXmlStreamWriter w(&out);
    QXmlStreamReader r(u"<a>"_s + appendixXml + u"</a>"_s);
    std::size_t next = 0;  // the series that replaces the next <Measurement> block
    int lastIndex = 0;
    int depth = 0;
    while (!r.atEnd())
    {
        r.readNext();
        if (r.isStartDocument() || r.isEndDocument()) continue;
        if (r.isStartElement())
        {
            if (++depth == 1) continue;  // the wrapper
            if (depth == 2) lastIndex = std::max(lastIndex, r.attributes().value(u"index"_s).toInt());
            if (depth == 2 && r.name() == u"Measurement")
            {
                if (next < series.size()) writeBlock(w, series[next]);
                ++next;  // blocks beyond the given series were removed
                r.skipCurrentElement();
                --depth;
                continue;
            }
        }
        else if (r.isEndElement())
        {
            if (--depth == 0) continue;
        }
        w.writeCurrentToken(r);
    }
    for (; next < series.size(); ++next)
    {
        Measurement added = series[next];
        if (attribute(added.attributes, u"index").isEmpty())
            added.attributes.insert(added.attributes.begin(), {u"index"_s, QString::number(++lastIndex)});
        if (attribute(added.attributes, u"showinreport").isEmpty()) added.attributes.emplace_back(u"showinreport"_s, u"true"_s);
        if (!out.trimmed().isEmpty() && !out.endsWith(u'\n')) out += u'\n';
        writeBlock(w, added);
    }
    return out;
}

std::optional<Measurement> readMeasurement(const QString &appendixXml)
{
    auto all = readMeasurements(appendixXml);
    if (all.empty()) return std::nullopt;
    return std::move(all.front());
}

QString writeMeasurement(const QString &appendixXml, const Measurement &m)
{
    auto all = readMeasurements(appendixXml);
    if (all.empty()) all.push_back(m);
    else all.front() = m;
    return writeMeasurements(appendixXml, all);
}

QString withoutIgnoredShots(const QString &appendixXml)
{
    std::vector<Measurement> series = readMeasurements(appendixXml);
    bool any = std::erase_if(series, [](const Measurement &m) { return m.ignored; }) > 0;
    for (Measurement &m : series)
        for (MeasuredCharge &c : m.charges) any |= std::erase_if(c.shots, [](const Shot &s) { return s.ignored; }) > 0;
    return any ? writeMeasurements(appendixXml, series) : appendixXml;
}

}  // namespace csr
