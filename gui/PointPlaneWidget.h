#ifndef POINT_PLANE_WIDGET_H
#define POINT_PLANE_WIDGET_H

#include <QPointF>
#include <QVector>
#include <QWidget>

class PointPlaneWidget : public QWidget {
    Q_OBJECT

public:
    explicit PointPlaneWidget(QWidget *parent = nullptr);

    void setPoints(const QVector<QPointF> &points);
    const QVector<QPointF> &points() const { return m_points; }

    int selectedIndex() const { return m_selectedIndex; }
    void setSelectedIndex(int index);
    QVector<int> selectedIndices() const { return m_selectedIndices; }
    void setSelectedIndices(const QVector<int> &indices);

    void setSnapToGrid(bool snap);
    bool snapToGrid() const { return m_snapToGrid; }

    void setRange(double minCoord, double maxCoord);
    double minCoord() const { return m_minCoord; }
    double maxCoord() const { return m_maxCoord; }

    void removeSelected();
    void removeIndices(const QVector<int> &indices);
    void clearAll();

signals:
    void pointsChanged();
    void selectionChanged(int index);
    void cursorMoved(double x, double y);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QRectF plotRect() const;
    QPointF worldToScreen(const QPointF &world) const;
    QPointF screenToWorld(const QPointF &screen) const;
    QPointF clampAndSnap(const QPointF &world) const;
    int hitTestPoint(const QPointF &screenPos) const;
    bool isDuplicate(const QPointF &candidate, int ignoreIndex = -1) const;

    QVector<QPointF> m_points;
    QVector<int> m_selectedIndices;
    int m_selectedIndex = -1;
    int m_draggingIndex = -1;
    int m_hoveredIndex = -1;
    bool m_snapToGrid = false;
    double m_gridStep = 0.1;
    double m_minCoord = -1.0;
    double m_maxCoord = 1.0;
};

#endif // POINT_PLANE_WIDGET_H
