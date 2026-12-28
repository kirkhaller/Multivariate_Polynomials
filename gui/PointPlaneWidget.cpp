#include "PointPlaneWidget.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace {
constexpr double kHitRadiusPx = 10.0;
constexpr double kDupTolerance = 1e-6;
constexpr int kMarginLeft = 48;
constexpr int kMarginRight = 24;
constexpr int kMarginTop = 24;
constexpr int kMarginBottom = 40;
} // namespace

PointPlaneWidget::PointPlaneWidget(QWidget *parent)
    : QWidget(parent) {
    setMinimumSize(340, 340);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void PointPlaneWidget::setPoints(const QVector<QPointF> &points) {
    m_points = points;
    m_selectedIndex = -1;
    m_selectedIndices.clear();
    m_draggingIndex = -1;
    m_hoveredIndex = -1;
    emit selectionChanged(m_selectedIndex);
    emit pointsChanged();
    update();
}

void PointPlaneWidget::setSelectedIndex(int index) {
    if (index < -1 || index >= m_points.size()) {
        index = -1;
    }
    const QVector<int> next = (index >= 0) ? QVector<int>{index} : QVector<int>{};
    if (m_selectedIndex != index || m_selectedIndices != next) {
        m_selectedIndex = index;
        m_selectedIndices = next;
        emit selectionChanged(m_selectedIndex);
        update();
    }
}

void PointPlaneWidget::setSelectedIndices(const QVector<int> &indices) {
    QVector<int> filtered;
    for (int idx : indices) {
        if (idx >= 0 && idx < m_points.size() && !filtered.contains(idx)) {
            filtered.append(idx);
        }
    }
    std::sort(filtered.begin(), filtered.end());
    m_selectedIndices = filtered;
    m_selectedIndex = filtered.isEmpty() ? -1 : filtered.last();
    update();
}

void PointPlaneWidget::setSnapToGrid(bool snap) {
    m_snapToGrid = snap;
    update();
}

void PointPlaneWidget::setRange(double minCoord, double maxCoord) {
    if (maxCoord <= minCoord) {
        return;
    }
    m_minCoord = minCoord;
    m_maxCoord = maxCoord;
    update();
}

void PointPlaneWidget::removeSelected() {
    if (!m_selectedIndices.isEmpty()) {
        removeIndices(m_selectedIndices);
    } else if (m_selectedIndex >= 0 && m_selectedIndex < m_points.size()) {
        removeIndices({m_selectedIndex});
    }
}

void PointPlaneWidget::removeIndices(const QVector<int> &indices) {
    if (indices.isEmpty()) {
        return;
    }
    QVector<int> sorted = indices;
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    bool changed = false;
    for (int idx : sorted) {
        if (idx >= 0 && idx < m_points.size()) {
            m_points.removeAt(idx);
            changed = true;
        }
    }
    if (changed) {
        m_selectedIndex = -1;
        m_selectedIndices.clear();
        m_draggingIndex = -1;
        m_hoveredIndex = -1;
        emit selectionChanged(m_selectedIndex);
        emit pointsChanged();
        update();
    }
}

void PointPlaneWidget::clearAll() {
    if (m_points.isEmpty()) {
        return;
    }
    m_points.clear();
    m_selectedIndex = -1;
    m_selectedIndices.clear();
    m_draggingIndex = -1;
    m_hoveredIndex = -1;
    emit selectionChanged(m_selectedIndex);
    emit pointsChanged();
    update();
}

QRectF PointPlaneWidget::plotRect() const {
    const double availW = width() - kMarginLeft - kMarginRight;
    const double availH = height() - kMarginTop - kMarginBottom;
    const double side = std::max(50.0, std::min(availW, availH));
    const double left = kMarginLeft + (availW - side) * 0.5;
    const double top = kMarginTop + (availH - side) * 0.5;
    return QRectF(left, top, side, side);
}

QPointF PointPlaneWidget::worldToScreen(const QPointF &world) const {
    const QRectF r = plotRect();
    const double span = m_maxCoord - m_minCoord;
    const double sx = r.left() + ((world.x() - m_minCoord) / span) * r.width();
    const double sy = r.bottom() - ((world.y() - m_minCoord) / span) * r.height();
    return QPointF(sx, sy);
}

QPointF PointPlaneWidget::screenToWorld(const QPointF &screen) const {
    const QRectF r = plotRect();
    const double span = m_maxCoord - m_minCoord;
    const double wx = m_minCoord + ((screen.x() - r.left()) / r.width()) * span;
    const double wy = m_minCoord + ((r.bottom() - screen.y()) / r.height()) * span;
    return QPointF(wx, wy);
}

QPointF PointPlaneWidget::clampAndSnap(const QPointF &world) const {
    double x = std::clamp(world.x(), m_minCoord, m_maxCoord);
    double y = std::clamp(world.y(), m_minCoord, m_maxCoord);
    if (m_snapToGrid) {
        x = std::round(x / m_gridStep) * m_gridStep;
        y = std::round(y / m_gridStep) * m_gridStep;
        x = std::clamp(x, m_minCoord, m_maxCoord);
        y = std::clamp(y, m_minCoord, m_maxCoord);
    }
    return QPointF(x, y);
}

int PointPlaneWidget::hitTestPoint(const QPointF &screenPos) const {
    int bestIndex = -1;
    double bestDist = kHitRadiusPx;
    for (int i = 0; i < m_points.size(); ++i) {
        const QPointF sp = worldToScreen(m_points[i]);
        const double dx = sp.x() - screenPos.x();
        const double dy = sp.y() - screenPos.y();
        const double d = std::hypot(dx, dy);
        if (d <= bestDist) {
            bestDist = d;
            bestIndex = i;
        }
    }
    return bestIndex;
}

bool PointPlaneWidget::isDuplicate(const QPointF &candidate, int ignoreIndex) const {
    for (int i = 0; i < m_points.size(); ++i) {
        if (i == ignoreIndex) {
            continue;
        }
        const double dx = m_points[i].x() - candidate.x();
        const double dy = m_points[i].y() - candidate.y();
        if (std::hypot(dx, dy) < kDupTolerance) {
            return true;
        }
    }
    return false;
}

void PointPlaneWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.fillRect(rect(), palette().window());

    const QRectF r = plotRect();
    // Plot background
    p.fillRect(r, QColor(252, 253, 255));

    // Minor grid
    const double minorStep = 0.25;
    p.setPen(QPen(QColor(232, 236, 242), 1.0));
    for (double v = std::ceil(m_minCoord / minorStep) * minorStep; v <= m_maxCoord + 1e-9; v += minorStep) {
        const QPointF p1 = worldToScreen(QPointF(v, m_minCoord));
        const QPointF p2 = worldToScreen(QPointF(v, m_maxCoord));
        p.drawLine(p1, p2);

        const QPointF q1 = worldToScreen(QPointF(m_minCoord, v));
        const QPointF q2 = worldToScreen(QPointF(m_maxCoord, v));
        p.drawLine(q1, q2);
    }

    // Major ticks / axes
    p.setPen(QPen(QColor(150, 160, 175), 1.4));
    if (m_minCoord <= 0.0 && m_maxCoord >= 0.0) {
        p.drawLine(worldToScreen(QPointF(0.0, m_minCoord)), worldToScreen(QPointF(0.0, m_maxCoord)));
        p.drawLine(worldToScreen(QPointF(m_minCoord, 0.0)), worldToScreen(QPointF(m_maxCoord, 0.0)));
    }

    // Border
    p.setPen(QPen(QColor(120, 130, 145), 1.2));
    p.drawRect(r);

    // Axis labels & ticks
    p.setPen(QColor(60, 68, 80));
    QFont tickFont = p.font();
    tickFont.setPointSize(9);
    p.setFont(tickFont);

    const double tickStep = 0.5;
    for (double v = std::ceil(m_minCoord / tickStep) * tickStep; v <= m_maxCoord + 1e-9; v += tickStep) {
        const QString label = QString::number(std::abs(v) < 1e-9 ? 0.0 : v, 'g', 3);
        const QPointF bx = worldToScreen(QPointF(v, m_minCoord));
        p.drawLine(QPointF(bx.x(), r.bottom()), QPointF(bx.x(), r.bottom() + 4));
        p.drawText(QRectF(bx.x() - 22, r.bottom() + 5, 44, 16), Qt::AlignHCenter | Qt::AlignTop, label);

        const QPointF ly = worldToScreen(QPointF(m_minCoord, v));
        p.drawLine(QPointF(r.left() - 4, ly.y()), QPointF(r.left(), ly.y()));
        p.drawText(QRectF(r.left() - 44, ly.y() - 8, 38, 16), Qt::AlignRight | Qt::AlignVCenter, label);
    }

    // Axis titles
    QFont axisFont = p.font();
    axisFont.setBold(true);
    p.setFont(axisFont);
    p.drawText(QRectF(r.left(), r.bottom() + 22, r.width(), 16), Qt::AlignHCenter | Qt::AlignTop, "x");
    p.drawText(QRectF(4, r.top() - 18, 32, 16), Qt::AlignLeft | Qt::AlignBottom, "y");

    // Points
    QFont idxFont = p.font();
    idxFont.setPointSize(8);
    idxFont.setBold(true);
    p.setFont(idxFont);

    for (int i = 0; i < m_points.size(); ++i) {
        const QPointF sp = worldToScreen(m_points[i]);
        const bool selected = (i == m_selectedIndex) || m_selectedIndices.contains(i);
        const bool hovered = (i == m_hoveredIndex);

        if (selected) {
            p.setPen(QPen(QColor(220, 70, 50), 2.2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(sp, 10.5, 10.5);
        } else if (hovered) {
            p.setPen(QPen(QColor(40, 110, 200), 1.6));
            p.setBrush(QColor(40, 110, 200, 30));
            p.drawEllipse(sp, 9.5, 9.5);
        }

        p.setPen(QPen(Qt::white, 1.5));
        p.setBrush(selected ? QColor(220, 70, 50) : QColor(30, 95, 185));
        p.drawEllipse(sp, 6.0, 6.0);

        // Point index label
        p.setPen(QColor(40, 48, 60));
        p.drawText(sp + QPointF(9, -6), QString::number(i + 1));
    }

    if (m_points.isEmpty()) {
        p.setPen(QColor(135, 145, 160));
        QFont hintFont = p.font();
        hintFont.setPointSize(11);
        hintFont.setBold(false);
        p.setFont(hintFont);
        p.drawText(r, Qt::AlignCenter,
                   "Left-click to add points\nDrag to move • Right-click to remove");
    }
}

void PointPlaneWidget::mousePressEvent(QMouseEvent *event) {
    setFocus();
    const QPointF pos = event->position();
    const int hit = hitTestPoint(pos);

    if (event->button() == Qt::RightButton) {
        if (hit >= 0) {
            removeIndices({hit});
        }
        return;
    }

    if (event->button() == Qt::LeftButton) {
        if (hit >= 0) {
            m_selectedIndex = hit;
            m_selectedIndices = {hit};
            m_draggingIndex = hit;
            emit selectionChanged(m_selectedIndex);
            update();
        } else if (plotRect().contains(pos)) {
            const QPointF wp = clampAndSnap(screenToWorld(pos));
            if (!isDuplicate(wp)) {
                m_points.append(wp);
                m_selectedIndex = m_points.size() - 1;
                m_selectedIndices = {m_selectedIndex};
                m_draggingIndex = m_selectedIndex;
                emit selectionChanged(m_selectedIndex);
                emit pointsChanged();
                update();
            }
        }
    }
}

void PointPlaneWidget::mouseMoveEvent(QMouseEvent *event) {
    const QPointF pos = event->position();
    const QPointF world = clampAndSnap(screenToWorld(pos));
    emit cursorMoved(world.x(), world.y());

    if (m_draggingIndex >= 0 && m_draggingIndex < m_points.size()) {
        if (!isDuplicate(world, m_draggingIndex)) {
            m_points[m_draggingIndex] = world;
            emit pointsChanged();
            update();
        }
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    const int hit = hitTestPoint(pos);
    if (hit != m_hoveredIndex) {
        m_hoveredIndex = hit;
        update();
    }
    setCursor(hit >= 0 ? Qt::OpenHandCursor : (plotRect().contains(pos) ? Qt::CrossCursor : Qt::ArrowCursor));
}

void PointPlaneWidget::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && m_draggingIndex >= 0) {
        m_draggingIndex = -1;
        setCursor(hitTestPoint(event->position()) >= 0 ? Qt::OpenHandCursor : Qt::CrossCursor);
    }
}

void PointPlaneWidget::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        removeSelected();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
