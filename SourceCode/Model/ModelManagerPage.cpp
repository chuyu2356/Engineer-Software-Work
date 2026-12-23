#include "Model/ModelManagerPage.h"

#include "Common/ProjectManager.h"
#include "Model/ModelImporter.h"
#include "Model/ModelService.h"
#include "Model/TrussModelView.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHash>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>

namespace TAS
{
    namespace
    {
        constexpr int IdRole = Qt::UserRole + 10;
        constexpr int SortRole = Qt::UserRole + 20;

        class NumericTableItem : public QTableWidgetItem
        {
        public:
            explicit NumericTableItem(const QString& text)
                : QTableWidgetItem(text)
            {
            }

            bool operator<(const QTableWidgetItem& other) const override
            {
                return data(SortRole).toDouble() < other.data(SortRole).toDouble();
            }
        };

        QString compactNumber(double value, int precision = 10)
        {
            if (!std::isfinite(value))
                return QStringLiteral("—");
            if (value == 0.0)
                return QStringLiteral("0");
            return QString::number(value, 'g', precision);
        }

        int nextAvailableId(const QSet<int>& used)
        {
            for (int id = 1; id < std::numeric_limits<int>::max(); ++id)
            {
                if (!used.contains(id))
                    return id;
            }
            return 1;
        }

        void setErrorPalette(QLabel* label)
        {
            label->setStyleSheet(QStringLiteral("color: #B42318; background: #FEF3F2; "
                                                "border: 1px solid #FECDCA; border-radius: 4px; padding: 4px 6px;"));
        }

        QPushButton* makeButton(const QString& text, const char* role, const QString& objectName,
                                QWidget* parent)
        {
            auto* button = new QPushButton(text, parent);
            button->setObjectName(objectName);
            button->setProperty("role", QString::fromLatin1(role));
            button->setCursor(Qt::PointingHandCursor);
            button->setMinimumHeight(30);
            return button;
        }

        class NodeDialog final : public QDialog
        {
        public:
            NodeDialog(const QSet<int>& usedIds, int suggestedId, const Node* current,
                       QWidget* parent = nullptr)
                : QDialog(parent), m_usedIds(usedIds), m_editing(current != nullptr),
                  m_originalId(current != nullptr ? current->id : 0)
            {
                setWindowTitle(m_editing ? QStringLiteral("编辑节点") : QStringLiteral("添加节点"));
                setModal(true);
                setMinimumWidth(360);
                auto* layout = new QVBoxLayout(this);
                auto* form = new QFormLayout();
                m_idSpin = new QSpinBox(this);
                m_idSpin->setObjectName(QStringLiteral("nodeDialogId"));
                m_idSpin->setRange(1, std::numeric_limits<int>::max());
                m_idSpin->setValue(current != nullptr ? current->id : suggestedId);
                m_xSpin = new QDoubleSpinBox(this);
                m_xSpin->setObjectName(QStringLiteral("nodeDialogX"));
                m_xSpin->setDecimals(6);
                m_xSpin->setRange(-1.0e12, 1.0e12);
                m_xSpin->setSingleStep(0.5);
                m_xSpin->setValue(current != nullptr ? current->x : 0.0);
                m_ySpin = new QDoubleSpinBox(this);
                m_ySpin->setObjectName(QStringLiteral("nodeDialogY"));
                m_ySpin->setDecimals(6);
                m_ySpin->setRange(-1.0e12, 1.0e12);
                m_ySpin->setSingleStep(0.5);
                m_ySpin->setValue(current != nullptr ? current->y : 0.0);
                form->addRow(QStringLiteral("节点编号："), m_idSpin);
                form->addRow(QStringLiteral("X 坐标："), m_xSpin);
                form->addRow(QStringLiteral("Y 坐标（向上为正）："), m_ySpin);
                layout->addLayout(form);
                m_errorLabel = new QLabel(this);
                m_errorLabel->setObjectName(QStringLiteral("nodeDialogError"));
                m_errorLabel->setWordWrap(true);
                setErrorPalette(m_errorLabel);
                m_errorLabel->hide();
                layout->addWidget(m_errorLabel);
                auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
                buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
                buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
                connect(buttons, &QDialogButtonBox::accepted, this, &NodeDialog::accept);
                connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
                layout->addWidget(buttons);
            }

            Node node() const
            {
                return Node{m_idSpin->value(), m_xSpin->value(), m_ySpin->value()};
            }

        protected:
            void accept() override
            {
                const int id = m_idSpin->value();
                if ((!m_editing || id != m_originalId) && m_usedIds.contains(id))
                {
                    m_errorLabel->setText(QStringLiteral("节点编号 %1 已存在，请使用唯一编号。").arg(id));
                    m_errorLabel->show();
                    return;
                }
                QDialog::accept();
            }

        private:
            QSet<int> m_usedIds;
            bool m_editing = false;
            int m_originalId = 0;
            QSpinBox* m_idSpin = nullptr;
            QDoubleSpinBox* m_xSpin = nullptr;
            QDoubleSpinBox* m_ySpin = nullptr;
            QLabel* m_errorLabel = nullptr;
        };

