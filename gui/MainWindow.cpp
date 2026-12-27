#include "MainWindow.h"

#include "PointPlaneWidget.h"
#include "SurfacePlotWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTextEdit>
#include <QVBoxLayout>
#include <cmath>
#include <exception>

namespace {
QString superscriptNumber(int n) {
    static const QString digits = "⁰¹²³⁴⁵⁶⁷⁸⁹";
    if (n == 0) {
        return "⁰";
    }
    QString out;
    const QString s = QString::number(n);
    for (QChar ch : s) {
        int d = ch.digitValue();
        if (d >= 0 && d <= 9) {
            out.append(digits[d]);
        } else {
            out.append(ch);
        }
    }
    return out;
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent) {
    setWindowTitle("Multivariate Polynomials — Linear Interpolation Explorer");
    resize(1280, 760);
    setupUi();

    // Load a default Triangle preset so the UI is immediately interactive.
    m_presetCombo->setCurrentIndex(2); // Square (4 pts)
}

void MainWindow::setupUi() {
    auto *central = new QWidget(this);
    auto *rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(10);

    // Left panel: controls + points list
    auto *leftSidebar = new QWidget(central);
    leftSidebar->setFixedWidth(275);
    auto *leftLayout = new QVBoxLayout(leftSidebar);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);

    // Solver group
    auto *solverGroup = new QGroupBox("LIP Solver", leftSidebar);
    auto *solverLayout = new QVBoxLayout(solverGroup);

    auto *methodRow = new QHBoxLayout();
    methodRow->addWidget(new QLabel("Method:", solverGroup));
    m_solverCombo = new QComboBox(solverGroup);
    m_solverCombo->addItem("X-Bias (Monomial Order)", static_cast<int>(x_bias));
    m_solverCombo->addItem("Least (de Boor–Ron)", static_cast<int>(least));
    m_solverCombo->addItem("HM (Haller–Mann)", static_cast<int>(hm));
    methodRow->addWidget(m_solverCombo, 1);
    solverLayout->addLayout(methodRow);

    m_autoSolveCheck = new QCheckBox("Auto-solve on edit", solverGroup);
    m_autoSolveCheck->setChecked(true);
    solverLayout->addWidget(m_autoSolveCheck);

    m_solveBtn = new QPushButton("Solve LIP", solverGroup);
    solverLayout->addWidget(m_solveBtn);

    m_summaryLabel = new QLabel("Points: 0", solverGroup);
    m_summaryLabel->setWordWrap(true);
    m_summaryLabel->setStyleSheet("color: #334155; font-size: 11px;");
    solverLayout->addWidget(m_summaryLabel);

    leftLayout->addWidget(solverGroup);

    // Points group
    auto *pointsGroup = new QGroupBox("Interpolation Points", leftSidebar);
    auto *pointsLayout = new QVBoxLayout(pointsGroup);

    auto *presetRow = new QHBoxLayout();
    presetRow->addWidget(new QLabel("Preset:", pointsGroup));
    m_presetCombo = new QComboBox(pointsGroup);
    m_presetCombo->addItem("— Select —");
    m_presetCombo->addItem("Triangle (3 pts)");
    m_presetCombo->addItem("Square (4 pts)");
    m_presetCombo->addItem("3×3 Grid (9 pts)");
    m_presetCombo->addItem("Circle (6 pts)");
    m_presetCombo->addItem("Collinear (4 pts)");
    presetRow->addWidget(m_presetCombo, 1);
    pointsLayout->addLayout(presetRow);

    m_snapCheck = new QCheckBox("Snap to 0.1 grid", pointsGroup);
    pointsLayout->addWidget(m_snapCheck);

    m_pointsList = new QListWidget(pointsGroup);
    m_pointsList->setMinimumHeight(130);
    pointsLayout->addWidget(m_pointsList, 1);

    auto *ptBtnRow = new QHBoxLayout();
    m_removeBtn = new QPushButton("Remove Selected", pointsGroup);
    m_clearBtn = new QPushButton("Clear All", pointsGroup);
    ptBtnRow->addWidget(m_removeBtn);
    ptBtnRow->addWidget(m_clearBtn);
    pointsLayout->addLayout(ptBtnRow);

    leftLayout->addWidget(pointsGroup, 1);

    // Error monomial selector group
    auto *errorGroup = new QGroupBox("Error Monomials", leftSidebar);
    auto *errorLayout = new QVBoxLayout(errorGroup);

    m_monomialList = new QListWidget(errorGroup);
    m_monomialList->setMinimumHeight(120);
    errorLayout->addWidget(m_monomialList, 1);

