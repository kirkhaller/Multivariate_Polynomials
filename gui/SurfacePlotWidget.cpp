#include "SurfacePlotWidget.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double kPi = 3.14159265358979323846;

QColor lerpColor(const QColor &a, const QColor &b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    return QColor(
        static_cast<int>(a.red() + (b.red() - a.red()) * t),
        static_cast<int>(a.green() + (b.green() - a.green()) * t),
        static_cast<int>(a.blue() + (b.blue() - a.blue()) * t),
        static_cast<int>(a.alpha() + (b.alpha() - a.alpha()) * t));
}
} // namespace

SurfacePlotWidget::SurfacePlotWidget(QWidget *parent)
    : QWidget(parent) {
    setMinimumSize(420, 380);
    setMouseTracking(true);
}

void SurfacePlotWidget::setSurfaceFunction(std::function<double(double, double)> fn,
                                           const QString &title,
                                           double minCoord,
                                           double maxCoord) {
    if (!fn) {
        clearSurface();
        return;
    }
    SurfaceSpec spec;
    spec.fn = std::move(fn);
    spec.label = title;
    spec.color = QColor(42, 102, 188, 220);
    setSurfaces({spec}, minCoord, maxCoord);
}

void SurfacePlotWidget::setSurfaces(const QVector<SurfaceSpec> &surfaces,
                                    double minCoord,
                                    double maxCoord) {
    m_minCoord = minCoord;
    m_maxCoord = maxCoord;
    m_surfaces.clear();
    m_surfaces.reserve(surfaces.size());

    for (const SurfaceSpec &spec : surfaces) {
        if (!spec.fn) {
            continue;
        }
        SurfaceData data;
        data.fn = spec.fn;
        data.label = spec.label;
        data.color = spec.color;
        data.hasHighlightPoint = spec.hasHighlightPoint;
        data.highlightPoint = spec.highlightPoint;
        m_surfaces.append(std::move(data));
    }

    if (m_surfaces.isEmpty()) {
        m_minZ = -1.0;
        m_maxZ = 1.0;
        m_maxAbsValue = 0.0;
        emit surfaceStatsChanged();
        update();
        return;
    }

    rebuildGrids();
    update();
}

void SurfacePlotWidget::clearSurface(const QString &message) {
    m_surfaces.clear();
    m_minZ = -1.0;
    m_maxZ = 1.0;
    m_maxAbsValue = 0.0;
    if (!message.isEmpty()) {
        m_emptyMessage = message;
    }
    emit surfaceStatsChanged();
    update();
}

void SurfacePlotWidget::setInterpolationPoints(const QVector<QPointF> &points) {
    m_points = points;
    update();
}

void SurfacePlotWidget::setResolution(int resolution) {
    resolution = std::clamp(resolution, 10, 80);
    if (m_resolution != resolution) {
        m_resolution = resolution;
        if (!m_surfaces.isEmpty()) {
            rebuildGrids();
        }
        update();
    }
}

void SurfacePlotWidget::setShowWireframe(bool show) {
    m_showWireframe = show;
    update();
}

void SurfacePlotWidget::setShowZeroPlane(bool show) {
    m_showZeroPlane = show;
    update();
}

void SurfacePlotWidget::setShowPoints(bool show) {
    m_showPoints = show;
    update();
}

void SurfacePlotWidget::resetCamera() {
    m_azimuthDeg = -42.0;
    m_elevationDeg = 28.0;
    m_zoom = 1.0;
    update();
}

void SurfacePlotWidget::rebuildGrids() {
    if (m_surfaces.isEmpty()) {
        return;
    }

    const int n = m_resolution + 1;
    double minZ = std::numeric_limits<double>::infinity();
    double maxZ = -std::numeric_limits<double>::infinity();
    const double span = m_maxCoord - m_minCoord;

    for (SurfaceData &surface : m_surfaces) {
        surface.gridZ.resize(n * n);
        for (int iy = 0; iy < n; ++iy) {
            const double y = m_minCoord + (span * iy) / m_resolution;
            for (int ix = 0; ix < n; ++ix) {
                const double x = m_minCoord + (span * ix) / m_resolution;
                double z = surface.fn(x, y);
                if (!std::isfinite(z)) {
                    z = 0.0;
                }
                surface.gridZ[iy * n + ix] = z;
                minZ = std::min(minZ, z);
                maxZ = std::max(maxZ, z);
            }
        }
    }

    if (!std::isfinite(minZ) || !std::isfinite(maxZ)) {
        minZ = -1.0;
        maxZ = 1.0;
    }
    m_minZ = minZ;
    m_maxZ = maxZ;
    m_maxAbsValue = std::max(std::abs(minZ), std::abs(maxZ));
    emit surfaceStatsChanged();
}

