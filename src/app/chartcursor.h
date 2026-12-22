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

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QList>
#include <QPainter>
#include <QPalette>
#include <QRectF>
#include <QString>

#include <algorithm>

// The cursor of the charts: a line at the mouse, a dot on each curve and a box with the values.
namespace chartcursor
{

struct Line
{
    QString text;
    QColor color;
};

inline void drawLine(QPainter &p, const QRectF &plot, double x, const QPalette &palette)
{
    QColor color = palette.color(QPalette::Text);
    color.setAlpha(140);
    p.setPen(QPen(color, 1.0, Qt::DashLine));
    p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
}

inline void drawDot(QPainter &p, const QPointF &center, const QColor &color, const QPalette &palette)
{
    p.setPen(QPen(palette.color(QPalette::Base), 1.5));
    p.setBrush(color);
    p.drawEllipse(center, 4.0, 4.0);
}

// Right of the line at `x`, on its left near the right edge of the plot.
inline void drawBox(QPainter &p, const QRectF &plot, double x, const QList<Line> &lines, QFont font, const QPalette &palette)
{
    font.setPointSizeF(font.pointSizeF() * 0.9);
    p.setFont(font);
    const QFontMetricsF fm(font);
    double w = 0.0;
    for (const Line &l : lines) w = std::max(w, fm.horizontalAdvance(l.text));
    const double pad = 6.0;
    QRectF box(x + 10.0, plot.top() + 6.0, w + 2 * pad, static_cast<double>(lines.size()) * fm.height() + 2 * pad);
    if (box.right() > plot.right()) box.moveRight(x - 10.0);
    QColor background = palette.color(QPalette::Base);
    background.setAlpha(230);
    p.setPen(QPen(palette.color(QPalette::PlaceholderText), 1.0));
    p.setBrush(background);
    p.drawRoundedRect(box, 4.0, 4.0);
    double y = box.top() + pad + fm.ascent();
    for (const Line &l : lines)
    {
        p.setPen(l.color);
        p.drawText(QPointF(box.left() + pad, y), l.text);
        y += fm.height();
    }
}

}  // namespace chartcursor