    m_polyExprEdit = new QTextEdit(errorGroup);
    m_polyExprEdit->setReadOnly(true);
    m_polyExprEdit->setMaximumHeight(82);
    m_polyExprEdit->setPlaceholderText("Selected error polynomial expression...");
    m_polyExprEdit->setStyleSheet("font-family: monospace; font-size: 11px;");
    errorLayout->addWidget(m_polyExprEdit);

    leftLayout->addWidget(errorGroup, 1);

    // Center + Right splitter: 2D plane | 3D surface
    auto *splitter = new QSplitter(Qt::Horizontal, central);

    auto *planeContainer = new QWidget(splitter);
    auto *planeLayout = new QVBoxLayout(planeContainer);
    planeLayout->setContentsMargins(0, 0, 0, 0);
    auto *planeHeader = new QLabel("2D Interpolation Plane  (click to add, drag to move, right-click to remove)", planeContainer);
    planeHeader->setStyleSheet("font-weight: bold; color: #334155;");
    planeLayout->addWidget(planeHeader);
    m_plane = new PointPlaneWidget(planeContainer);
    planeLayout->addWidget(m_plane, 1);

    auto *surfaceContainer = new QWidget(splitter);
    auto *surfaceLayout = new QVBoxLayout(surfaceContainer);
    surfaceLayout->setContentsMargins(0, 0, 0, 0);
    m_surface = new SurfacePlotWidget(surfaceContainer);
    surfaceLayout->addWidget(m_surface, 1);

    // Surface display options bar
    auto *optsRow = new QHBoxLayout();
    m_wireframeCheck = new QCheckBox("Wireframe", surfaceContainer);
    m_wireframeCheck->setChecked(true);
    m_zeroPlaneCheck = new QCheckBox("z = 0 plane", surfaceContainer);
    m_zeroPlaneCheck->setChecked(true);
    m_showPointsCheck = new QCheckBox("Points", surfaceContainer);
    m_showPointsCheck->setChecked(true);
    m_resolutionSpin = new QSpinBox(surfaceContainer);
    m_resolutionSpin->setRange(12, 72);
    m_resolutionSpin->setSingleStep(4);
    m_resolutionSpin->setValue(36);
    m_resetCamBtn = new QPushButton("Reset View", surfaceContainer);

    optsRow->addWidget(m_wireframeCheck);
    optsRow->addWidget(m_zeroPlaneCheck);
    optsRow->addWidget(m_showPointsCheck);
    optsRow->addStretch(1);
    optsRow->addWidget(new QLabel("Grid:", surfaceContainer));
    optsRow->addWidget(m_resolutionSpin);
    optsRow->addWidget(m_resetCamBtn);
    surfaceLayout->addLayout(optsRow);

    splitter->addWidget(planeContainer);
    splitter->addWidget(surfaceContainer);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);

    rootLayout->addWidget(leftSidebar);
    rootLayout->addWidget(splitter, 1);
    setCentralWidget(central);

    m_cursorLabel = new QLabel("x: 0.00, y: 0.00", this);
    statusBar()->addPermanentWidget(m_cursorLabel);
    statusBar()->showMessage("Ready.");

    // Connections
    connect(m_plane, &PointPlaneWidget::pointsChanged, this, &MainWindow::onPointsChanged);
    connect(m_plane, &PointPlaneWidget::selectionChanged, this, &MainWindow::onPlaneSelectionChanged);
    connect(m_plane, &PointPlaneWidget::cursorMoved, this, &MainWindow::onCursorMoved);
    connect(m_pointsList, &QListWidget::currentRowChanged, this, &MainWindow::onPointsListSelectionChanged);

    connect(m_solverCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::onSolverChanged);
    connect(m_solveBtn, &QPushButton::clicked, this, &MainWindow::onSolveClicked);
    connect(m_removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveSelected);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearAll);
    connect(m_snapCheck, &QCheckBox::toggled, m_plane, &PointPlaneWidget::setSnapToGrid);
    connect(m_presetCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::onPresetChanged);
    connect(m_monomialList, &QListWidget::currentRowChanged, this, &MainWindow::onMonomialSelected);

    connect(m_wireframeCheck, &QCheckBox::toggled, m_surface, &SurfacePlotWidget::setShowWireframe);
    connect(m_zeroPlaneCheck, &QCheckBox::toggled, m_surface, &SurfacePlotWidget::setShowZeroPlane);
    connect(m_showPointsCheck, &QCheckBox::toggled, m_surface, &SurfacePlotWidget::setShowPoints);
    connect(m_resolutionSpin, qOverload<int>(&QSpinBox::valueChanged), m_surface, &SurfacePlotWidget::setResolution);
    connect(m_resetCamBtn, &QPushButton::clicked, m_surface, &SurfacePlotWidget::resetCamera);
    connect(m_surface, &SurfacePlotWidget::surfaceStatsChanged, this, &MainWindow::onSurfaceStatsChanged);
}

