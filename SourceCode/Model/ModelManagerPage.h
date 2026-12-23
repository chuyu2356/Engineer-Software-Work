#pragma once

#include "Common/TASDataTypes.h"

#include <QWidget>

class QCheckBox;
class QLabel;
class QPushButton;
class QTabWidget;
class QTableWidget;

namespace TAS
{
    class ProjectManager;
    class TrussModelView;

    /**
     * @brief 成员2：模型管理页面（TAS 主界面“模型管理”模块）。
     *
     * 页面复用 ProjectManager 的统一工程数据，支持模型导入、节点/杆件表格、
     * 二维显示、选择联动、手工增删改和几何连通性诊断。
     */
    class ModelManagerPage : public QWidget
    {
        Q_OBJECT
    public:
        explicit ModelManagerPage(ProjectManager* manager, QWidget* parent = nullptr);

        QString lastErrorCode() const { return m_lastErrorCode; }
        QString lastMessage() const { return m_lastMessage; }
        bool lastOperationSucceeded() const { return m_lastOperationSucceeded; }

        /** 非交互导入入口：供文件对话框、自动化测试和其他模块调用。 */
        bool importGeometry(const QString& filePath, QString* error = nullptr);
        bool addNode(const Node& node, QString* error = nullptr);
        bool updateNode(int originalId, const Node& updated, QString* error = nullptr);
        bool removeNode(int id, QString* error = nullptr);
        bool addElement(const Element& element, QString* error = nullptr);
        bool updateElement(int originalId, const Element& updated, QString* error = nullptr);
        bool removeElement(int id, QString* error = nullptr);

        int selectedNodeId() const;
        int selectedElementId() const;

    public slots:
        void refreshFromProject();
        void chooseImportFile();
        void onAddNodeClicked();
        void onEditNodeClicked();
        void onDeleteNodeClicked();
        void onAddElementClicked();
        void onEditElementClicked();
        void onDeleteElementClicked();

    private slots:
        void onNodeTableSelectionChanged();
        void onElementTableSelectionChanged();
        void onCanvasNodeSelected(int id);
        void onCanvasElementSelected(int id);
        void onCanvasSelectionCleared();

    private:
        void buildUi();
        void setFeedback(bool success, const QString& title, const QString& detail,
                         const QString& code = QString());
        void setOperationSuccess(const QString& message);
        void setOperationFailure(const QString& message, const QString& code = QString());
        void updateActionStates();
        void selectNodeInUi(int id);
        void selectElementInUi(int id);
        void populateTables();

        ProjectManager* m_manager = nullptr;
        TrussModelView* m_view = nullptr;
        QLabel* m_summaryLabel = nullptr;
        QLabel* m_diagnosticLabel = nullptr;
        QLabel* m_feedbackLabel = nullptr;
        QLabel* m_fitInfoLabel = nullptr;
        QTabWidget* m_tabs = nullptr;
        QTableWidget* m_nodeTable = nullptr;
        QTableWidget* m_elementTable = nullptr;
        QCheckBox* m_labelsCheck = nullptr;
        QPushButton* m_importButton = nullptr;
        QPushButton* m_addNodeButton = nullptr;
        QPushButton* m_editNodeButton = nullptr;
        QPushButton* m_deleteNodeButton = nullptr;
        QPushButton* m_addElementButton = nullptr;
        QPushButton* m_editElementButton = nullptr;
        QPushButton* m_deleteElementButton = nullptr;

        QString m_lastErrorCode;
        QString m_lastMessage;
        bool m_lastOperationSucceeded = false;
        bool m_refreshingTables = false;
        bool m_syncingSelection = false;
    };
}
