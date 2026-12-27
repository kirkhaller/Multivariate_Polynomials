#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QMainWindow>
#include <memory>
#include <vector>

#include "../Polynomials/LinearInterpolationProblem.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTextEdit;
class PointPlaneWidget;
class SurfacePlotWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void onPointsChanged();
    void onPlaneSelectionChanged(int index);
    void onPointsListSelectionChanged(int row);
    void onCursorMoved(double x, double y);
    void onSolverChanged(int index);
    void onSolveClicked();
    void onRemoveSelected();
    void onClearAll();
    void onPresetChanged(int index);
    void onMonomialSelected(int row);
    void onSurfaceStatsChanged();

private:
    void setupUi();
    void syncPointsList();
    void solveLip();
    void refreshMonomialList(const Multi_index *preferred = nullptr);
    void displaySelectedErrorSurface();
    QString formatMonomial(const Multi_index &idx) const;
    LagrangeSelector_e currentSelectorType() const;

    PointPlaneWidget *m_plane = nullptr;
    SurfacePlotWidget *m_surface = nullptr;

    QComboBox *m_solverCombo = nullptr;
    QComboBox *m_presetCombo = nullptr;
    QCheckBox *m_autoSolveCheck = nullptr;
    QCheckBox *m_snapCheck = nullptr;
    QPushButton *m_solveBtn = nullptr;
    QPushButton *m_removeBtn = nullptr;
    QPushButton *m_clearBtn = nullptr;
    QListWidget *m_pointsList = nullptr;

    QListWidget *m_monomialList = nullptr;
    QCheckBox *m_wireframeCheck = nullptr;
    QCheckBox *m_zeroPlaneCheck = nullptr;
    QCheckBox *m_showPointsCheck = nullptr;
    QSpinBox *m_resolutionSpin = nullptr;
    QPushButton *m_resetCamBtn = nullptr;

    QLabel *m_summaryLabel = nullptr;
    QLabel *m_cursorLabel = nullptr;
    QTextEdit *m_polyExprEdit = nullptr;

    std::unique_ptr<LinearInterpolationProblem> m_lip;
    std::vector<Multi_index> m_errorKeys;
    bool m_syncingSelection = false;
};

#endif // MAIN_WINDOW_H