        class ElementDialog final : public QDialog
        {
        public:
            ElementDialog(const QSet<int>& usedIds, int suggestedId, const QVector<Node>& nodes,
                          const Element* current, QWidget* parent = nullptr)
                : QDialog(parent), m_usedIds(usedIds), m_editing(current != nullptr),
                  m_originalId(current != nullptr ? current->id : 0)
            {
                setWindowTitle(m_editing ? QStringLiteral("编辑杆件") : QStringLiteral("添加杆件"));
                setModal(true);
                setMinimumWidth(380);
                for (const Node& node : nodes)
                    m_nodeById.insert(node.id, node);
                QList<int> sortedIds = m_nodeById.keys();
                std::sort(sortedIds.begin(), sortedIds.end());

                auto* layout = new QVBoxLayout(this);
                auto* form = new QFormLayout();
                m_idSpin = new QSpinBox(this);
                m_idSpin->setObjectName(QStringLiteral("elementDialogId"));
                m_idSpin->setRange(1, std::numeric_limits<int>::max());
                m_idSpin->setValue(current != nullptr ? current->id : suggestedId);
                m_firstCombo = new QComboBox(this);
                m_firstCombo->setObjectName(QStringLiteral("elementDialogNode1"));
                m_secondCombo = new QComboBox(this);
                m_secondCombo->setObjectName(QStringLiteral("elementDialogNode2"));
                for (int id : sortedIds)
                {
                    const Node node = m_nodeById.value(id);
                    const QString text = QStringLiteral("%1  (%2, %3)")
                                             .arg(id).arg(compactNumber(node.x)).arg(compactNumber(node.y));
                    m_firstCombo->addItem(text, id);
                    m_secondCombo->addItem(text, id);
                }
                int requestedFirst = current != nullptr ? current->node1
                                                        : (sortedIds.size() > 0 ? sortedIds.at(0) : 0);
                int requestedSecond = current != nullptr ? current->node2
                                                         : (sortedIds.size() > 1 ? sortedIds.at(1) : 0);
                m_firstCombo->setCurrentIndex(std::max(0, m_firstCombo->findData(requestedFirst)));
                m_secondCombo->setCurrentIndex(std::max(0, m_secondCombo->findData(requestedSecond)));
                form->addRow(QStringLiteral("杆件编号："), m_idSpin);
                form->addRow(QStringLiteral("起始节点："), m_firstCombo);
                form->addRow(QStringLiteral("终止节点："), m_secondCombo);
                layout->addLayout(form);
                auto* note = new QLabel(QStringLiteral("说明：此处只编辑几何拓扑；E、A 由成员3的材料与截面模块设置。"), this);
                note->setWordWrap(true);
                note->setStyleSheet(QStringLiteral("color: #64748B;"));
                layout->addWidget(note);
                m_errorLabel = new QLabel(this);
                m_errorLabel->setObjectName(QStringLiteral("elementDialogError"));
                m_errorLabel->setWordWrap(true);
                setErrorPalette(m_errorLabel);
                m_errorLabel->hide();
                layout->addWidget(m_errorLabel);
                auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
                buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
                buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
                connect(buttons, &QDialogButtonBox::accepted, this, &ElementDialog::accept);
                connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
                layout->addWidget(buttons);
            }

            int elementId() const { return m_idSpin->value(); }
            int firstNodeId() const { return m_firstCombo->currentData().toInt(); }
            int secondNodeId() const { return m_secondCombo->currentData().toInt(); }

        protected:
            void accept() override
            {
                const int id = m_idSpin->value();
                if ((!m_editing || id != m_originalId) && m_usedIds.contains(id))
                {
                    showError(QStringLiteral("杆件编号 %1 已存在，请使用唯一编号。").arg(id));
                    return;
                }
                const int firstId = firstNodeId();
                const int secondId = secondNodeId();
                if (firstId == secondId)
                {
                    showError(QStringLiteral("起始节点与终止节点不能相同（不允许自环）。"));
                    return;
                }
                if (!m_nodeById.contains(firstId) || !m_nodeById.contains(secondId))
                {
                    showError(QStringLiteral("所选节点不存在，请重新选择。"));
                    return;
                }
                const Node first = m_nodeById.value(firstId);
                const Node second = m_nodeById.value(secondId);
                if (std::hypot(second.x - first.x, second.y - first.y) <= 0.0)
                {
                    showError(QStringLiteral("两端节点坐标重合，杆件长度必须大于零。"));
                    return;
                }
                QDialog::accept();
            }

        private:
            void showError(const QString& message)
            {
                m_errorLabel->setText(message);
                m_errorLabel->show();
            }

            QSet<int> m_usedIds;
            QHash<int, Node> m_nodeById;
            bool m_editing = false;
            int m_originalId = 0;
            QSpinBox* m_idSpin = nullptr;
            QComboBox* m_firstCombo = nullptr;
            QComboBox* m_secondCombo = nullptr;
            QLabel* m_errorLabel = nullptr;
        };

