#include <QtTest>
#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>

#include "Common/ProjectManager.h"
#include "Common/TASModuleKeys.h"
#include "MainWindow/TASMainWindow.h"
#include "Model/ModelManagerPage.h"
#include "Model/ModelService.h"
#include "Model/TrussModelView.h"

#include <algorithm>
#include <cmath>

namespace
{
    QString modelPath(const QString& name)
    {
        return QDir(QString::fromUtf8(TAS_MODEL_DIR)).filePath(name);
    }

    QString testCasePath(const QString& relativePath)
    {
        return QDir(QString::fromUtf8(TAS_MODEL_TEST_DIR)).filePath(relativePath);
    }

    int rowForId(const QTableWidget* table, int id)
    {
        for (int row = 0; row < table->rowCount(); ++row)
        {
            const QTableWidgetItem* item = table->item(row, 0);
            if (item != nullptr && item->text() == QString::number(id))
                return row;
        }
        return -1;
    }

    bool fuzzyEqual(double first, double second, double tolerance = 1.0e-9)
    {
        const double scale = std::max(1.0, std::max(std::fabs(first), std::fabs(second)));
        return std::fabs(first - second) <= tolerance * scale;
    }
}

class TASModelGuiTests : public QObject
{
    Q_OBJECT
private slots:
    void modelPageIsRegisteredInsteadOfPlaceholder();
    void sampleProjectPopulatesCanvasAndInfoTables();
    void csvImportUpdatesUiAndProject();
    void gmshImportUpdatesUiAndProject();
    void failedImportKeepsPreviousGeometryAndShowsError();
    void manualEditingThroughPageUpdatesModelAndUi();
    void selectionSynchronizesBetweenCanvasAndTables();
    void zoomAndLabelControlsWork();
    void captureEvidence();
};

