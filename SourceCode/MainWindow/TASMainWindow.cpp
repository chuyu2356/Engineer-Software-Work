#include "MainWindow/TASMainWindow.h"

#include "Common/ProjectManager.h"
#include "Common/TASModuleKeys.h"
#include "MainWindow/ModulePlaceholderPage.h"
#include "MainWindow/NewProjectDialog.h"
#include "MainWindow/ProjectOverviewPage.h"
#include "Model/ModelManagerPage.h"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVector>

namespace TAS
{
    namespace
    {
        struct ModuleDefinition
        {
            const char* key;
            const char* title;
            const char* owner;
            const char* description;
        };
    }

    MainWindow::MainWindow(QWidget* parent)
        : QMainWindow(parent)
    {
        m_projectManager = new ProjectManager(this);

        createActions();
        createDockAndCentral();
        createMenus();
        createToolBar();
        createStatusBar();

        connect(m_projectManager, &ProjectManager::projectChanged,
                this, &MainWindow::refreshProjectUi);

        setMinimumSize(960, 600);
        resize(1360, 860);

        m_projectManager->newProject(QStringLiteral("未命名工程"), QString(), QStringLiteral("m-N-Pa"), false);
        showModulePage(ModuleKeys::Overview);
    }

    MainWindow::~MainWindow() = default;

    void MainWindow::createActions()
    {
        m_newAction = new QAction(style()->standardIcon(QStyle::SP_FileIcon),
                                  QStringLiteral("新建工程"), this);
        m_newAction->setObjectName(QStringLiteral("actionNewProject"));
        m_newAction->setShortcut(QKeySequence::New);
        m_newAction->setStatusTip(QStringLiteral("新建一个桁架工程"));
        connect(m_newAction, &QAction::triggered, this, &MainWindow::newProject);

        m_openAction = new QAction(style()->standardIcon(QStyle::SP_DialogOpenButton),
                                   QStringLiteral("打开工程"), this);
        m_openAction->setObjectName(QStringLiteral("actionOpenProject"));
        m_openAction->setShortcut(QKeySequence::Open);
        m_openAction->setStatusTip(QStringLiteral("打开已有 .tasproj 工程文件"));
        connect(m_openAction, &QAction::triggered, this, &MainWindow::openProject);

        m_saveAction = new QAction(style()->standardIcon(QStyle::SP_DialogSaveButton),
                                   QStringLiteral("保存"), this);
        m_saveAction->setObjectName(QStringLiteral("actionSaveProject"));
        m_saveAction->setShortcut(QKeySequence::Save);
        m_saveAction->setStatusTip(QStringLiteral("保存当前工程"));
        connect(m_saveAction, &QAction::triggered, this, &MainWindow::saveProject);

        m_saveAsAction = new QAction(style()->standardIcon(QStyle::SP_DialogSaveButton),
                                     QStringLiteral("另存为..."), this);
        m_saveAsAction->setObjectName(QStringLiteral("actionSaveAsProject"));
        m_saveAsAction->setShortcut(QKeySequence::SaveAs);
        m_saveAsAction->setStatusTip(QStringLiteral("将当前工程另存为新的工程文件"));
        connect(m_saveAsAction, &QAction::triggered, this, &MainWindow::saveProjectAs);
    }