        const char* PageStyle = R"QSS(
            QWidget#modelManagerPage { background: #F3F6FA; }
            QLabel#modelPageTitle { color: #10233F; font-size: 23px; font-weight: 700; }
            QLabel#modelPageSubtitle { color: #5C6F86; font-size: 12px; }
            QFrame#modelCanvasCard, QFrame#modelSummaryCard {
                background: #FFFFFF; border: 1px solid #D7DFEA; border-radius: 9px;
            }
            QLabel#modelCanvasTitle { color: #17324D; font-size: 14px; font-weight: 700; }
            QLabel#modelLegendLabel, QLabel#modelUnitLabel { color: #52657D; font-size: 11px; }
            QLabel#modelSummaryLabel { color: #17324D; font-size: 15px; font-weight: 700; }
            QLabel#modelDiagnosticLabel { color: #53657C; font-size: 12px; }
            QLabel#modelFeedback {
                border-radius: 7px; padding: 9px 11px; font-size: 12px;
            }
            QLabel#modelFeedback[feedbackType="success"] {
                color: #166534; background: #ECFDF3; border: 1px solid #ABEFC6;
            }
            QLabel#modelFeedback[feedbackType="error"] {
                color: #B42318; background: #FEF3F2; border: 1px solid #FECDCA;
            }
            QPushButton { border-radius: 5px; padding: 5px 12px; font-weight: 600; }
            QPushButton[role="primary"] {
                color: #FFFFFF; background: #2563EB; border: 1px solid #1D4ED8; padding: 8px 18px;
            }
            QPushButton[role="primary"]:hover { background: #1D4ED8; }
            QPushButton[role="primary"]:pressed { background: #1E40AF; }
            QPushButton[role="secondary"] {
                color: #284563; background: #FFFFFF; border: 1px solid #C6D1DF;
            }
            QPushButton[role="secondary"]:hover { background: #EEF4FB; border-color: #91A9C2; }
            QPushButton[role="secondary"]:disabled { color: #9AA8B8; background: #F5F7FA; border-color: #E2E7EE; }
            QPushButton[role="danger"] {
                color: #B42318; background: #FFFFFF; border: 1px solid #F3B6B0;
            }
            QPushButton[role="danger"]:hover { background: #FEF3F2; }
            QPushButton[role="danger"]:disabled { color: #C6A5A2; background: #F8F5F5; border-color: #EDE2E1; }
            QCheckBox#modelShowLabelsCheck { color: #334E68; spacing: 6px; }
            QTabWidget::pane { border: 1px solid #D7DFEA; border-radius: 7px; background: #FFFFFF; top: -1px; }
            QTabBar::tab {
                background: #E8EEF6; color: #52657D; border: 1px solid #D7DFEA; border-bottom: none;
                padding: 8px 17px; margin-right: 3px; border-top-left-radius: 6px; border-top-right-radius: 6px;
                font-weight: 600;
            }
            QTabBar::tab:selected { background: #FFFFFF; color: #1D4ED8; }
            QTableWidget {
                background: #FFFFFF; alternate-background-color: #F7F9FC; gridline-color: #E1E7EF;
                border: none; color: #243B53; selection-background-color: #DBEAFE; selection-color: #10233F;
                font-size: 12px;
            }
            QHeaderView::section {
                background: #EAF0F7; color: #38536E; padding: 7px 6px; border: none;
                border-right: 1px solid #D7DFEA; border-bottom: 1px solid #D7DFEA; font-weight: 700;
            }
        )QSS";
    }

    ModelManagerPage::ModelManagerPage(ProjectManager* manager, QWidget* parent)
        : QWidget(parent), m_manager(manager)
    {
        setObjectName(QStringLiteral("modelManagerPage"));
        setStyleSheet(QString::fromLatin1(PageStyle));
        buildUi();
        if (m_manager != nullptr)
        {
            connect(m_manager, &ProjectManager::projectChanged,
                    this, &ModelManagerPage::refreshFromProject);
        }
        refreshFromProject();
    }

    void ModelManagerPage::buildUi()
    {
        auto* rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(24, 20, 24, 20);
        rootLayout->setSpacing(14);

        auto* headerLayout = new QHBoxLayout();
        auto* titleLayout = new QVBoxLayout();
        titleLayout->setSpacing(3);
        auto* title = new QLabel(QStringLiteral("模型管理"), this);
        title->setObjectName(QStringLiteral("modelPageTitle"));
        auto* subtitle = new QLabel(
            QStringLiteral("成员2 · 桁架工程模型管理  |  导入、二维显示、节点/杆件查看与几何编辑"), this);
        subtitle->setObjectName(QStringLiteral("modelPageSubtitle"));
        titleLayout->addWidget(title);
        titleLayout->addWidget(subtitle);
        headerLayout->addLayout(titleLayout);
        headerLayout->addStretch(1);
        m_importButton = makeButton(QStringLiteral("导入模型..."), "primary", QStringLiteral("modelImportButton"), this);
        m_importButton->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
        m_importButton->setToolTip(QStringLiteral("导入 TAS 模型 CSV 或 Gmsh 2.2 ASCII 线单元网格"));
        headerLayout->addWidget(m_importButton);
        rootLayout->addLayout(headerLayout);

        auto* splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setObjectName(QStringLiteral("modelSplitter"));
        splitter->setChildrenCollapsible(false);

        auto* canvasCard = new QFrame(splitter);
        canvasCard->setObjectName(QStringLiteral("modelCanvasCard"));
        auto* canvasLayout = new QVBoxLayout(canvasCard);
        canvasLayout->setContentsMargins(1, 1, 1, 1);
        canvasLayout->setSpacing(0);

        auto* canvasHeader = new QHBoxLayout();
        canvasHeader->setContentsMargins(14, 10, 10, 8);
        canvasHeader->setSpacing(6);
        auto* canvasTitle = new QLabel(QStringLiteral("二维模型视图"), canvasCard);
        canvasTitle->setObjectName(QStringLiteral("modelCanvasTitle"));
        canvasHeader->addWidget(canvasTitle);
        canvasHeader->addStretch(1);
        auto* fitButton = makeButton(QStringLiteral("适应窗口"), "secondary", QStringLiteral("modelFitButton"), canvasCard);
        auto* zoomInButton = makeButton(QStringLiteral("放大"), "secondary", QStringLiteral("modelZoomInButton"), canvasCard);
        auto* zoomOutButton = makeButton(QStringLiteral("缩小"), "secondary", QStringLiteral("modelZoomOutButton"), canvasCard);
        fitButton->setToolTip(QStringLiteral("让整个模型适应视图窗口"));
        zoomInButton->setToolTip(QStringLiteral("放大模型；也可在画布上滚动鼠标滚轮"));
        zoomOutButton->setToolTip(QStringLiteral("缩小模型；也可在画布上滚动鼠标滚轮"));
        m_labelsCheck = new QCheckBox(QStringLiteral("显示编号"), canvasCard);
        m_labelsCheck->setObjectName(QStringLiteral("modelShowLabelsCheck"));
        m_labelsCheck->setChecked(true);
        canvasHeader->addWidget(fitButton);
        canvasHeader->addWidget(zoomInButton);
        canvasHeader->addWidget(zoomOutButton);
        canvasHeader->addWidget(m_labelsCheck);
        canvasLayout->addLayout(canvasHeader);

        m_view = new TrussModelView(canvasCard);
        canvasLayout->addWidget(m_view, 1);

        auto* footerLayout = new QHBoxLayout();
        footerLayout->setContentsMargins(14, 8, 14, 9);
        auto* legend = new QLabel(
            QStringLiteral("<span style='color:#17324D;'>●</span> 节点&nbsp;&nbsp;&nbsp;"
                           "<span style='color:#2563EB;'>━</span> 杆件&nbsp;&nbsp;&nbsp;"
                           "<span style='color:#EA580C;'>●</span> 已选对象"), canvasCard);
        legend->setObjectName(QStringLiteral("modelLegendLabel"));
        footerLayout->addWidget(legend);
        footerLayout->addStretch(1);
        m_fitInfoLabel = new QLabel(canvasCard);
        m_fitInfoLabel->setObjectName(QStringLiteral("modelUnitLabel"));
        footerLayout->addWidget(m_fitInfoLabel);
        canvasLayout->addLayout(footerLayout);
        splitter->addWidget(canvasCard);

        auto* side = new QWidget(splitter);
        side->setObjectName(QStringLiteral("modelSidePanel"));
        auto* sideLayout = new QVBoxLayout(side);
        sideLayout->setContentsMargins(0, 0, 0, 0);
        sideLayout->setSpacing(10);

        m_feedbackLabel = new QLabel(side);
        m_feedbackLabel->setObjectName(QStringLiteral("modelFeedback"));
        m_feedbackLabel->setWordWrap(true);
        m_feedbackLabel->setTextFormat(Qt::RichText);
        m_feedbackLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_feedbackLabel->setProperty("feedbackType", QStringLiteral("success"));
        m_feedbackLabel->hide();
        sideLayout->addWidget(m_feedbackLabel);

        auto* summaryCard = new QFrame(side);
        summaryCard->setObjectName(QStringLiteral("modelSummaryCard"));
        auto* summaryLayout = new QVBoxLayout(summaryCard);
        summaryLayout->setContentsMargins(14, 11, 14, 11);
        summaryLayout->setSpacing(5);
        m_summaryLabel = new QLabel(summaryCard);
        m_summaryLabel->setObjectName(QStringLiteral("modelSummaryLabel"));
        m_summaryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_diagnosticLabel = new QLabel(summaryCard);
        m_diagnosticLabel->setObjectName(QStringLiteral("modelDiagnosticLabel"));
        m_diagnosticLabel->setWordWrap(true);
        m_diagnosticLabel->setTextFormat(Qt::RichText);
        m_diagnosticLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        summaryLayout->addWidget(m_summaryLabel);
        summaryLayout->addWidget(m_diagnosticLabel);
        sideLayout->addWidget(summaryCard);

        m_tabs = new QTabWidget(side);
        m_tabs->setObjectName(QStringLiteral("modelTabs"));
        m_tabs->setDocumentMode(false);

        auto* nodesPage = new QWidget(m_tabs);
        auto* nodesLayout = new QVBoxLayout(nodesPage);
        nodesLayout->setContentsMargins(8, 8, 8, 8);
        nodesLayout->setSpacing(8);
        m_nodeTable = new QTableWidget(nodesPage);
        m_nodeTable->setObjectName(QStringLiteral("modelNodeTable"));
        m_nodeTable->setColumnCount(4);
        m_nodeTable->setHorizontalHeaderLabels(QStringList{
            QStringLiteral("节点编号"), QStringLiteral("X 坐标"), QStringLiteral("Y 坐标"), QStringLiteral("连接杆件数")
        });
        m_nodeTable->setAlternatingRowColors(true);
        m_nodeTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_nodeTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_nodeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_nodeTable->setSortingEnabled(true);
        m_nodeTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_nodeTable->verticalHeader()->setVisible(false);
        m_nodeTable->verticalHeader()->setDefaultSectionSize(30);
        m_nodeTable->setShowGrid(true);
        nodesLayout->addWidget(m_nodeTable, 1);
        auto* nodeButtonLayout = new QHBoxLayout();
        nodeButtonLayout->setSpacing(7);
        m_addNodeButton = makeButton(QStringLiteral("添加节点"), "secondary", QStringLiteral("modelAddNodeButton"), nodesPage);
        m_editNodeButton = makeButton(QStringLiteral("编辑"), "secondary", QStringLiteral("modelEditNodeButton"), nodesPage);
        m_deleteNodeButton = makeButton(QStringLiteral("删除"), "danger", QStringLiteral("modelDeleteNodeButton"), nodesPage);
        nodeButtonLayout->addWidget(m_addNodeButton);
        nodeButtonLayout->addWidget(m_editNodeButton);
        nodeButtonLayout->addWidget(m_deleteNodeButton);
        nodeButtonLayout->addStretch(1);
        nodesLayout->addLayout(nodeButtonLayout);
        m_tabs->addTab(nodesPage, QStringLiteral("节点信息"));

        auto* elementsPage = new QWidget(m_tabs);
        auto* elementsLayout = new QVBoxLayout(elementsPage);
        elementsLayout->setContentsMargins(8, 8, 8, 8);
        elementsLayout->setSpacing(8);
        m_elementTable = new QTableWidget(elementsPage);
        m_elementTable->setObjectName(QStringLiteral("modelElementTable"));
        m_elementTable->setColumnCount(4);
        m_elementTable->setHorizontalHeaderLabels(QStringList{
            QStringLiteral("杆件编号"), QStringLiteral("起始节点"), QStringLiteral("终止节点"),
            QStringLiteral("长度（模型单位）")
        });
        // 不显示 E/A；材料与截面参数由成员3的页面维护。
        m_elementTable->setAlternatingRowColors(true);
        m_elementTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_elementTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_elementTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_elementTable->setSortingEnabled(true);
        m_elementTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_elementTable->verticalHeader()->setVisible(false);
        m_elementTable->verticalHeader()->setDefaultSectionSize(30);
        m_elementTable->setShowGrid(true);
        elementsLayout->addWidget(m_elementTable, 1);
        auto* elementButtonLayout = new QHBoxLayout();
        elementButtonLayout->setSpacing(7);
        m_addElementButton = makeButton(QStringLiteral("添加杆件"), "secondary", QStringLiteral("modelAddElementButton"), elementsPage);
        m_editElementButton = makeButton(QStringLiteral("编辑"), "secondary", QStringLiteral("modelEditElementButton"), elementsPage);
        m_deleteElementButton = makeButton(QStringLiteral("删除"), "danger", QStringLiteral("modelDeleteElementButton"), elementsPage);
        elementButtonLayout->addWidget(m_addElementButton);
        elementButtonLayout->addWidget(m_editElementButton);
        elementButtonLayout->addWidget(m_deleteElementButton);
        elementButtonLayout->addStretch(1);
        elementsLayout->addLayout(elementButtonLayout);
        m_tabs->addTab(elementsPage, QStringLiteral("杆件信息"));
        sideLayout->addWidget(m_tabs, 1);
        splitter->addWidget(side);
        splitter->setStretchFactor(0, 7);
        splitter->setStretchFactor(1, 5);
        splitter->setSizes(QList<int>{680, 440});
        rootLayout->addWidget(splitter, 1);

        connect(m_importButton, &QPushButton::clicked, this, &ModelManagerPage::chooseImportFile);
        connect(fitButton, &QPushButton::clicked, m_view, &TrussModelView::fitModel);
        connect(zoomInButton, &QPushButton::clicked, m_view, &TrussModelView::zoomIn);
        connect(zoomOutButton, &QPushButton::clicked, m_view, &TrussModelView::zoomOut);
        connect(m_labelsCheck, &QCheckBox::toggled, m_view, &TrussModelView::setLabelsVisible);
        connect(m_addNodeButton, &QPushButton::clicked, this, &ModelManagerPage::onAddNodeClicked);
        connect(m_editNodeButton, &QPushButton::clicked, this, &ModelManagerPage::onEditNodeClicked);
        connect(m_deleteNodeButton, &QPushButton::clicked, this, &ModelManagerPage::onDeleteNodeClicked);
        connect(m_addElementButton, &QPushButton::clicked, this, &ModelManagerPage::onAddElementClicked);
        connect(m_editElementButton, &QPushButton::clicked, this, &ModelManagerPage::onEditElementClicked);
        connect(m_deleteElementButton, &QPushButton::clicked, this, &ModelManagerPage::onDeleteElementClicked);
        connect(m_nodeTable, &QTableWidget::itemSelectionChanged, this, &ModelManagerPage::onNodeTableSelectionChanged);
        connect(m_elementTable, &QTableWidget::itemSelectionChanged, this, &ModelManagerPage::onElementTableSelectionChanged);
        connect(m_view, &TrussModelView::nodeSelected, this, &ModelManagerPage::onCanvasNodeSelected);
        connect(m_view, &TrussModelView::elementSelected, this, &ModelManagerPage::onCanvasElementSelected);
        connect(m_view, &TrussModelView::selectionCleared, this, &ModelManagerPage::onCanvasSelectionCleared);
    }

    void ModelManagerPage::refreshFromProject()
    {
        if (m_manager == nullptr || m_nodeTable == nullptr)
            return;
        const TASProject& project = m_manager->project();
        m_refreshingTables = true;
        m_nodeTable->clearSelection();
        m_elementTable->clearSelection();
        populateTables();
        const GeometryReport report = ModelService::analyze(project);
        if (!report.hasGeometry())
        {
            m_summaryLabel->setText(QStringLiteral("尚未导入模型"));
            m_diagnosticLabel->setText(QStringLiteral("支持 TAS 模型 CSV 与 Gmsh 2.2 ASCII 线单元网格。"
                                                      "也可以使用下方按钮手工建立节点和杆件。"));
            m_diagnosticLabel->setStyleSheet(QStringLiteral("color: #64748B; font-size: 12px;"));
        }
        else
        {
            m_summaryLabel->setText(QStringLiteral("%1 个节点   ·   %2 根杆件   ·   %3 个连通分量")
                                        .arg(report.nodeCount).arg(report.elementCount)
                                        .arg(report.connectedComponentCount));
            QStringList lines;
            if (report.warnings.isEmpty())
            {
                lines.append(QStringLiteral("<span style='color:#166534; font-weight:600;'>几何检查通过</span>：未发现孤立节点或不连通部分。"));
            }
            else
            {
                lines.append(QStringLiteral("<span style='color:#B54708; font-weight:600;'>几何提醒</span>"));
                for (const QString& warning : report.warnings)
                    lines.append(QStringLiteral("• %1").arg(warning.toHtmlEscaped()));
            }
            if (report.nodeCount > 0)
            {
                lines.append(QStringLiteral("坐标范围：X [%1, %2]，Y [%3, %4]")
                                 .arg(compactNumber(report.minX)).arg(compactNumber(report.maxX))
                                 .arg(compactNumber(report.minY)).arg(compactNumber(report.maxY)));
            }
            if (report.elementCount > 0 && report.minLength > 0.0)
            {
                lines.append(QStringLiteral("杆长范围：%1 ～ %2")
                                 .arg(compactNumber(report.minLength)).arg(compactNumber(report.maxLength)));
            }
            m_diagnosticLabel->setText(lines.join(QStringLiteral("<br/>")));
            m_diagnosticLabel->setStyleSheet(report.warnings.isEmpty()
                                                 ? QStringLiteral("color: #52657D; font-size: 12px;")
                                                 : QStringLiteral("color: #93370D; font-size: 12px;"));
        }
        m_fitInfoLabel->setText(QStringLiteral("单位体系：%1")
                                    .arg(project.unitSystem.trimmed().isEmpty() ? QStringLiteral("未设置")
                                                                               : project.unitSystem));
        m_view->setModelData(project.nodes, project.elements);
        m_refreshingTables = false;
        updateActionStates();
    }

    void ModelManagerPage::populateTables()
    {
        const TASProject& project = m_manager->project();
        QHash<int, int> degrees;
        for (const Element& element : project.elements)
        {
            ++degrees[element.node1];
            ++degrees[element.node2];
        }

        m_nodeTable->setSortingEnabled(false);
        m_nodeTable->setRowCount(project.nodes.size());
        for (int row = 0; row < project.nodes.size(); ++row)
        {
            const Node& node = project.nodes.at(row);
            auto* idItem = new NumericTableItem(QString::number(node.id));
            idItem->setData(IdRole, node.id);
            idItem->setData(SortRole, static_cast<double>(node.id));
            idItem->setTextAlignment(Qt::AlignCenter);
            auto* xItem = new NumericTableItem(compactNumber(node.x));
            xItem->setData(SortRole, node.x);
            xItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            auto* yItem = new NumericTableItem(compactNumber(node.y));
            yItem->setData(SortRole, node.y);
            yItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            auto* degreeItem = new NumericTableItem(QString::number(degrees.value(node.id)));
            degreeItem->setData(SortRole, static_cast<double>(degrees.value(node.id)));
            degreeItem->setTextAlignment(Qt::AlignCenter);
            m_nodeTable->setItem(row, 0, idItem);
            m_nodeTable->setItem(row, 1, xItem);
            m_nodeTable->setItem(row, 2, yItem);
            m_nodeTable->setItem(row, 3, degreeItem);
        }
        m_nodeTable->setSortingEnabled(true);
        m_nodeTable->sortItems(0, Qt::AscendingOrder);

        m_elementTable->setSortingEnabled(false);
        m_elementTable->setRowCount(project.elements.size());
        for (int row = 0; row < project.elements.size(); ++row)
        {
            const Element& element = project.elements.at(row);
            auto* idItem = new NumericTableItem(QString::number(element.id));
            idItem->setData(IdRole, element.id);
            idItem->setData(SortRole, static_cast<double>(element.id));
            idItem->setTextAlignment(Qt::AlignCenter);
            auto* firstItem = new NumericTableItem(QString::number(element.node1));
            firstItem->setData(SortRole, static_cast<double>(element.node1));
            firstItem->setTextAlignment(Qt::AlignCenter);
            auto* secondItem = new NumericTableItem(QString::number(element.node2));
            secondItem->setData(SortRole, static_cast<double>(element.node2));
            secondItem->setTextAlignment(Qt::AlignCenter);
            const double length = ModelService::elementLength(project, element);
            auto* lengthItem = new NumericTableItem(std::isfinite(length) ? compactNumber(length) : QStringLiteral("未知"));
            lengthItem->setData(SortRole, std::isfinite(length) ? length : -1.0);
            lengthItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_elementTable->setItem(row, 0, idItem);
            m_elementTable->setItem(row, 1, firstItem);
            m_elementTable->setItem(row, 2, secondItem);
            m_elementTable->setItem(row, 3, lengthItem);
        }
        m_elementTable->setSortingEnabled(true);
        m_elementTable->sortItems(0, Qt::AscendingOrder);
    }

    int ModelManagerPage::selectedNodeId() const
    {
        if (m_nodeTable == nullptr)
            return -1;
        const QList<QTableWidgetItem*> selected = m_nodeTable->selectedItems();
        if (selected.isEmpty())
            return -1;
        QTableWidgetItem* first = m_nodeTable->item(selected.first()->row(), 0);
        return first != nullptr ? first->data(IdRole).toInt() : -1;
    }

    int ModelManagerPage::selectedElementId() const
    {
        if (m_elementTable == nullptr)
            return -1;
        const QList<QTableWidgetItem*> selected = m_elementTable->selectedItems();
        if (selected.isEmpty())
            return -1;
        QTableWidgetItem* first = m_elementTable->item(selected.first()->row(), 0);
        return first != nullptr ? first->data(IdRole).toInt() : -1;
    }

    void ModelManagerPage::updateActionStates()
    {
        if (m_manager == nullptr || m_editNodeButton == nullptr)
            return;
        const bool nodeSelected = m_nodeTable != nullptr && !m_nodeTable->selectionModel()->selectedRows().isEmpty();
        const bool elementSelected = m_elementTable != nullptr && !m_elementTable->selectionModel()->selectedRows().isEmpty();
        m_editNodeButton->setEnabled(nodeSelected);
        m_deleteNodeButton->setEnabled(nodeSelected);
        m_editElementButton->setEnabled(elementSelected);
        m_deleteElementButton->setEnabled(elementSelected);
        m_addElementButton->setEnabled(m_manager->project().nodes.size() >= 2);
    }

    void ModelManagerPage::selectNodeInUi(int id)
    {
        m_syncingSelection = true;
        m_tabs->setCurrentIndex(0);
        for (int row = 0; row < m_nodeTable->rowCount(); ++row)
        {
            QTableWidgetItem* item = m_nodeTable->item(row, 0);
            if (item != nullptr && item->data(IdRole).toInt() == id)
            {
                m_nodeTable->selectRow(row);
                m_nodeTable->scrollToItem(item, QAbstractItemView::PositionAtCenter);
                m_view->selectNode(id);
                break;
            }
        }
        m_syncingSelection = false;
        updateActionStates();
    }

    void ModelManagerPage::selectElementInUi(int id)
    {
        m_syncingSelection = true;
        m_tabs->setCurrentIndex(1);
        for (int row = 0; row < m_elementTable->rowCount(); ++row)
        {
            QTableWidgetItem* item = m_elementTable->item(row, 0);
            if (item != nullptr && item->data(IdRole).toInt() == id)
            {
                m_elementTable->selectRow(row);
                m_elementTable->scrollToItem(item, QAbstractItemView::PositionAtCenter);
                m_view->selectElement(id);
                break;
            }
        }
        m_syncingSelection = false;
        updateActionStates();
    }

    void ModelManagerPage::setFeedback(bool success, const QString& title, const QString& detail,
                                       const QString& code)
    {
        m_feedbackLabel->setProperty("feedbackType", success ? QStringLiteral("success") : QStringLiteral("error"));
        m_feedbackLabel->style()->unpolish(m_feedbackLabel);
        m_feedbackLabel->style()->polish(m_feedbackLabel);
        QString html = QStringLiteral("<b>%1</b>").arg(title.toHtmlEscaped());
        if (!code.isEmpty())
            html += QStringLiteral(" &nbsp;<span style='font-weight:400;'>[%1]</span>").arg(code.toHtmlEscaped());
        if (!detail.trimmed().isEmpty())
        {
            QString formatted = detail.toHtmlEscaped();
            formatted.replace(QStringLiteral("\n"), QStringLiteral("<br/>"));
            html += QStringLiteral("<br/>") + formatted;
        }
        m_feedbackLabel->setText(html);
        m_feedbackLabel->setVisible(true);
    }

    void ModelManagerPage::setOperationSuccess(const QString& message)
    {
        m_lastErrorCode.clear();
        m_lastMessage = message;
        m_lastOperationSucceeded = true;
        setFeedback(true, QStringLiteral("操作成功"), message);
    }

    void ModelManagerPage::setOperationFailure(const QString& message, const QString& code)
    {
        m_lastErrorCode = code.isEmpty() ? QStringLiteral("MODEL_OPERATION_FAILED") : code;
        m_lastMessage = message;
        m_lastOperationSucceeded = false;
        setFeedback(false, QStringLiteral("操作未完成，工程数据未改变"), message, m_lastErrorCode);
    }

    bool ModelManagerPage::importGeometry(const QString& filePath, QString* error)
    {
        if (m_manager == nullptr)
        {
            setOperationFailure(QStringLiteral("当前页面未连接工程管理器。"), QStringLiteral("NO_PROJECT_MANAGER"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        QElapsedTimer timer;
        timer.start();
        ImportedGeometry imported;
        QString message;
        QString code;
        if (!ModelImporter::importFile(filePath, imported, &message, &code))
        {
            setOperationFailure(message, code);
            if (error != nullptr)
                *error = message;
            return false;
        }
        if (!ModelService::replaceGeometry(*m_manager, imported, &message))
        {
            setOperationFailure(message, QStringLiteral("GEOMETRY_REPLACE_FAILED"));
            if (error != nullptr)
                *error = message;
            return false;
        }
        const QString detail = QStringLiteral("文件：%1\n格式：%2 · %3 个节点 · %4 根杆件 · 耗时 %5 ms%6")
                                   .arg(QFileInfo(filePath).fileName())
                                   .arg(imported.formatName).arg(imported.nodes.size()).arg(imported.elements.size())
                                   .arg(timer.elapsed())
                                   .arg(imported.warnings.isEmpty() ? QString()
                                                                    : QStringLiteral("\n提示：") + imported.warnings.join(QStringLiteral("；")));
        setOperationSuccess(detail);
        if (error != nullptr)
            error->clear();
        return true;
    }

    bool ModelManagerPage::addNode(const Node& node, QString* error)
    {
        QString message;
        if (m_manager == nullptr || !ModelService::addNode(*m_manager, node, &message))
        {
            setOperationFailure(message.isEmpty() ? QStringLiteral("无法添加节点。") : message, QStringLiteral("NODE_ADD_FAILED"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        setOperationSuccess(QStringLiteral("已添加节点 %1，坐标 (%2, %3)。")
                                .arg(node.id).arg(compactNumber(node.x)).arg(compactNumber(node.y)));
        if (error != nullptr)
            error->clear();
        selectNodeInUi(node.id);
        return true;
    }

    bool ModelManagerPage::updateNode(int originalId, const Node& updated, QString* error)
    {
        QString message;
        if (m_manager == nullptr || !ModelService::updateNode(*m_manager, originalId, updated, &message))
        {
            setOperationFailure(message.isEmpty() ? QStringLiteral("无法编辑节点。") : message, QStringLiteral("NODE_UPDATE_FAILED"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        setOperationSuccess(QStringLiteral("已更新节点 %1。").arg(updated.id));
        if (error != nullptr)
            error->clear();
        selectNodeInUi(updated.id);
        return true;
    }

    bool ModelManagerPage::removeNode(int id, QString* error)
    {
        QString message;
        if (m_manager == nullptr || !ModelService::removeNode(*m_manager, id, &message))
        {
            setOperationFailure(message.isEmpty() ? QStringLiteral("无法删除节点。") : message, QStringLiteral("NODE_REMOVE_FAILED"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        setOperationSuccess(QStringLiteral("已删除节点 %1。").arg(id));
        if (error != nullptr)
            error->clear();
        updateActionStates();
        return true;
    }

    bool ModelManagerPage::addElement(const Element& element, QString* error)
    {
        QString message;
        if (m_manager == nullptr || !ModelService::addElement(*m_manager, element, &message))
        {
            setOperationFailure(message.isEmpty() ? QStringLiteral("无法添加杆件。") : message, QStringLiteral("ELEMENT_ADD_FAILED"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        setOperationSuccess(QStringLiteral("已添加杆件 %1（节点 %2 → %3）。")
                                .arg(element.id).arg(element.node1).arg(element.node2));
        if (error != nullptr)
            error->clear();
        selectElementInUi(element.id);
        return true;
    }

    bool ModelManagerPage::updateElement(int originalId, const Element& updated, QString* error)
    {
        QString message;
        if (m_manager == nullptr || !ModelService::updateElement(*m_manager, originalId, updated, &message))
        {
            setOperationFailure(message.isEmpty() ? QStringLiteral("无法编辑杆件。") : message, QStringLiteral("ELEMENT_UPDATE_FAILED"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        setOperationSuccess(QStringLiteral("已更新杆件 %1（节点 %2 → %3）。")
                                .arg(updated.id).arg(updated.node1).arg(updated.node2));
        if (error != nullptr)
            error->clear();
        selectElementInUi(updated.id);
        return true;
    }

    bool ModelManagerPage::removeElement(int id, QString* error)
    {
        QString message;
        if (m_manager == nullptr || !ModelService::removeElement(*m_manager, id, &message))
        {
            setOperationFailure(message.isEmpty() ? QStringLiteral("无法删除杆件。") : message, QStringLiteral("ELEMENT_REMOVE_FAILED"));
            if (error != nullptr)
                *error = m_lastMessage;
            return false;
        }
        setOperationSuccess(QStringLiteral("已删除杆件 %1。").arg(id));
        if (error != nullptr)
            error->clear();
        updateActionStates();
        return true;
    }

    void ModelManagerPage::onNodeTableSelectionChanged()
    {
        if (m_refreshingTables || m_syncingSelection)
            return;
        const int id = selectedNodeId();
        if (id >= 0)
        {
            m_syncingSelection = true;
            m_view->selectNode(id);
            m_syncingSelection = false;
        }
        updateActionStates();
    }

    void ModelManagerPage::onElementTableSelectionChanged()
    {
        if (m_refreshingTables || m_syncingSelection)
            return;
        const int id = selectedElementId();
        if (id >= 0)
        {
            m_syncingSelection = true;
            m_view->selectElement(id);
            m_syncingSelection = false;
        }
        updateActionStates();
    }

    void ModelManagerPage::onCanvasNodeSelected(int id)
    {
        if (m_syncingSelection)
            return;
        selectNodeInUi(id);
    }

    void ModelManagerPage::onCanvasElementSelected(int id)
    {
        if (m_syncingSelection)
            return;
        selectElementInUi(id);
    }

    void ModelManagerPage::onCanvasSelectionCleared()
    {
        if (m_syncingSelection)
            return;
        m_syncingSelection = true;
        m_nodeTable->clearSelection();
        m_elementTable->clearSelection();
        m_syncingSelection = false;
        updateActionStates();
    }

    void ModelManagerPage::chooseImportFile()
    {
        const QString path = QFileDialog::getOpenFileName(
            this, QStringLiteral("导入桁架几何模型"), QString(),
            QStringLiteral("桁架几何模型 (*.tasmodel.csv *.csv *.msh);;TAS 模型 CSV (*.csv);;Gmsh 2.2 ASCII (*.msh);;所有文件 (*)"));
        if (path.isEmpty())
            return;
        const TASProject& project = m_manager->project();
        if (!project.nodes.isEmpty() || !project.elements.isEmpty())
        {
            const QMessageBox::StandardButton answer = QMessageBox::warning(
                this, QStringLiteral("替换当前几何模型"),
                QStringLiteral("导入“%1”将替换当前工程中的全部节点和杆件，并清空已有荷载、支座约束和计算结果。\n\n"
                               "与旧杆件编号相同且端点一致的杆件保留原 E/A；其余新杆件 E/A 暂置为 0，请到“材料与截面”模块设置。\n\n"
                               "是否继续？").arg(QFileInfo(path).fileName()),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
            if (answer != QMessageBox::Yes)
                return;
        }
        importGeometry(path);
    }

    void ModelManagerPage::onAddNodeClicked()
    {
        QSet<int> used;
        for (const Node& node : m_manager->project().nodes)
            used.insert(node.id);
        NodeDialog dialog(used, nextAvailableId(used), nullptr, this);
        if (dialog.exec() == QDialog::Accepted)
            addNode(dialog.node());
    }

    void ModelManagerPage::onEditNodeClicked()
    {
        const int id = selectedNodeId();
        if (id < 0)
            return;
        const Node* current = nullptr;
        QSet<int> used;
        for (const Node& node : m_manager->project().nodes)
        {
            used.insert(node.id);
            if (node.id == id)
                current = &node;
        }
        if (current == nullptr)
            return;
        const Node original = *current;
        NodeDialog dialog(used, id, &original, this);
        if (dialog.exec() == QDialog::Accepted)
            updateNode(id, dialog.node());
    }

    void ModelManagerPage::onDeleteNodeClicked()
    {
        const int id = selectedNodeId();
        if (id < 0)
            return;
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, QStringLiteral("删除节点"),
            QStringLiteral("确定删除节点 %1 吗？\n若该节点仍被杆件、荷载或支座约束引用，操作会被拒绝并提示原因。").arg(id),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer == QMessageBox::Yes)
            removeNode(id);
    }

    void ModelManagerPage::onAddElementClicked()
    {
        const TASProject& project = m_manager->project();
        if (project.nodes.size() < 2)
        {
            QMessageBox::information(this, QStringLiteral("添加杆件"), QStringLiteral("至少需要先添加两个节点，才能添加杆件。"));
            return;
        }
        QSet<int> used;
        for (const Element& element : project.elements)
            used.insert(element.id);
        ElementDialog dialog(used, nextAvailableId(used), project.nodes, nullptr, this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const Element element{dialog.elementId(), dialog.firstNodeId(), dialog.secondNodeId(), 0.0, 0.0};
        addElement(element);
    }

    void ModelManagerPage::onEditElementClicked()
    {
        const int id = selectedElementId();
        if (id < 0)
            return;
        const Element* current = nullptr;
        QSet<int> used;
        for (const Element& element : m_manager->project().elements)
        {
            used.insert(element.id);
            if (element.id == id)
                current = &element;
        }
        if (current == nullptr)
            return;
        const Element original = *current;
        ElementDialog dialog(used, id, m_manager->project().nodes, &original, this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const Element updated{dialog.elementId(), dialog.firstNodeId(), dialog.secondNodeId(), original.E, original.A};
        updateElement(id, updated);
    }

    void ModelManagerPage::onDeleteElementClicked()
    {
        const int id = selectedElementId();
        if (id < 0)
            return;
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, QStringLiteral("删除杆件"), QStringLiteral("确定删除杆件 %1 吗？相关计算结果将被清空。").arg(id),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer == QMessageBox::Yes)
            removeElement(id);
    }
}
