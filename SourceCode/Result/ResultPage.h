#pragma once

#include "Common/TASProject.h"
#include "Result/ResultAnalyzer.h"

#include <QStringList>
#include <QWidget>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTableWidget;

namespace TAS
{
    class ProjectManager;
    class ResultDeformedView;

    class ResultPage : public QWidget
    {
        Q_OBJECT
    public:
        explicit ResultPage(QWidget* parent = nullptr);
        void setProjectManager(ProjectManager* manager);
        ProjectManager* projectManager() const { return m_projectManager; }

        void refresh();

        bool importResultFile(const QString& filePath, QString* error = nullptr);
        bool exportCsvFile(const QString& filePath, QString* error = nullptr);
        bool exportJsonFile(const QString& filePath, QString* error = nullptr);

        int nodeTableRowCount() const;
        int elementTableRowCount() const;
        ResultDeformedView* deformedView() const { return m_view; }
        QStringList currentProblems() const { return m_problems; }

    public slots:
        void chooseImportFile();
        void chooseExportCsv();
        void chooseExportJson();
        void applyScale(double scale);
        void autoScale();

    private:
        void buildUi();
        void updateSummary(const ResultSummary& summary);
        void updateTables();
        void updateProblems(const QStringList& problems);
        void setHint(const QString& text);

        ProjectManager* m_projectManager = nullptr;
        QVector<DisplacedNode> m_displaced;
        QStringList m_problems;

        QLabel* m_statusLabel = nullptr;
        QLabel* m_maxDisplacementLabel = nullptr;
        QLabel* m_maxTensionLabel = nullptr;
        QLabel* m_maxCompressionLabel = nullptr;
        QLabel* m_forceCountLabel = nullptr;
        QLabel* m_unitLabel = nullptr;
        QLabel* m_problemLabel = nullptr;
        QLabel* m_hintLabel = nullptr;

        QPushButton* m_importButton = nullptr;
        QPushButton* m_exportCsvButton = nullptr;
        QPushButton* m_exportJsonButton = nullptr;
        QPushButton* m_autoScaleButton = nullptr;

        QDoubleSpinBox* m_scaleSpin = nullptr;
        QCheckBox* m_showUndeformedBox = nullptr;
        QCheckBox* m_showNodeIdsBox = nullptr;

        ResultDeformedView* m_view = nullptr;
        QTableWidget* m_nodeTable = nullptr;
        QTableWidget* m_elementTable = nullptr;
    };
}