    void MainWindow::createDockAndCentral()
    {
        m_pageStack = new QStackedWidget(this);
        m_pageStack->setObjectName(QStringLiteral("pageStack"));

        m_overviewPage = new ProjectOverviewPage(m_pageStack);
        m_pageStack->addWidget(m_overviewPage);

        m_modulePages.insert(QString::fromLatin1(ModuleKeys::Overview), m_overviewPage);
        m_moduleTitles.insert(QString::fromLatin1(ModuleKeys::Overview), QStringLiteral("工程概览"));
        m_moduleOrder.append(QString::fromLatin1(ModuleKeys::Overview));

        auto* moduleTree = new QTreeWidget(this);
        moduleTree->setObjectName(QStringLiteral("moduleTree"));
        moduleTree->setHeaderHidden(true);
        moduleTree->setMinimumWidth(210);
        moduleTree->setUniformRowHeights(true);
        m_moduleTree = moduleTree;

        m_rootItem = new QTreeWidgetItem(m_moduleTree, QStringList{QStringLiteral("未命名工程")});
        m_rootItem->setFlags(m_rootItem->flags() & ~Qt::ItemIsSelectable);
        m_rootItem->setExpanded(true);

        auto* overviewItem = new QTreeWidgetItem(m_rootItem, QStringList{QStringLiteral("工程概览")});
        overviewItem->setData(0, Qt::UserRole, QString::fromLatin1(ModuleKeys::Overview));
        m_moduleItems.insert(QString::fromLatin1(ModuleKeys::Overview), overviewItem);

        const QVector<ModuleDefinition> modules = {
            {ModuleKeys::Model, "模型管理", "成员2",
             "节点/杆件数据管理、导入与编辑、编号与连通性检查、二维模型显示。"},
            {ModuleKeys::Material, "材料与截面", "成员3",
             "弹性模量 E、截面面积 A 等材料与截面参数设置及合法性检查。"},
            {ModuleKeys::Load, "节点荷载", "成员4",
             "节点水平/竖向荷载 Fx、Fy 的添加、编辑、删除与标识。"},
            {ModuleKeys::Constraint, "支座约束", "成员4",
             "节点 X/Y 方向自由度约束设置、常见支座预设与合法性检查。"},
            {ModuleKeys::Solver, "求解设置", "成员5",
             "OpenRadioss 求解器路径/工作目录配置、输入生成、进程调用与日志。"},
            {ModuleKeys::Result, "结果", "成员6",
             "节点位移、杆件轴力解析、结果显示、变形图与结果导出。"},
        };

        for (const ModuleDefinition& definition : modules)
        {
            const QString key = QString::fromLatin1(definition.key);
            const QString title = QString::fromUtf8(definition.title);
            auto* page = new ModulePlaceholderPage(title, QString::fromUtf8(definition.owner),
                                                   QString::fromUtf8(definition.description), this);
            addModulePageItem(key, title, page);
            auto* item = new QTreeWidgetItem(m_rootItem, QStringList{title});
            item->setData(0, Qt::UserRole, key);
            m_moduleItems.insert(key, item);
        }

        // 成员2：用正式模型管理页面替换占位页，页面内部直接复用 ProjectManager。
        auto* modelPage = new ModelManagerPage(m_projectManager, m_pageStack);
        registerModulePage(QString::fromLatin1(ModuleKeys::Model), modelPage);

        m_moduleDock = new QDockWidget(QStringLiteral("工程与模块"), this);
        m_moduleDock->setObjectName(QStringLiteral("projectDock"));
        m_moduleDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
        m_moduleDock->setWidget(m_moduleTree);
        addDockWidget(Qt::LeftDockWidgetArea, m_moduleDock);
        resizeDocks(QList<QDockWidget*>{m_moduleDock}, QList<int>{240}, Qt::Horizontal);

        connect(m_moduleTree, &QTreeWidget::itemClicked, this,
                [this](QTreeWidgetItem* item, int) {
                    if (item == nullptr) return;
                    const QString key = item->data(0, Qt::UserRole).toString();
                    if (!key.isEmpty()) showModulePage(key);
                });

        setCentralWidget(m_pageStack);
    }

    void MainWindow::addModulePageItem(const QString& key, const QString& title, QWidget* page)
    {
        if (page == nullptr) return;
        m_modulePages.insert(key, page);
        m_moduleTitles.insert(key, title);
        m_moduleOrder.append(key);
        m_pageStack->addWidget(page);
    }

    void MainWindow::createMenus()
    {
        QMenu* fileMenu = menuBar()->addMenu(QStringLiteral("文件(&F)"));
        fileMenu->addAction(m_newAction);
        fileMenu->addAction(m_openAction);
        fileMenu->addSeparator();
        fileMenu->addAction(m_saveAction);
        fileMenu->addAction(m_saveAsAction);
        fileMenu->addSeparator();
        QAction* exitAction = fileMenu->addAction(QStringLiteral("退出(&X)"));
        exitAction->setShortcut(QKeySequence::Quit);
        connect(exitAction, &QAction::triggered, this, &QWidget::close);

        QMenu* moduleMenu = menuBar()->addMenu(QStringLiteral("模块(&M)"));
        for (const QString& key : m_moduleOrder)
        {
            if (key == QString::fromLatin1(ModuleKeys::Overview)) continue;
            const QString title = m_moduleTitles.value(key);
            QAction* action = moduleMenu->addAction(title);
            connect(action, &QAction::triggered, this, [this, key]() { showModulePage(key); });
        }

        QMenu* viewMenu = menuBar()->addMenu(QStringLiteral("视图(&V)"));
        viewMenu->addAction(m_moduleDock->toggleViewAction());

        QMenu* helpMenu = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
        QAction* aboutAction = helpMenu->addAction(QStringLiteral("关于 TAS(&A)"));
        connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
    }