SurfacePlotWidget::Projected SurfacePlotWidget::project(const Vec3 &v,
                                                        double zScale,
                                                        const QPointF &center,
                                                        double scalePx) const {
    const double halfSpan = 0.5 * (m_maxCoord - m_minCoord);
    const double mid = 0.5 * (m_maxCoord + m_minCoord);
    const double nx = (v.x - mid) / std::max(halfSpan, 1e-9);
    const double ny = (v.y - mid) / std::max(halfSpan, 1e-9);
    const double nz = v.z * zScale;

    const double az = m_azimuthDeg * kPi / 180.0;
    const double el = m_elevationDeg * kPi / 180.0;
    const double cosA = std::cos(az);
    const double sinA = std::sin(az);
    const double cosE = std::cos(el);
    const double sinE = std::sin(el);

    const double rx = nx * cosA - ny * sinA;
    const double ry = nx * sinA + ny * cosA;
    const double rz = nz;

    const double screenX = rx;
    const double depth = ry * cosE - rz * sinE;
    const double screenY = ry * sinE + rz * cosE;

    const double camDist = 5.2;
    const double persp = camDist / (camDist - depth);

    return {
        QPointF(center.x() + screenX * scalePx * persp,
                center.y() - screenY * scalePx * persp),
        depth
    };
}

QColor SurfacePlotWidget::divergingColorForValue(double z) const {
    const double maxAbs = std::max(m_maxAbsValue, 1e-12);
    const double t = std::clamp(z / maxAbs, -1.0, 1.0);
    const QColor neg(42, 102, 188, 225);
    const QColor zero(240, 243, 247, 225);
    const QColor pos(208, 68, 52, 225);
    if (t < 0.0) {
        return lerpColor(zero, neg, -t);
    }
    return lerpColor(zero, pos, t);
}

void SurfacePlotWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(248, 250, 252));

    if (m_surfaces.isEmpty()) {
        p.setPen(QColor(135, 145, 160));
        QFont hintFont = p.font();
        hintFont.setPointSize(11);
        hintFont.setBold(false);
        p.setFont(hintFont);
        p.drawText(rect(), Qt::AlignCenter, m_emptyMessage);
        return;
    }

    const bool multiMode = (m_surfaces.size() > 1);

    // Title / legend
    if (!multiMode) {
        QFont titleFont = p.font();
        titleFont.setBold(true);
        titleFont.setPointSize(11);
        p.setFont(titleFont);
        p.setPen(QColor(35, 42, 54));
        p.drawText(QRectF(14, 8, width() - 100, 24),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   m_surfaces.front().label);
    } else {
        QFont legendFont = p.font();
        legendFont.setPointSize(9);
        legendFont.setBold(true);
        p.setFont(legendFont);

        const int maxShown = std::min(static_cast<int>(m_surfaces.size()), 8);
        const int lineH = 17;
        const int boxW = 240;
        const int boxH = 12 + maxShown * lineH + (m_surfaces.size() > maxShown ? lineH : 0);
        p.setPen(QPen(QColor(195, 204, 216), 1.0));
        p.setBrush(QColor(255, 255, 255, 215));
        p.drawRoundedRect(QRectF(12, 10, boxW, boxH), 5, 5);

        for (int i = 0; i < maxShown; ++i) {
            const double y = 16 + i * lineH;
            QColor sw = m_surfaces[i].color;
            sw.setAlpha(235);
            p.setPen(QPen(sw.darker(120), 0.8));
            p.setBrush(sw);
            p.drawRect(QRectF(20, y + 2, 11, 11));
            p.setPen(QColor(40, 48, 60));
            p.drawText(QRectF(38, y, boxW - 46, lineH),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       m_surfaces[i].label);
        }
        if (m_surfaces.size() > maxShown) {
            p.setPen(QColor(100, 112, 128));
            p.drawText(QRectF(20, 16 + maxShown * lineH, boxW - 28, lineH),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       QString("... +%1 more").arg(m_surfaces.size() - maxShown));
        }
    }

    const QPointF center(width() * 0.47, height() * 0.54);
    const double scalePx = std::min(width() - 95, height() - 70) * 0.34 * m_zoom;
    const double maxAbs = (m_maxAbsValue > 1e-12) ? m_maxAbsValue : 1.0;
    const double zScale = 0.82 / maxAbs;

    auto drawLine3D = [&](const Vec3 &a, const Vec3 &b, const QPen &pen) {
        const auto pa = project(a, zScale, center, scalePx);
        const auto pb = project(b, zScale, center, scalePx);
        p.setPen(pen);
        p.drawLine(pa.pt, pb.pt);
    };

    const double lo = m_minCoord;
    const double hi = m_maxCoord;
    const double zLo = -maxAbs;
    const double zHi = maxAbs;

    if (m_showZeroPlane) {
        QPolygonF zeroPoly;
        zeroPoly << project({lo, lo, 0.0}, zScale, center, scalePx).pt
                 << project({hi, lo, 0.0}, zScale, center, scalePx).pt
                 << project({hi, hi, 0.0}, zScale, center, scalePx).pt
                 << project({lo, hi, 0.0}, zScale, center, scalePx).pt;
        p.setPen(QPen(QColor(120, 130, 145, 120), 1.0, Qt::DashLine));
        p.setBrush(QColor(170, 185, 205, 42));
        p.drawPolygon(zeroPoly);
    }

    const QPen axisPen(QColor(115, 125, 140), 1.1);
    drawLine3D({lo, lo, zLo}, {hi, lo, zLo}, axisPen);
    drawLine3D({lo, lo, zLo}, {lo, hi, zLo}, axisPen);
    drawLine3D({lo, hi, zLo}, {hi, hi, zLo}, QPen(QColor(180, 188, 198), 0.9));
    drawLine3D({hi, lo, zLo}, {hi, hi, zLo}, QPen(QColor(180, 188, 198), 0.9));
    drawLine3D({lo, lo, zLo}, {lo, lo, zHi}, axisPen);

    QFont labelFont = p.font();
    labelFont.setPointSize(9);
    labelFont.setBold(true);
    p.setFont(labelFont);
    p.setPen(QColor(60, 68, 82));
    p.drawText(project({hi + 0.14, lo, zLo}, zScale, center, scalePx).pt, "x");
    p.drawText(project({lo, hi + 0.14, zLo}, zScale, center, scalePx).pt, "y");
    p.drawText(project({lo, lo, zHi * 1.12}, zScale, center, scalePx).pt, "p(x,y)");

    struct Quad {
        QPolygonF poly;
        double avgDepth = 0.0;
        double avgZ = 0.0;
        int surfaceIdx = 0;
    };

    const int n = m_resolution + 1;
    const double span = m_maxCoord - m_minCoord;
    QVector<Quad> quads;
    quads.reserve(m_surfaces.size() * m_resolution * m_resolution);
    QVector<Projected> projGrid(n * n);

    for (int s = 0; s < m_surfaces.size(); ++s) {
        const SurfaceData &surface = m_surfaces[s];
        for (int iy = 0; iy < n; ++iy) {
            const double y = m_minCoord + (span * iy) / m_resolution;
            for (int ix = 0; ix < n; ++ix) {
                const double x = m_minCoord + (span * ix) / m_resolution;
                const double z = surface.gridZ[iy * n + ix];
                projGrid[iy * n + ix] = project({x, y, z}, zScale, center, scalePx);
            }
        }

        for (int iy = 0; iy < m_resolution; ++iy) {
            for (int ix = 0; ix < m_resolution; ++ix) {
                const int i00 = iy * n + ix;
                const int i10 = iy * n + (ix + 1);
                const int i11 = (iy + 1) * n + (ix + 1);
                const int i01 = (iy + 1) * n + ix;

                Quad q;
                q.poly << projGrid[i00].pt
                       << projGrid[i10].pt
                       << projGrid[i11].pt
                       << projGrid[i01].pt;
                q.avgDepth = 0.25 * (projGrid[i00].depth + projGrid[i10].depth +
                                     projGrid[i11].depth + projGrid[i01].depth);
                q.avgZ = 0.25 * (surface.gridZ[i00] + surface.gridZ[i10] +
                                 surface.gridZ[i11] + surface.gridZ[i01]);
                q.surfaceIdx = s;
                quads.append(std::move(q));
            }
        }
    }

    std::sort(quads.begin(), quads.end(), [](const Quad &a, const Quad &b) {
        return a.avgDepth < b.avgDepth;
    });

    const QPen singleWirePen(QColor(45, 55, 70, 58), 0.65);
    for (const Quad &q : quads) {
        QColor fill;
        if (!multiMode) {
            fill = divergingColorForValue(q.avgZ);
            p.setBrush(fill);
            p.setPen(m_showWireframe ? singleWirePen : QPen(fill, 0.5));
        } else {
            const QColor base = m_surfaces[q.surfaceIdx].color;
            // Subtle height-based shading while preserving distinct surface hue
            const double t = std::clamp(q.avgZ / maxAbs, -1.0, 1.0);
            fill = (t >= 0.0)
                       ? lerpColor(base, QColor(255, 255, 255, 165), 0.28 * t)
                       : lerpColor(base, QColor(20, 26, 36, 175), 0.28 * (-t));
            fill.setAlpha(155);
            QColor edge = base.darker(135);
            edge.setAlpha(75);
            p.setBrush(fill);
            p.setPen(m_showWireframe ? QPen(edge, 0.6) : QPen(fill, 0.4));
        }
        p.drawPolygon(q.poly);
    }

    if (m_showPoints) {
        for (const QPointF &pt : m_points) {
            const Projected pr = project({pt.x(), pt.y(), 0.0}, zScale, center, scalePx);
            p.setPen(QPen(Qt::white, 1.4));
            p.setBrush(QColor(20, 30, 48));
            p.drawEllipse(pr.pt, 4.5, 4.5);
        }

        // For Lagrange surfaces, draw a vertical stem from z=0 to z=1 at the selected point.
        for (const SurfaceData &surface : m_surfaces) {
            if (!surface.hasHighlightPoint) {
                continue;
            }
            const QPointF &hp = surface.highlightPoint;
            const double hz = surface.fn ? surface.fn(hp.x(), hp.y()) : 1.0;
            const Projected p0 = project({hp.x(), hp.y(), 0.0}, zScale, center, scalePx);
            const Projected p1 = project({hp.x(), hp.y(), hz}, zScale, center, scalePx);
            QColor accent = multiMode ? surface.color : QColor(208, 68, 52);
            accent.setAlpha(240);
            p.setPen(QPen(accent.darker(120), 1.8, Qt::DashLine));
            p.drawLine(p0.pt, p1.pt);
            p.setPen(QPen(Qt::white, 1.6));
            p.setBrush(accent);
            p.drawEllipse(p1.pt, 5.5, 5.5);
            p.setPen(accent.darker(140));
            p.drawText(p1.pt + QPointF(8, -5), QString::number(hz, 'g', 3));
        }
    }

    // Colorbar legend (single-surface diverging mode) or z-range scale (multi-surface)
    const double barW = 14.0;
    const double barH = std::min(220.0, height() - 90.0);
    const double barX = width() - 68.0;
    const double barY = (height() - barH) * 0.5;
    if (!multiMode) {
        QLinearGradient grad(barX, barY, barX, barY + barH);
        grad.setColorAt(0.0, divergingColorForValue(maxAbs));
        grad.setColorAt(0.5, divergingColorForValue(0.0));
        grad.setColorAt(1.0, divergingColorForValue(-maxAbs));
        p.setPen(QPen(QColor(110, 120, 135), 1.0));
        p.setBrush(grad);
        p.drawRect(QRectF(barX, barY, barW, barH));
    }

    QFont barFont = p.font();
    barFont.setPointSize(8);
    barFont.setBold(false);
    p.setFont(barFont);
    p.setPen(QColor(55, 62, 74));
    p.drawText(QRectF(barX + barW + 4, barY - 7, 50, 14),
               Qt::AlignLeft | Qt::AlignVCenter, QString::number(maxAbs, 'g', 3));
    p.drawText(QRectF(barX + barW + 4, barY + barH * 0.5 - 7, 50, 14),
               Qt::AlignLeft | Qt::AlignVCenter, "0");
    p.drawText(QRectF(barX + barW + 4, barY + barH - 7, 50, 14),
               Qt::AlignLeft | Qt::AlignVCenter, QString::number(-maxAbs, 'g', 3));

    p.setPen(QColor(125, 135, 150));
    p.drawText(QRectF(14, height() - 22, width() - 28, 16),
               Qt::AlignLeft | Qt::AlignVCenter,
               "Drag to orbit • Scroll to zoom");
}

void SurfacePlotWidget::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_orbiting = true;
        m_lastMousePos = event->position();
        setCursor(Qt::ClosedHandCursor);
    }
}

void SurfacePlotWidget::mouseMoveEvent(QMouseEvent *event) {
    if (m_orbiting) {
        const QPointF delta = event->position() - m_lastMousePos;
        m_lastMousePos = event->position();
        m_azimuthDeg += delta.x() * 0.55;
        m_elevationDeg = std::clamp(m_elevationDeg + delta.y() * 0.45, -80.0, 80.0);
        update();
    } else {
        setCursor(Qt::OpenHandCursor);
    }
}

void SurfacePlotWidget::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_orbiting = false;
        setCursor(Qt::OpenHandCursor);
    }
}

void SurfacePlotWidget::wheelEvent(QWheelEvent *event) {
    const double delta = event->angleDelta().y();
    if (delta > 0) {
        m_zoom = std::min(2.6, m_zoom * 1.1);
    } else if (delta < 0) {
        m_zoom = std::max(0.45, m_zoom / 1.1);
    }
    update();
}
