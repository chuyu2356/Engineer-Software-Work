#include "Result/ResultPage.h"

#include "Common/ProjectManager.h"
#include "Result/ResultDeformedView.h"
#include "Result/ResultFileIO.h"

#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <cmath>

namespace TAS
{
    namespace
    {
        QLabel* createValueLabel(const QString& objectName, QWidget* parent)
        {
            auto* label = new QLabel(parent);
            label->setObjectName(objectName);
            label->setTextInteractionFlags(Qt::TextSelectableByMouse);
            label->setWordWrap(true);
            return label;
        }

        QTableWidgetItem* createCell(const QString& text, bool alignRight = true)
        {
            auto* item = new QTableWidgetItem(text);
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            if (alignRight)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            return item;
        }

        QString forceStateText(double force)
        {
            constexpr double tolerance = 1e-9;
            if (force > tolerance)
                return QStringLiteral("拉");
            if (force < -tolerance)
                return QStringLiteral("压");
            return QStringLiteral("零杆");
        }

        QString ensureSuffix(const QString& filePath, const QString& suffix)
        {
            if (QFileInfo(filePath).suffix().isEmpty())
                return filePath + suffix;
            return filePath;
        }

        QString defaultExportBase(const TASProject& project)
        {
            const QString base = project.name.trimmed().isEmpty() ? QStringLiteral("tas_result")
                                                                  : project.name.trimmed();
            QString safe = base;
            safe.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|\\s]+")), QStringLiteral("_"));
            return safe;
        }
    }

    ResultPage::ResultPage(QWidget* parent)
        : QWidget(parent)
    {
        buildUi();
        refresh();
    }

    void ResultPage::buildUi()
    {
        auto* rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(24, 20, 24, 20);
        rootLayout->setSpacing(12);

        auto* titleLabel = new QLabel(QStringLiteral("结果"), this);
        QFont titleFont = titleLabel->font();
        titleFont.setPointSize(16);
        titleFont.setBold(true);
        titleLabel->setFont(titleFont);
        titleLabel->setObjectName(QStringLiteral("resultTitle"));
        rootLayout->addWidget(titleLabel);

        auto* subtitle = new QLabel(
            QStringLiteral("成员6：后处理与结果数据管理 · 变形图 / 节点位移 / 杆件轴力 / 结果导入导出"), this);
        subtitle->setObjectName(QStringLiteral("resultSubtitle"));
        subtitle->setStyleSheet(QStringLiteral("color: #555555;"));
        rootLayout->addWidget(subtitle);

        auto* summaryGroup = new QGroupBox(QStringLiteral("结果摘要"), this);
        auto* summaryLayout = new QHBoxLayout(summaryGroup);
        summaryLayout->setSpacing(18);

        auto* leftForm = new QFormLayout();
        leftForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_statusLabel = createValueLabel(QStringLiteral("resultStatus"), summaryGroup);
        m_unitLabel = createValueLabel(QStringLiteral("resultUnitSystem"), summaryGroup);
        leftForm->addRow(QStringLiteral("数据状态："), m_statusLabel);
        leftForm->addRow(QStringLiteral("单位体系："), m_unitLabel);
        summaryLayout->addLayout(leftForm, 2);

        auto* middleForm = new QFormLayout();
        middleForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_maxDisplacementLabel = createValueLabel(QStringLiteral("resultMaxDisplacement"), summaryGroup);
        m_forceCountLabel = createValueLabel(QStringLiteral("resultForceCount"), summaryGroup);
        middleForm->addRow(QStringLiteral("最大合位移："), m_maxDisplacementLabel);
        middleForm->addRow(QStringLiteral("拉压杆数量："), m_forceCountLabel);
        summaryLayout->addLayout(middleForm, 2);

        auto* rightForm = new QFormLayout();
        rightForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_maxTensionLabel = createValueLabel(QStringLiteral("resultMaxTension"), summaryGroup);
        m_maxCompressionLabel = createValueLabel(QStringLiteral("resultMaxCompression"), summaryGroup);
        rightForm->addRow(QStringLiteral("最大拉力："), m_maxTensionLabel);
        rightForm->addRow(QStringLiteral("最大压力："), m_maxCompressionLabel);
        summaryLayout->addLayout(rightForm, 2);

        rootLayout->addWidget(summaryGroup);

        m_problemLabel = new QLabel(this);
        m_problemLabel->setObjectName(QStringLiteral("resultProblem"));
        m_problemLabel->setWordWrap(true);
        m_problemLabel->setVisible(false);
        m_problemLabel->setStyleSheet(QStringLiteral("color: #8a4b00; background-color: #fff7e0; "
                                                    "border: 1px solid #e6cf8b; padding: 6px;"));
        rootLayout->addWidget(m_problemLabel);

        auto* toolbar = new QHBoxLayout();
        toolbar->setSpacing(8);

        m_importButton = new QPushButton(QStringLiteral("导入结果文件..."), this);
        m_importButton->setObjectName(QStringLiteral("resultImportButton"));
        m_importButton->setToolTip(QStringLiteral("从 .tasres 结果文件读取节点位移与杆件轴力"));
        connect(m_importButton, &QPushButton::clicked, this, &ResultPage::chooseImportFile);
        toolbar->addWidget(m_importButton);

        m_exportCsvButton = new QPushButton(QStringLiteral("导出 CSV..."), this);
        m_exportCsvButton->setObjectName(QStringLiteral("resultExportCsvButton"));
        connect(m_exportCsvButton, &QPushButton::clicked, this, &ResultPage::chooseExportCsv);
        toolbar->addWidget(m_exportCsvButton);

        m_exportJsonButton = new QPushButton(QStringLiteral("导出结果文件..."), this);
        m_exportJsonButton->setObjectName(QStringLiteral("resultExportJsonButton"));
        connect(m_exportJsonButton, &QPushButton::clicked, this, &ResultPage::chooseExportJson);
        toolbar->addWidget(m_exportJsonButton);

        toolbar->addSpacing(16);
        toolbar->addWidget(new QLabel(QStringLiteral("变形放大："), this));
        m_scaleSpin = new QDoubleSpinBox(this);
        m_scaleSpin->setObjectName(QStringLiteral("resultScaleSpin"));
        m_scaleSpin->setDecimals(3);
        m_scaleSpin->setRange(0.001, 1e6);
        m_scaleSpin->setSingleStep(10.0);
        m_scaleSpin->setValue(1.0);
        m_scaleSpin->setMinimumWidth(120);
        connect(m_scaleSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this, &ResultPage::applyScale);
        toolbar->addWidget(m_scaleSpin);

        m_autoScaleButton = new QPushButton(QStringLiteral("自动比例"), this);
        m_autoScaleButton->setObjectName(QStringLiteral("resultAutoScaleButton"));
        m_autoScaleButton->setToolTip(QStringLiteral("按模型尺寸自动选择变形放大系数"));
        connect(m_autoScaleButton, &QPushButton::clicked, this, &ResultPage::autoScale);
        toolbar->addWidget(m_autoScaleButton);

        toolbar->addSpacing(12);
        m_showUndeformedBox = new QCheckBox(QStringLiteral("显示未变形"), this);
        m_showUndeformedBox->setObjectName(QStringLiteral("resultShowUndeformed"));
        m_showUndeformedBox->setChecked(true);
        toolbar->addWidget(m_showUndeformedBox);

        m_showNodeIdsBox = new QCheckBox(QStringLiteral("显示节点编号"), this);
        m_showNodeIdsBox->setObjectName(QStringLiteral("resultShowNodeIds"));
        m_showNodeIdsBox->setChecked(true);
        toolbar->addWidget(m_showNodeIdsBox);

        toolbar->addStretch(1);
        rootLayout->addLayout(toolbar);

        auto* tabs = new QTabWidget(this);
        tabs->setObjectName(QStringLiteral("resultTabs"));

        m_view = new ResultDeformedView(tabs);
        tabs->addTab(m_view, QStringLiteral("变形图"));

        m_nodeTable = new QTableWidget(tabs);
        m_nodeTable->setObjectName(QStringLiteral("resultNodeTable"));
        m_nodeTable->setColumnCount(4);
        m_nodeTable->setHorizontalHeaderLabels(
            {QStringLiteral("节点编号"), QStringLiteral("UX"), QStringLiteral("UY"), QStringLiteral("合位移")});
        m_nodeTable->verticalHeader()->setVisible(false);
        m_nodeTable->horizontalHeader()->setStretchLastSection(false);
        m_nodeTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_nodeTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_nodeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_nodeTable->setAlternatingRowColors(true);
        tabs->addTab(m_nodeTable, QStringLiteral("节点位移"));

        m_elementTable = new QTableWidget(tabs);
        m_elementTable->setObjectName(QStringLiteral("resultElementTable"));
        m_elementTable->setColumnCount(5);
        m_elementTable->setHorizontalHeaderLabels({QStringLiteral("杆件编号"), QStringLiteral("节点1"),
                                                   QStringLiteral("节点2"), QStringLiteral("轴力"),
                                                   QStringLiteral("受力状态")});
        m_elementTable->verticalHeader()->setVisible(false);
        m_elementTable->horizontalHeader()->setStretchLastSection(false);
        m_elementTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_elementTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_elementTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_elementTable->setAlternatingRowColors(true);
        tabs->addTab(m_elementTable, QStringLiteral("杆件轴力"));

        rootLayout->addWidget(tabs, 1);

        connect(m_showUndeformedBox, &QCheckBox::toggled, this, [this](bool checked) {
            if (m_view != nullptr)
                m_view->setShowUndeformed(checked);
        });
        connect(m_showNodeIdsBox, &QCheckBox::toggled, this, [this](bool checked) {
            if (m_view != nullptr)
                m_view->setShowNodeIds(checked);
        });

        m_hintLabel = new QLabel(this);
        m_hintLabel->setObjectName(QStringLiteral("resultHint"));
        m_hintLabel->setWordWrap(true);
        m_hintLabel->setStyleSheet(QStringLiteral("color: #666666;"));
        rootLayout->addWidget(m_hintLabel);

        setHint(QStringLiteral("提示：结果来自工程文件中的 results 字段。完成求解后可自动写入，"
                               "也可通过“导入结果文件...”载入成员5导出的 .tasres 结果；"
                               "轴力约定受拉为正、受压为负。"));
    }

    void ResultPage::setProjectManager(ProjectManager* manager)
    {
        if (m_projectManager != nullptr)
            disconnect(m_projectManager, nullptr, this, nullptr);

        m_projectManager = manager;
        if (m_projectManager != nullptr)
        {
            connect(m_projectManager, &ProjectManager::projectChanged,
                    this, &ResultPage::refresh);
        }
        refresh();
    }

    void ResultPage::refresh()
    {
        const TASProject project = (m_projectManager != nullptr) ? m_projectManager->project() : TASProject();

        m_unitLabel->setText(project.unitSystem.isEmpty() ? QStringLiteral("（未设置）") : project.unitSystem);

        const ResultSummary summary = ResultAnalyzer::summarize(project);
        const QStringList problems = ResultAnalyzer::validate(project);
        m_problems = problems;

        updateSummary(summary);
        updateTables();
        updateProblems(problems);

        if (m_view != nullptr)
            m_view->setProject(project);

        const bool hasModel = !project.nodes.isEmpty();
        m_importButton->setEnabled(true);
        m_exportCsvButton->setEnabled(ResultAnalyzer::hasResults(project));
        m_exportJsonButton->setEnabled(ResultAnalyzer::hasResults(project));
        m_autoScaleButton->setEnabled(hasModel && summary.maxDisplacement > 0.0);

        if (m_scaleSpin != nullptr)
        {
            m_scaleSpin->blockSignals(true);
            m_scaleSpin->setValue(m_view != nullptr ? m_view->scale() : 1.0);
            m_scaleSpin->blockSignals(false);
        }
    }

    void ResultPage::updateSummary(const ResultSummary& summary)
    {
        if (!summary.hasResults)
        {
            m_statusLabel->setText(QStringLiteral("尚无计算结果"));
            m_maxDisplacementLabel->setText(QStringLiteral("—"));
            m_maxTensionLabel->setText(QStringLiteral("—"));
            m_maxCompressionLabel->setText(QStringLiteral("—"));
            m_forceCountLabel->setText(QStringLiteral("—"));
            return;
        }

        m_statusLabel->setText(QStringLiteral("节点位移 %1 条 / 杆件轴力 %2 条")
                                   .arg(summary.nodeResultCount)
                                   .arg(summary.elementResultCount));

        if (summary.maxDisplacementNode > 0)
        {
            m_maxDisplacementLabel->setText(
                QStringLiteral("节点 %1：%2")
                    .arg(summary.maxDisplacementNode)
                    .arg(ResultAnalyzer::formatNumber(summary.maxDisplacement)));
        }
        else
        {
            m_maxDisplacementLabel->setText(QStringLiteral("—"));
        }

        m_maxTensionLabel->setText(
            summary.maxTensionElement > 0
                ? QStringLiteral("杆件 %1：%2")
                      .arg(summary.maxTensionElement)
                      .arg(ResultAnalyzer::formatNumber(summary.maxTension))
                : QStringLiteral("—"));

        m_maxCompressionLabel->setText(
            summary.maxCompressionElement > 0
                ? QStringLiteral("杆件 %1：%2")
                      .arg(summary.maxCompressionElement)
                      .arg(ResultAnalyzer::formatNumber(summary.maxCompression))
                : QStringLiteral("—"));

        m_forceCountLabel->setText(QStringLiteral("拉 %1 / 压 %2 / 零杆 %3")
                                       .arg(summary.tensionCount)
                                       .arg(summary.compressionCount)
                                       .arg(summary.zeroForceCount));
    }

    void ResultPage::updateTables()
    {
        const TASProject project = (m_projectManager != nullptr) ? m_projectManager->project() : TASProject();

        QHash<int, NodeResult> nodeMap;
        for (const NodeResult& result : project.nodeResults)
            nodeMap.insert(result.nodeId, result);

        QHash<int, ElementResult> elementMap;
        for (const ElementResult& result : project.elementResults)
            elementMap.insert(result.elementId, result);

        m_nodeTable->setRowCount(project.nodes.size());
        for (int row = 0; row < project.nodes.size(); ++row)
        {
            const Node& node = project.nodes.at(row);
            m_nodeTable->setItem(row, 0, createCell(QString::number(node.id)));

            const auto it = nodeMap.constFind(node.id);
            if (it == nodeMap.constEnd())
            {
                m_nodeTable->setItem(row, 1, createCell(QStringLiteral("—")));
                m_nodeTable->setItem(row, 2, createCell(QStringLiteral("—")));
                m_nodeTable->setItem(row, 3, createCell(QStringLiteral("—")));
                continue;
            }

            m_nodeTable->setItem(row, 1, createCell(ResultAnalyzer::formatNumber(it.value().ux)));
            m_nodeTable->setItem(row, 2, createCell(ResultAnalyzer::formatNumber(it.value().uy)));
            m_nodeTable->setItem(row, 3, createCell(ResultAnalyzer::formatNumber(
                ResultAnalyzer::displacementMagnitude(it.value()))));
        }
        m_nodeTable->resizeColumnsToContents();

        m_elementTable->setRowCount(project.elements.size());
        for (int row = 0; row < project.elements.size(); ++row)
        {
            const Element& element = project.elements.at(row);
            m_elementTable->setItem(row, 0, createCell(QString::number(element.id)));
            m_elementTable->setItem(row, 1, createCell(QString::number(element.node1)));
            m_elementTable->setItem(row, 2, createCell(QString::number(element.node2)));

            const auto it = elementMap.constFind(element.id);
            if (it == elementMap.constEnd())
            {
                m_elementTable->setItem(row, 3, createCell(QStringLiteral("—")));
                m_elementTable->setItem(row, 4, createCell(QStringLiteral("未计算"), false));
                continue;
            }

            const double force = it.value().axialForce;
            m_elementTable->setItem(row, 3, createCell(ResultAnalyzer::formatNumber(force)));
            m_elementTable->setItem(row, 4, createCell(forceStateText(force), false));
        }
        m_elementTable->resizeColumnsToContents();
    }

    void ResultPage::updateProblems(const QStringList& problems)
    {
        if (problems.isEmpty())
        {
            m_problemLabel->clear();
            m_problemLabel->setVisible(false);
            return;
        }

        const int shown = qMin(problems.size(), 4);
        QString text = QStringLiteral("结果检查提示（%1 项）：").arg(problems.size());
        for (int index = 0; index < shown; ++index)
            text += QStringLiteral("\n· %1").arg(problems.at(index));
        if (problems.size() > shown)
            text += QStringLiteral("\n· …（其余 %1 项见测试记录）").arg(problems.size() - shown);

        m_problemLabel->setText(text);
        m_problemLabel->setVisible(true);
    }

    void ResultPage::setHint(const QString& text)
    {
        if (m_hintLabel != nullptr)
            m_hintLabel->setText(text);
    }

    void ResultPage::applyScale(double scale)
    {
        if (m_view == nullptr)
            return;
        m_view->setScale(scale);
        m_view->update();
    }

    void ResultPage::autoScale()
    {
        if (m_projectManager == nullptr || m_view == nullptr)
            return;

        const double suggested = ResultAnalyzer::suggestScale(m_projectManager->project());
        m_view->setScale(suggested);

        m_scaleSpin->blockSignals(true);
        m_scaleSpin->setValue(suggested);
        m_scaleSpin->blockSignals(false);

        setHint(QStringLiteral("已按模型尺寸自动设置变形放大系数：×%1（仅影响显示，不改变结果数据）。")
                    .arg(ResultAnalyzer::formatNumber(suggested, 4)));
    }

    bool ResultPage::importResultFile(const QString& filePath, QString* error)
    {
        if (m_projectManager == nullptr)
        {
            if (error != nullptr)
                *error = QStringLiteral("结果页面尚未绑定工程数据源。");
            return false;
        }

        TASProject& project = m_projectManager->mutableProject();
        if (!ResultFileIO::importInto(filePath, project, error))
            return false;

        // 导入结果也算改了工程，标一下让主窗口记得提示保存。
        m_projectManager->markModified();
        refresh();
        setHint(QStringLiteral("已导入结果文件：%1").arg(filePath));
        return true;
    }

    bool ResultPage::exportCsvFile(const QString& filePath, QString* error)
    {
        if (m_projectManager == nullptr)
        {
            if (error != nullptr)
                *error = QStringLiteral("结果页面尚未绑定工程数据源。");
            return false;
        }

        const QString path = ensureSuffix(filePath, QStringLiteral(".csv"));
        if (!ResultFileIO::exportCsv(m_projectManager->project(), path, error))
            return false;

        setHint(QStringLiteral("已导出 CSV 结果表：%1").arg(path));
        return true;
    }

    bool ResultPage::exportJsonFile(const QString& filePath, QString* error)
    {
        if (m_projectManager == nullptr)
        {
            if (error != nullptr)
                *error = QStringLiteral("结果页面尚未绑定工程数据源。");
            return false;
        }

        const QString path = ensureSuffix(filePath, QStringLiteral(".tasres"));
        if (!ResultFileIO::exportJson(m_projectManager->project(), path, error))
            return false;

        setHint(QStringLiteral("已导出结果文件：%1").arg(path));
        return true;
    }

    void ResultPage::chooseImportFile()
    {
        const QString filePath = QFileDialog::getOpenFileName(
            this, QStringLiteral("导入计算结果"), QString(),
            QStringLiteral("TAS 结果文件 (*.tasres);;所有文件 (*)"));
        if (filePath.isEmpty())
            return;

        QString error;
        if (!importResultFile(filePath, &error))
        {
            QMessageBox::warning(this, QStringLiteral("导入结果失败"), error);
            return;
        }
        QMessageBox::information(this, QStringLiteral("导入完成"),
                                 QStringLiteral("已载入结果：%1").arg(filePath));
    }

    void ResultPage::chooseExportCsv()
    {
        const QString startPath = (m_projectManager != nullptr)
                                      ? defaultExportBase(m_projectManager->project()) + QStringLiteral(".csv")
                                      : QStringLiteral("tas_result.csv");

        const QString filePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出 CSV 结果表"), startPath,
            QStringLiteral("CSV 文件 (*.csv);;所有文件 (*)"));
        if (filePath.isEmpty())
            return;

        QString error;
        if (!exportCsvFile(filePath, &error))
            QMessageBox::warning(this, QStringLiteral("导出失败"), error);
    }

    void ResultPage::chooseExportJson()
    {
        const QString startPath = (m_projectManager != nullptr)
                                      ? defaultExportBase(m_projectManager->project()) + QStringLiteral(".tasres")
                                      : QStringLiteral("tas_result.tasres");

        const QString filePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出结果文件"), startPath,
            QStringLiteral("TAS 结果文件 (*.tasres);;所有文件 (*)"));
        if (filePath.isEmpty())
            return;

        QString error;
        if (!exportJsonFile(filePath, &error))
            QMessageBox::warning(this, QStringLiteral("导出失败"), error);
    }

    int ResultPage::nodeTableRowCount() const
    {
        return m_nodeTable != nullptr ? m_nodeTable->rowCount() : 0;
    }

    int ResultPage::elementTableRowCount() const
    {
        return m_elementTable != nullptr ? m_elementTable->rowCount() : 0;
    }
}