    void MainWindow::createToolBar()
    {
        QToolBar* toolbar = addToolBar(QStringLiteral("文件"));
        toolbar->setObjectName(QStringLiteral("fileToolBar"));
        toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        toolbar->addAction(m_newAction);
        toolbar->addAction(m_openAction);
        toolbar->addAction(m_saveAction);
        toolbar->addAction(m_saveAsAction);
    }

    void MainWindow::createStatusBar()
    {
        m_projectStatusLabel = new QLabel(this);
        m_projectStatusLabel->setObjectName(QStringLiteral("statusProject"));
        m_countsStatusLabel = new QLabel(this);
        m_countsStatusLabel->setObjectName(QStringLiteral("statusCounts"));
        m_solverStatusLabel = new QLabel(this);
        m_solverStatusLabel->setObjectName(QStringLiteral("statusSolver"));

        statusBar()->addWidget(m_projectStatusLabel);
        statusBar()->addWidget(m_countsStatusLabel);
        statusBar()->addPermanentWidget(m_solverStatusLabel);
        statusBar()->setSizeGripEnabled(true);
    }

    void MainWindow::refreshProjectUi()
    {
        if (m_projectManager == nullptr) return;
        if (m_rootItem != nullptr)
            m_rootItem->setText(0, m_projectManager->displayName());
        if (m_overviewPage != nullptr)
            m_overviewPage->updateFromProject(m_projectManager->project(), m_projectManager->filePath(),
                                              m_projectManager->isModified());
        updateWindowTitle();
        updateStatusBar();
    }

    void MainWindow::updateWindowTitle()
    {
        QString title = QStringLiteral("TAS - 二维桁架结构受力分析软件 - %1")
                            .arg(m_projectManager->displayName());
        if (m_projectManager->isModified())
            title += QStringLiteral(" *");
        setWindowTitle(title);
    }

    void MainWindow::updateStatusBar()
    {
        if (m_projectStatusLabel == nullptr || m_countsStatusLabel == nullptr || m_solverStatusLabel == nullptr)
            return;

        const TASProject& project = m_projectManager->project();
        const QString filePath = m_projectManager->filePath().isEmpty() ? QStringLiteral("未保存")
                                                                        : m_projectManager->filePath();
        m_projectStatusLabel->setText(QStringLiteral("工程：%1 | 文件：%2 | 状态：%3")
                                          .arg(m_projectManager->displayName())
                                          .arg(filePath)
                                          .arg(m_projectManager->isModified() ? QStringLiteral("已修改")
                                                                              : QStringLiteral("未修改")));
        m_countsStatusLabel->setText(QStringLiteral("节点 %1 | 杆件 %2 | 荷载 %3 | 约束 %4")
                                         .arg(project.nodes.size())
                                         .arg(project.elements.size())
                                         .arg(project.loads.size())
                                         .arg(project.boundaryConditions.size()));
        m_solverStatusLabel->setText(QStringLiteral("求解器：%1 | 单位：%2")
                                         .arg(project.solver.solverName.isEmpty() ? QStringLiteral("未配置")
                                                                                  : project.solver.solverName)
                                         .arg(project.unitSystem));
    }

    QWidget* MainWindow::modulePage(const QString& key) const
    {
        return m_modulePages.value(key, nullptr);
    }

    bool MainWindow::registerModulePage(const QString& key, QWidget* page)
    {
        if (page == nullptr || !m_modulePages.contains(key))
            return false;
        if (key == QString::fromLatin1(ModuleKeys::Overview))
            return false;

        QWidget* oldPage = m_modulePages.value(key);
        if (oldPage == page)
            return true;

        m_pageStack->removeWidget(oldPage);
        oldPage->deleteLater();

        m_modulePages.insert(key, page);
        m_pageStack->addWidget(page);
        page->setParent(m_pageStack);
        page->show();
        return true;
    }

    void MainWindow::showModulePage(const QString& key)
    {
        QWidget* page = m_modulePages.value(key, nullptr);
        if (page == nullptr)
            return;
        m_pageStack->setCurrentWidget(page);
        QTreeWidgetItem* item = m_moduleItems.value(key, nullptr);
        if (item != nullptr)
        {
            m_moduleTree->setCurrentItem(item);
            item->setExpanded(true);
        }
    }