void TASModelGuiTests::modelPageIsRegisteredInsteadOfPlaceholder()
{
    TAS::MainWindow window;
    QWidget* pageWidget = window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model));
    QVERIFY(pageWidget != nullptr);
    auto* page = qobject_cast<TAS::ModelManagerPage*>(pageWidget);
    QVERIFY(page != nullptr);
    QCOMPARE(page->objectName(), QStringLiteral("modelManagerPage"));
    QVERIFY(page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas")) != nullptr);
    QVERIFY(page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable")) != nullptr);
    QVERIFY(page->findChild<QTableWidget*>(QStringLiteral("modelElementTable")) != nullptr);
    QVERIFY(page->findChild<QPushButton*>(QStringLiteral("modelImportButton")) != nullptr);
}

void TASModelGuiTests::sampleProjectPopulatesCanvasAndInfoTables()
{
    TAS::MainWindow window;
    QVERIFY(window.openProjectFile(modelPath(QStringLiteral("truss_simple.tasproj"))));
    window.showModulePage(QString::fromLatin1(TAS::ModuleKeys::Model));
    window.show();
    QTest::qWait(40);
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    QVERIFY(page != nullptr);
    auto* nodeTable = page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable"));
    auto* elementTable = page->findChild<QTableWidget*>(QStringLiteral("modelElementTable"));
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    auto* summary = page->findChild<QLabel*>(QStringLiteral("modelSummaryLabel"));
    auto* diagnostic = page->findChild<QLabel*>(QStringLiteral("modelDiagnosticLabel"));
    QVERIFY(nodeTable && elementTable && view && summary && diagnostic);
    QCOMPARE(nodeTable->rowCount(), 5);
    QCOMPARE(elementTable->columnCount(), 4);
    QCOMPARE(elementTable->rowCount(), 7);
    QVERIFY(view->hasVisualModel());
    QCOMPARE(view->visualNodeCount(), 5);
    QCOMPARE(view->visualElementCount(), 7);
    QCOMPARE(view->modelLabelTexts().size(), 12);
    QVERIFY(view->modelLabelTexts().contains(QStringLiteral("N1")));
    QVERIFY(view->modelLabelTexts().contains(QStringLiteral("N5")));
    QVERIFY(view->modelLabelTexts().contains(QStringLiteral("杆7")));
    QVERIFY(summary->text().contains(QStringLiteral("5 个节点")));
    QVERIFY(summary->text().contains(QStringLiteral("7 根杆件")));
    QVERIFY(summary->text().contains(QStringLiteral("1 个连通分量")));
    QVERIFY(diagnostic->text().contains(QStringLiteral("几何检查通过")));

    const int nodeRow = rowForId(nodeTable, 4);
    QVERIFY(nodeRow >= 0);
    QCOMPARE(nodeTable->item(nodeRow, 1)->text(), QStringLiteral("1"));
    QCOMPARE(nodeTable->item(nodeRow, 2)->text(), QStringLiteral("1.5"));
    QCOMPARE(nodeTable->item(nodeRow, 3)->text(), QStringLiteral("3"));

    const int elementRow = rowForId(elementTable, 4);
    QVERIFY(elementRow >= 0);
    QCOMPARE(elementTable->item(elementRow, 1)->text(), QStringLiteral("1"));
    QCOMPARE(elementTable->item(elementRow, 2)->text(), QStringLiteral("4"));
    QVERIFY(fuzzyEqual(elementTable->item(elementRow, 3)->text().toDouble(), std::sqrt(3.25), 1.0e-9));
    QVERIFY(window.projectManager()->project().elements.at(0).E == 0.0);
}

void TASModelGuiTests::csvImportUpdatesUiAndProject()
{
    TAS::MainWindow window;
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    QVERIFY(page != nullptr);
    QString error;
    QVERIFY2(page->importGeometry(modelPath(QStringLiteral("truss_simple.tasmodel.csv")), &error),
             qPrintable(error));
    QVERIFY(page->lastOperationSucceeded());
    QVERIFY(page->lastErrorCode().isEmpty());
    QVERIFY(page->lastMessage().contains(QStringLiteral("TAS 模型 CSV")));
    QVERIFY(page->lastMessage().contains(QStringLiteral("5 个节点")));
    QVERIFY(window.projectManager()->isModified());
    QCOMPARE(window.projectManager()->project().nodes.size(), 5);
    QCOMPARE(window.projectManager()->project().elements.size(), 7);
    auto* nodeTable = page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable"));
    auto* elementTable = page->findChild<QTableWidget*>(QStringLiteral("modelElementTable"));
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    auto* summary = page->findChild<QLabel*>(QStringLiteral("modelSummaryLabel"));
    auto* tabs = page->findChild<QTabWidget*>(QStringLiteral("modelTabs"));
    auto* feedback = page->findChild<QLabel*>(QStringLiteral("modelFeedback"));
    QVERIFY(nodeTable && elementTable && view && summary && tabs && feedback);
    QCOMPARE(nodeTable->rowCount(), 5);
    QCOMPARE(elementTable->rowCount(), 7);
    QCOMPARE(view->visualNodeCount(), 5);
    QCOMPARE(view->visualElementCount(), 7);
    QVERIFY(summary->text().contains(QStringLiteral("5 个节点")));
    QVERIFY(summary->text().contains(QStringLiteral("7 根杆件")));
    QCOMPARE(tabs->tabText(0), QStringLiteral("节点信息"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("杆件信息"));
    QVERIFY(!feedback->isHidden());
    QCOMPARE(feedback->property("feedbackType").toString(), QStringLiteral("success"));
    for (const TAS::Element& element : window.projectManager()->project().elements)
    {
        QCOMPARE(element.E, 0.0);
        QCOMPARE(element.A, 0.0);
    }
}

void TASModelGuiTests::gmshImportUpdatesUiAndProject()
{
    TAS::MainWindow window;
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    QVERIFY(page != nullptr);
    QString error;
    QVERIFY2(page->importGeometry(modelPath(QStringLiteral("truss_simple.msh")), &error), qPrintable(error));
    QVERIFY(page->lastOperationSucceeded());
    QVERIFY(page->lastMessage().contains(QStringLiteral("Gmsh 2.2 ASCII")));
    const TAS::TASProject& project = window.projectManager()->project();
    QCOMPARE(project.nodes.size(), 5);
    QCOMPARE(project.elements.size(), 7);
    QCOMPARE(project.elements.at(3).id, 4);
    QCOMPARE(project.elements.at(3).node1, 1);
    QCOMPARE(project.elements.at(3).node2, 4);
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    QVERIFY(view != nullptr);
    QCOMPARE(view->visualNodeCount(), 5);
    QCOMPARE(view->visualElementCount(), 7);
    auto* summary = page->findChild<QLabel*>(QStringLiteral("modelSummaryLabel"));
    QVERIFY(summary != nullptr);
    QCOMPARE(summary->text(), QStringLiteral("5 个节点   ·   7 根杆件   ·   1 个连通分量"));
}

void TASModelGuiTests::failedImportKeepsPreviousGeometryAndShowsError()
{
    TAS::MainWindow window;
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    QVERIFY(page != nullptr);
    QVERIFY(page->importGeometry(modelPath(QStringLiteral("truss_simple.tasmodel.csv"))));
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    auto* feedback = page->findChild<QLabel*>(QStringLiteral("modelFeedback"));
    auto* nodeTable = page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable"));
    auto* elementTable = page->findChild<QTableWidget*>(QStringLiteral("modelElementTable"));
    QVERIFY(view && feedback && nodeTable && elementTable);
    const TAS::TASProject before = window.projectManager()->project();
    const QStringList labelsBefore = view->modelLabelTexts();

    const QString badPath = testCasePath(QStringLiteral("invalid/unknown_node.csv"));
    QString error;
    QVERIFY(!page->importGeometry(badPath, &error));
    QVERIFY(!page->lastOperationSucceeded());
    QCOMPARE(page->lastErrorCode(), QStringLiteral("UNKNOWN_ELEMENT_NODE"));
    QCOMPARE(error, page->lastMessage());
    QVERIFY(error.contains(QStringLiteral("不存在的节点 99")));
    const TAS::TASProject& after = window.projectManager()->project();
    QCOMPARE(after.nodes.size(), before.nodes.size());
    QCOMPARE(after.elements.size(), before.elements.size());
    for (int index = 0; index < before.nodes.size(); ++index)
    {
        QCOMPARE(after.nodes.at(index).id, before.nodes.at(index).id);
        QCOMPARE(after.nodes.at(index).x, before.nodes.at(index).x);
        QCOMPARE(after.nodes.at(index).y, before.nodes.at(index).y);
    }
    for (int index = 0; index < before.elements.size(); ++index)
    {
        QCOMPARE(after.elements.at(index).id, before.elements.at(index).id);
        QCOMPARE(after.elements.at(index).node1, before.elements.at(index).node1);
        QCOMPARE(after.elements.at(index).node2, before.elements.at(index).node2);
    }
    QCOMPARE(view->visualNodeCount(), 5);
    QCOMPARE(view->visualElementCount(), 7);
    QCOMPARE(view->modelLabelTexts(), labelsBefore);
    QCOMPARE(nodeTable->rowCount(), 5);
    QCOMPARE(elementTable->rowCount(), 7);
    QVERIFY(!feedback->isHidden());
    QCOMPARE(feedback->property("feedbackType").toString(), QStringLiteral("error"));
    QVERIFY(feedback->text().contains(QStringLiteral("UNKNOWN_ELEMENT_NODE")));
    QVERIFY(feedback->text().contains(QStringLiteral("工程数据未改变")));
    QVERIFY(!feedback->text().contains(QStringLiteral("success")));
}

void TASModelGuiTests::manualEditingThroughPageUpdatesModelAndUi()
{
    TAS::MainWindow window;
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    QVERIFY(page != nullptr);
    auto* nodeTable = page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable"));
    auto* elementTable = page->findChild<QTableWidget*>(QStringLiteral("modelElementTable"));
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    auto* tabs = page->findChild<QTabWidget*>(QStringLiteral("modelTabs"));
    auto* summary = page->findChild<QLabel*>(QStringLiteral("modelSummaryLabel"));
    auto* feedback = page->findChild<QLabel*>(QStringLiteral("modelFeedback"));
    QVERIFY(nodeTable && elementTable && view && tabs && summary && feedback);

    QString error;
    QVERIFY2(page->addNode({1, 0.0, 0.0}, &error), qPrintable(error));
    QVERIFY2(page->addNode({2, 3.0, 4.0}, &error), qPrintable(error));
    QCOMPARE(nodeTable->rowCount(), 2);
    QCOMPARE(view->visualNodeCount(), 2);
    QVERIFY(page->addElement({1, 1, 2, 0.0, 0.0}, &error));
    QCOMPARE(elementTable->rowCount(), 1);
    QCOMPARE(view->visualElementCount(), 1);
    QCOMPARE(tabs->currentIndex(), 1);
    QCOMPARE(page->selectedElementId(), 1);
    QVERIFY(window.projectManager()->isModified());
    QCOMPARE(feedback->property("feedbackType").toString(), QStringLiteral("success"));

    QVERIFY2(page->updateNode(2, {2, 6.0, 8.0}, &error), qPrintable(error));
    const TAS::TASProject& project = window.projectManager()->project();
    QCOMPARE(project.nodes.at(1).x, 6.0);
    QCOMPARE(project.nodes.at(1).y, 8.0);
    QVERIFY(fuzzyEqual(TAS::ModelService::elementLength(project, project.elements.first()), 10.0));
    QCOMPARE(tabs->currentIndex(), 0);
    QCOMPARE(page->selectedNodeId(), 2);
    const int elementRow = rowForId(elementTable, 1);
    QVERIFY(elementRow >= 0);
    QCOMPARE(elementTable->item(elementRow, 3)->text(), QStringLiteral("10"));

    QVERIFY(!page->removeNode(1, &error));
    QVERIFY(error.contains(QStringLiteral("杆件 [1]")));
    QCOMPARE(page->lastErrorCode(), QStringLiteral("NODE_REMOVE_FAILED"));
    QCOMPARE(project.nodes.size(), 2);
    QCOMPARE(feedback->property("feedbackType").toString(), QStringLiteral("error"));

    QVERIFY2(page->removeElement(1, &error), qPrintable(error));
    QCOMPARE(elementTable->rowCount(), 0);
    QCOMPARE(view->visualElementCount(), 0);
    QVERIFY2(page->removeNode(1, &error), qPrintable(error));
    QVERIFY2(page->removeNode(2, &error), qPrintable(error));
    QCOMPARE(nodeTable->rowCount(), 0);
    QVERIFY(!view->hasVisualModel());
    QCOMPARE(summary->text(), QStringLiteral("尚未导入模型"));

    const QString badPath = testCasePath(QStringLiteral("invalid/self_loop.csv"));
    QVERIFY(!page->importGeometry(badPath, &error));
    QCOMPARE(page->lastErrorCode(), QStringLiteral("SELF_LOOP"));
    QCOMPARE(nodeTable->rowCount(), 0);
    QVERIFY(!view->hasVisualModel());
}

void TASModelGuiTests::selectionSynchronizesBetweenCanvasAndTables()
{
    TAS::MainWindow window;
    QVERIFY(window.openProjectFile(modelPath(QStringLiteral("truss_simple.tasproj"))));
    window.showModulePage(QString::fromLatin1(TAS::ModuleKeys::Model));
    window.show();
    QTest::qWait(40);
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    auto* nodeTable = page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable"));
    auto* elementTable = page->findChild<QTableWidget*>(QStringLiteral("modelElementTable"));
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    auto* tabs = page->findChild<QTabWidget*>(QStringLiteral("modelTabs"));
    auto* editNode = page->findChild<QPushButton*>(QStringLiteral("modelEditNodeButton"));
    auto* deleteNode = page->findChild<QPushButton*>(QStringLiteral("modelDeleteNodeButton"));
    QVERIFY(nodeTable && elementTable && view && tabs && editNode && deleteNode);
    QCOMPARE(page->selectedNodeId(), -1);
    QVERIFY(!editNode->isEnabled());
    QVERIFY(!deleteNode->isEnabled());

    const int nodeRow = rowForId(nodeTable, 4);
    QVERIFY(nodeRow >= 0);
    nodeTable->selectRow(nodeRow);
    QCOMPARE(page->selectedNodeId(), 4);
    QVERIFY(editNode->isEnabled());
    QVERIFY(deleteNode->isEnabled());
    QCOMPARE(view->scene()->selectedItems().size(), 1);
    QCOMPARE(view->scene()->selectedItems().first()->data(TAS::TrussModelView::KindRole).toInt(),
             static_cast<int>(TAS::TrussModelView::NodeKind));
    QCOMPARE(view->scene()->selectedItems().first()->data(TAS::TrussModelView::IdRole).toInt(), 4);

    tabs->setCurrentIndex(1);
    const int elementRow = rowForId(elementTable, 4);
    QVERIFY(elementRow >= 0);
    elementTable->selectRow(elementRow);
    QCOMPARE(page->selectedElementId(), 4);
    QCOMPARE(view->scene()->selectedItems().size(), 1);
    QCOMPARE(view->scene()->selectedItems().first()->data(TAS::TrussModelView::KindRole).toInt(),
             static_cast<int>(TAS::TrussModelView::ElementKind));
    QCOMPARE(view->scene()->selectedItems().first()->data(TAS::TrussModelView::IdRole).toInt(), 4);

    view->selectNode(2);
    QCOMPARE(tabs->currentIndex(), 0);
    QCOMPARE(page->selectedNodeId(), 2);
    view->selectElement(6);
    QCOMPARE(tabs->currentIndex(), 1);
    QCOMPARE(page->selectedElementId(), 6);
    view->scene()->clearSelection();
    QCOMPARE(page->selectedNodeId(), -1);
    QCOMPARE(page->selectedElementId(), -1);
    QVERIFY(!editNode->isEnabled());
}

void TASModelGuiTests::zoomAndLabelControlsWork()
{
    TAS::MainWindow window;
    QVERIFY(window.openProjectFile(modelPath(QStringLiteral("truss_simple.tasproj"))));
    window.showModulePage(QString::fromLatin1(TAS::ModuleKeys::Model));
    window.show();
    QTest::qWait(80);
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    auto* view = page->findChild<TAS::TrussModelView*>(QStringLiteral("modelCanvas"));
    auto* labelsCheck = page->findChild<QCheckBox*>(QStringLiteral("modelShowLabelsCheck"));
    auto* fitButton = page->findChild<QPushButton*>(QStringLiteral("modelFitButton"));
    auto* zoomInButton = page->findChild<QPushButton*>(QStringLiteral("modelZoomInButton"));
    auto* zoomOutButton = page->findChild<QPushButton*>(QStringLiteral("modelZoomOutButton"));
    QVERIFY(view && labelsCheck && fitButton && zoomInButton && zoomOutButton);
    QVERIFY(labelsCheck->isChecked());
    QCOMPARE(view->modelLabelTexts().size(), 12);
    QCOMPARE(view->visibleLabelTexts().size(), 12);
    labelsCheck->setChecked(false);
    QVERIFY(view->visibleLabelTexts().isEmpty());
    QCOMPARE(view->modelLabelTexts().size(), 12);
    labelsCheck->setChecked(true);
    QCOMPARE(view->visibleLabelTexts().size(), 12);

    fitButton->click();
    QTest::qWait(20);
    const double fitScale = view->transform().m11();
    QVERIFY(fitScale > 0.0);
    zoomInButton->click();
    const double zoomedIn = view->transform().m11();
    QVERIFY(zoomedIn > fitScale * 1.1);
    zoomOutButton->click();
    const double zoomedOut = view->transform().m11();
    QVERIFY(zoomedOut < zoomedIn);
    fitButton->click();
    QVERIFY(std::fabs(view->transform().m11() - fitScale) <= fitScale * 1.0e-6);
}

void TASModelGuiTests::captureEvidence()
{
    const QString dir = QString::fromLocal8Bit(qgetenv("TAS_MODEL_EVIDENCE_DIR"));
    if (dir.isEmpty())
        return;
    QVERIFY(QDir().mkpath(dir));
    TAS::MainWindow window;
    window.resize(1440, 900);
    // 可选：由截图脚本把同一工程复制到较短路径，避免成员1状态栏在超长工作区路径下挤压。
    QString projectForCapture = QString::fromLocal8Bit(qgetenv("TAS_MODEL_EVIDENCE_PROJECT"));
    if (projectForCapture.isEmpty())
        projectForCapture = modelPath(QStringLiteral("truss_simple.tasproj"));
    QVERIFY(window.openProjectFile(projectForCapture));
    window.showModulePage(QString::fromLatin1(TAS::ModuleKeys::Model));
    window.show();
    QTest::qWait(350);
    auto* page = qobject_cast<TAS::ModelManagerPage*>(
        window.modulePage(QString::fromLatin1(TAS::ModuleKeys::Model)));
    auto* nodeTable = page->findChild<QTableWidget*>(QStringLiteral("modelNodeTable"));
    auto* elementTable = page->findChild<QTableWidget*>(QStringLiteral("modelElementTable"));
    auto* tabs = page->findChild<QTabWidget*>(QStringLiteral("modelTabs"));
    QVERIFY(nodeTable && elementTable && tabs);

    const auto save = [&](const QString& name) {
        const QString path = QDir(dir).filePath(name);
        // 裁去底部成员1原有状态栏（长工程路径下文字挤压与本模块无关），聚焦模型页面证据。
        QPixmap image = window.grab();
        image = image.copy(0, 0, image.width(), image.height() - 24);
        const bool saved = !image.isNull() && image.save(path, "PNG");
        QVERIFY2(saved, qPrintable(path));
        QVERIFY2(QFileInfo(path).size() > 10000, qPrintable(path));
    };

    save(QStringLiteral("Model_01_基准桁架_模型总览.png"));

    tabs->setCurrentIndex(0);
    nodeTable->selectRow(rowForId(nodeTable, 2));
    QTest::qWait(180);
    save(QStringLiteral("Model_02_节点信息_选择高亮.png"));

    tabs->setCurrentIndex(1);
    elementTable->selectRow(rowForId(elementTable, 4));
    QTest::qWait(180);
    save(QStringLiteral("Model_03_杆件信息_选择高亮.png"));

    QVERIFY(page->importGeometry(modelPath(QStringLiteral("truss_simple.msh"))));
    tabs->setCurrentIndex(0);
    QTest::qWait(260);
    save(QStringLiteral("Model_04_Gmsh网格导入成功.png"));

    QVERIFY(page->importGeometry(modelPath(QStringLiteral("truss_cantilever.tasmodel.csv"))));
    QTest::qWait(260);
    save(QStringLiteral("Model_05_扩展模型_自适应显示.png"));

    QVERIFY(!page->importGeometry(testCasePath(QStringLiteral("invalid/unknown_node.csv"))));
    QTest::qWait(180);
    save(QStringLiteral("Model_06_异常导入_错误提示并保留模型.png"));
    window.hide();
}

QTEST_MAIN(TASModelGuiTests)

#include "TASModelGuiTests.moc"