LagrangeSelector_e MainWindow::currentSelectorType() const {
    return static_cast<LagrangeSelector_e>(m_solverCombo->currentData().toInt());
}

void MainWindow::onPointsChanged() {
    syncPointsList();
    m_surface->setInterpolationPoints(m_plane->points());
    if (m_autoSolveCheck->isChecked()) {
        solveLip();
    } else {
        m_summaryLabel->setText(
            QString("Points: %1 (click Solve LIP to update)").arg(m_plane->points().size()));
    }
}

void MainWindow::onPlaneSelectionChanged(int index) {
    if (m_syncingSelection) {
        return;
    }
    m_syncingSelection = true;
    m_pointsList->setCurrentRow(index);
    m_syncingSelection = false;
    m_removeBtn->setEnabled(index >= 0);
}

void MainWindow::onPointsListSelectionChanged(int row) {
    if (m_syncingSelection) {
        return;
    }
    m_syncingSelection = true;
    m_plane->setSelectedIndex(row);
    m_syncingSelection = false;
    m_removeBtn->setEnabled(row >= 0);
}

void MainWindow::onCursorMoved(double x, double y) {
    m_cursorLabel->setText(QString("x: %1, y: %2")
                               .arg(x, 0, 'f', 3)
                               .arg(y, 0, 'f', 3));
}

void MainWindow::onSolverChanged(int) {
    if (m_autoSolveCheck->isChecked() || m_lip != nullptr) {
        solveLip();
    }
}

void MainWindow::onSolveClicked() {
    solveLip();
}

void MainWindow::onRemoveSelected() {
    m_plane->removeSelected();
}

void MainWindow::onClearAll() {
    m_plane->clearAll();
    m_presetCombo->blockSignals(true);
    m_presetCombo->setCurrentIndex(0);
    m_presetCombo->blockSignals(false);
}

void MainWindow::onPresetChanged(int index) {
    QVector<QPointF> pts;
    switch (index) {
    case 1: // Triangle
        pts = {{-0.6, -0.5}, {0.6, -0.5}, {0.0, 0.6}};
        break;
    case 2: // Square
        pts = {{-0.6, -0.6}, {0.6, -0.6}, {0.6, 0.6}, {-0.6, 0.6}};
        break;
    case 3: // 3x3 Grid
        for (int r = -1; r <= 1; ++r) {
            for (int c = -1; c <= 1; ++c) {
                pts.append(QPointF(0.65 * c, 0.65 * r));
            }
        }
        break;
    case 4: // Circle (6 pts)
        for (int i = 0; i < 6; ++i) {
            const double a = (2.0 * 3.14159265358979323846 * i) / 6.0;
            pts.append(QPointF(0.7 * std::cos(a), 0.7 * std::sin(a)));
        }
        break;
    case 5: // Collinear
        pts = {{-0.75, 0.0}, {-0.25, 0.0}, {0.25, 0.0}, {0.75, 0.0}};
        break;
    default:
        return;
    }
    m_plane->setPoints(pts);
}

void MainWindow::onMonomialSelected(int row) {
    if (row < 0 || row >= static_cast<int>(m_errorKeys.size())) {
        return;
    }
    displaySelectedErrorSurface();
}

void MainWindow::onSurfaceStatsChanged() {
    if (!m_lip) {
        return;
    }
    const int deg = m_lip->get_degree();
    const bool valid = m_lip->validate_results();
    QString text = QString("Points: %1  |  Degree: %2  |  %3")
                       .arg(m_plane->points().size())
                       .arg(deg)
                       .arg(valid ? "Valid" : "Check tolerance");
    if (m_surface->hasSurface()) {
        text += QString("\nMax |e(x,y)| on grid: %1")
                    .arg(m_surface->maxAbsValue(), 0, 'g', 4);
    }
    m_summaryLabel->setText(text);
}

void MainWindow::syncPointsList() {
    const int prevRow = m_plane->selectedIndex();
    m_syncingSelection = true;
    m_pointsList->clear();
    const auto &pts = m_plane->points();
    for (int i = 0; i < pts.size(); ++i) {
        m_pointsList->addItem(QString("%1:  (%2, %3)")
                                  .arg(i + 1)
                                  .arg(pts[i].x(), 0, 'f', 3)
                                  .arg(pts[i].y(), 0, 'f', 3));
    }
    if (prevRow >= 0 && prevRow < pts.size()) {
        m_pointsList->setCurrentRow(prevRow);
    }
    m_removeBtn->setEnabled(prevRow >= 0);
    m_syncingSelection = false;
}