    bool MainWindow::openProjectFile(const QString& filePath)
    {
        QString error;
        if (!m_projectManager->openProject(filePath, &error))
        {
            QMessageBox::warning(this, QStringLiteral("打开工程失败"), error);
            return false;
        }
        showModulePage(ModuleKeys::Overview);
        statusBar()->showMessage(QStringLiteral("已打开工程：%1").arg(m_projectManager->filePath()), 4000);
        return true;
    }

    QString MainWindow::ensureProjectExtension(const QString& filePath)
    {
        if (QFileInfo(filePath).suffix().isEmpty())
            return filePath + QStringLiteral(".tasproj");
        return filePath;
    }

    bool MainWindow::saveProjectToPath(const QString& filePath)
    {
        QString error;
        if (!m_projectManager->saveProjectAs(filePath, &error))
        {
            QMessageBox::warning(this, QStringLiteral("保存工程失败"), error);
            return false;
        }
        statusBar()->showMessage(QStringLiteral("工程已保存：%1").arg(m_projectManager->filePath()), 4000);
        return true;
    }

    bool MainWindow::saveProjectAsFile(const QString& filePath)
    {
        if (filePath.trimmed().isEmpty())
        {
            QMessageBox::warning(this, QStringLiteral("保存工程失败"), QStringLiteral("保存路径为空。"));
            return false;
        }
        return saveProjectToPath(ensureProjectExtension(filePath));
    }

    bool MainWindow::saveCurrentProject()
    {
        if (!m_projectManager->hasFile())
            return saveProjectAsInteractive();
        return saveProjectToPath(m_projectManager->filePath());
    }

    bool MainWindow::saveProjectAsInteractive()
    {
        QString startPath = m_projectManager->filePath();
        if (startPath.isEmpty())
            startPath = QDir::homePath() + QStringLiteral("/") + m_projectManager->displayName()
                        + QStringLiteral(".tasproj");

        QString filePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("工程另存为"), startPath,
            QStringLiteral("TAS 工程 (*.tasproj);;所有文件 (*)"));
        if (filePath.isEmpty())
            return false;
        return saveProjectToPath(ensureProjectExtension(filePath));
    }

    bool MainWindow::maybeSave()
    {
        if (!m_projectManager->isModified())
            return true;

        const QMessageBox::StandardButton result = QMessageBox::question(
            this, QStringLiteral("未保存的修改"),
            QStringLiteral("工程“%1”有未保存的修改，是否保存？").arg(m_projectManager->displayName()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
            QMessageBox::Save);

        if (result == QMessageBox::Save)
            return saveCurrentProject();
        if (result == QMessageBox::Discard)
            return true;
        return false;
    }

    void MainWindow::newProject()
    {
        if (!maybeSave())
            return;

        NewProjectDialog dialog(this);
        if (dialog.exec() != QDialog::Accepted)
            return;

        m_projectManager->newProject(dialog.projectName(), dialog.description(), dialog.unitSystem(), true);
        showModulePage(ModuleKeys::Overview);
    }

    void MainWindow::openProject()
    {
        if (!maybeSave())
            return;

        const QString filePath = QFileDialog::getOpenFileName(
            this, QStringLiteral("打开工程"), QString(),
            QStringLiteral("TAS 工程 (*.tasproj);;所有文件 (*)"));
        if (filePath.isEmpty())
            return;
        openProjectFile(filePath);
    }

    void MainWindow::saveProject()
    {
        saveCurrentProject();
    }

    void MainWindow::saveProjectAs()
    {
        saveProjectAsInteractive();
    }

    void MainWindow::showAbout()
    {
        QMessageBox::about(
            this, QStringLiteral("关于 TAS"),
            QStringLiteral("<b>TAS — 二维桁架结构受力分析软件</b><br/><br/>"
                           "工程软件工程与质量课程设计项目<br/>"
                           "主界面与工程管理：成员1<br/>"
                           "应用框架：FastCAE FITKApplication / Qt 5.14.2 / C++17<br/><br/>"
                           "当前版本：0.1.0（开发中）"));
    }

    void MainWindow::closeEvent(QCloseEvent* event)
    {
        if (!maybeSave())
        {
            event->ignore();
            return;
        }
        event->accept();
    }
}
