#ifndef SURFACE_PLOT_WIDGET_H
#define SURFACE_PLOT_WIDGET_H

#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>

class SurfacePlotWidget : public QWidget {
    Q_OBJECT

public:
    explicit SurfacePlotWidget(QWidget *parent = nullptr);

    void setSurfaceFunction(std::function<double(double, double)> fn,
                            const QString &title,
                            double minCoord = -1.0,
                            double maxCoord = 1.0);
    void clearSurface(const QString &message = QString());

    void setInterpolationPoints(const QVector<QPointF> &points);
    void setResolution(int resolution);
    void setShowWireframe(bool show);
    void setShowZeroPlane(bool show);
    void setShowPoints(bool show);
    void resetCamera();

    double maxAbsValue() const { return m_maxAbsValue; }
    double minZ() const { return m_minZ; }
    double maxZ() const { return m_maxZ; }
    bool hasSurface() const { return m_hasSurface; }

signals:
    void surfaceStatsChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    struct Vec3 {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
    };

    struct Projected {
        QPointF pt;
        double depth = 0.0;
    };

    void rebuildGrid();
    Projected project(const Vec3 &v, double zScale, const QPointF &center, double scalePx) const;
    QColor colorForValue(double z) const;

    std::function<double(double, double)> m_fn;
    QString m_title;
    QString m_emptyMessage = "Place points and solve LIP\nto inspect error surfaces";
    QVector<QPointF> m_points;

    double m_minCoord = -1.0;
    double m_maxCoord = 1.0;
    int m_resolution = 36;
    bool m_hasSurface = false;
    bool m_showWireframe = true;
    bool m_showZeroPlane = true;
    bool m_showPoints = true;

    QVector<double> m_gridZ; // (m_resolution + 1) x (m_resolution + 1)
    double m_minZ = -1.0;
    double m_maxZ = 1.0;
    double m_maxAbsValue = 0.0;

    // Camera (spherical angles in degrees)
    double m_azimuthDeg = -42.0;
    double m_elevationDeg = 28.0;
    double m_zoom = 1.0;
    QPointF m_lastMousePos;
    bool m_orbiting = false;
};

#endif // SURFACE_PLOT_WIDGET_H