void MainWindow::solveLip() {
    const auto &qtPoints = m_plane->points();
    m_surface->setInterpolationPoints(qtPoints);

    // Preserve currently selected monomial if still present after re-solve.
    Multi_index prevMonomial;
    bool hasPrevMonomial = false;
    const int prevRow = m_monomialList->currentRow();
    if (prevRow >= 0 && prevRow < static_cast<int>(m_errorKeys.size())) {
        prevMonomial = m_errorKeys[prevRow];
        hasPrevMonomial = true;
    }

    if (qtPoints.isEmpty()) {
        m_lip.reset();
        m_errorKeys.clear();
        m_monomialList->clear();
        m_polyExprEdit->clear();
        m_summaryLabel->setText("Points: 0");
        m_surface->clearSurface("Place points on the plane to solve LIP\nand inspect monomial error surfaces");
        statusBar()->showMessage("No points placed.");
        return;
    }

    try {
        std::vector<Point> cppPoints;
        cppPoints.reserve(qtPoints.size());
        for (const QPointF &p : qtPoints) {
            cppPoints.emplace_back(point_t{p.x(), p.y()});
        }

        auto lip = std::make_unique<LinearInterpolationProblem>(cppPoints);
        lip->set_selector_type(currentSelectorType());
        lip->solve();
        m_lip = std::move(lip);

        refreshMonomialList(hasPrevMonomial ? &prevMonomial : nullptr);
        const bool valid = m_lip->validate_results();
        statusBar()->showMessage(
            QString("Solved with %1 (%2 points, max degree %3, %4).")
                .arg(m_solverCombo->currentText())
                .arg(qtPoints.size())
                .arg(m_lip->get_degree())
                .arg(valid ? "validated" : "validation warning"));
    } catch (const std::exception &ex) {
        m_lip.reset();
        m_errorKeys.clear();
        m_monomialList->clear();
        m_polyExprEdit->clear();
        m_summaryLabel->setText(QString("Solver error: %1").arg(ex.what()));
        m_surface->clearSurface(QString("Solver error:\n%1").arg(ex.what()));
        statusBar()->showMessage(QString("Error: %1").arg(ex.what()));
    }
}

void MainWindow::refreshMonomialList(const Multi_index *preferred) {
    m_monomialList->blockSignals(true);
    m_monomialList->clear();
    m_errorKeys.clear();

    if (!m_lip || m_lip->errors.empty()) {
        m_monomialList->blockSignals(false);
        m_polyExprEdit->clear();
        m_surface->clearSurface("No non-zero error monomials available.");
        return;
    }

    int selectRow = 0;
    int row = 0;
    for (const auto &entry : m_lip->errors) {
        m_errorKeys.push_back(entry.first);
        m_monomialList->addItem(formatMonomial(entry.first));
        if (preferred && entry.first == *preferred) {
            selectRow = row;
        }
        ++row;
    }

    m_monomialList->setCurrentRow(selectRow);
    m_monomialList->blockSignals(false);
    displaySelectedErrorSurface();
}

void MainWindow::displaySelectedErrorSurface() {
    if (!m_lip) {
        return;
    }
    const int row = m_monomialList->currentRow();
    if (row < 0 || row >= static_cast<int>(m_errorKeys.size())) {
        return;
    }

    const Multi_index &key = m_errorKeys[row];
    auto it = m_lip->errors.find(key);
    if (it == m_lip->errors.end() || !it->second) {
        return;
    }

    Polynomial *errorPoly = it->second.get();
    const QString monoLabel = formatMonomial(key);
    const std::string_view expr = errorPoly->describe();
    m_polyExprEdit->setPlainText(QString::fromUtf8(expr.data(), static_cast<int>(expr.size())));

    auto fn = [errorPoly](double x, double y) -> double {
        Point pt(point_t{x, y});
        return errorPoly->evaluate(pt);
    };

    m_surface->setSurfaceFunction(
        fn,
        QString("Interpolation Error for %1").arg(monoLabel),
        m_plane->minCoord(),
        m_plane->maxCoord());
}

QString MainWindow::formatMonomial(const Multi_index &idx) const {
    const int px = idx.get_value(0);
    const int py = idx.dimension() > 1 ? idx.get_value(1) : 0;

    QString mono;
    if (px == 0 && py == 0) {
        mono = "1";
    } else {
        if (px == 1) {
            mono += "x";
        } else if (px > 1) {
            mono += "x" + superscriptNumber(px);
        }
        if (py == 1) {
            mono += "y";
        } else if (py > 1) {
            mono += "y" + superscriptNumber(py);
        }
    }

    return QString("%1   (%2, %3)  deg %4")
        .arg(mono, -6)
        .arg(px)
        .arg(py)
        .arg(idx.get_degree());
}
