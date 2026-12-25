#include <QtTest>

#include <QFile>
#include <QJsonDocument>
#include <QLabel>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QWidget>

#include "Common/ProjectManager.h"
#include "Common/TASModuleKeys.h"
#include "Common/TASProject.h"
#include "MainWindow/TASMainWindow.h"
#include "Result/ResultAnalyzer.h"
#include "Result/ResultDeformedView.h"
#include "Result/ResultFileIO.h"
#include "Result/ResultPage.h"

#include <cmath>

namespace
{
    // 三杆桁架手算值，推导见工作记录 §4。软件显示和这些数对不上就说明后处理有问题。
    constexpr double kTheoryUxNode2 = 6.6667e-5;
    constexpr double kTheoryUxNode3 = 3.3333e-5;
    constexpr double kTheoryUyNode3 = -1.5243e-4;
    constexpr double kTheoryForceElement1 = 3333.3;
    constexpr double kTheoryForceElement2 = -6009.3;
    constexpr double kTheoryForceElement3 = -6009.3;
    constexpr double kTheoryMaxDisplacement = 1.5603e-4;

    QString sampleProjectPath(const QString& fileName)
    {
        return QStringLiteral("%1/%2").arg(QString::fromUtf8(TAS_SAMPLE_DIR), fileName);
    }

    bool loadSampleProject(TAS::TASProject& project)
    {
        QString error;
        if (!TAS::TASProject::load(sampleProjectPath(QStringLiteral("sample_three_bar_truss_solved.tasproj")),
                                   project, &error))
        {
            qWarning("%s", qPrintable(error));
            return false;
        }
        return true;
    }

    TAS::TASProject makeSmallProject()
    {
        TAS::TASProject project;
        project.name = QStringLiteral("结果测试桁架");
        project.unitSystem = QStringLiteral("m-N-Pa");
        project.nodes = {{1, 0.0, 0.0}, {2, 4.0, 0.0}};
        project.elements = {{1, 1, 2, 2.0e11, 0.001}};
        project.nodeResults = {{1, 0.0, 0.0}, {2, 1.0e-4, -2.0e-4}};
        project.elementResults = {{1, 5000.0}};
        return project;
    }
}

class TASResultTests : public QObject
{
    Q_OBJECT
private slots:
    void emptyProjectHasNoResults();
    void summaryMatchesTheory();
    void summaryCountsMissingResults();
    void suggestScaleKeepsDeformationVisible();
    void displacedGeometryAppliesScale();
    void validateDetectsUnknownAndDuplicateIds();
    void validateDetectsNonFiniteValues();

    void csvExportContainsBothSections();
    void csvExportRequiresResults();
    void jsonRoundTripPreservesValues();
    void importIntoProjectWritesResults();
    void importRejectsWrongFormat();
    void sampleResultFileImportsIntoDraftProject();

    void pageShowsResultsFromProject();
    void pageShowsEmptyState();
    void pageImportMarksProjectModified();
    void pageAutoScaleUpdatesView();
    void pageRegisteredInMainWindow();
    void captureScreenshotsForDocs();
};

void TASResultTests::emptyProjectHasNoResults()
{
    TAS::TASProject project;
    QVERIFY(!TAS::ResultAnalyzer::hasResults(project));

    const TAS::ResultSummary summary = TAS::ResultAnalyzer::summarize(project);
    QVERIFY(!summary.hasResults);
    QCOMPARE(summary.nodeResultCount, 0);
    QCOMPARE(summary.elementResultCount, 0);

    const QStringList problems = TAS::ResultAnalyzer::validate(project);
    QCOMPARE(problems.size(), 1);
    QVERIFY(problems.first().contains(QStringLiteral("没有任何计算结果")));

    QCOMPARE(TAS::ResultAnalyzer::suggestScale(project), 1.0);
}

void TASResultTests::summaryMatchesTheory()
{
    TAS::TASProject project;
    QVERIFY(loadSampleProject(project));

    const TAS::ResultSummary summary = TAS::ResultAnalyzer::summarize(project);
    QVERIFY(summary.hasResults);
    QCOMPARE(summary.nodeResultCount, 3);
    QCOMPARE(summary.elementResultCount, 3);
    QCOMPARE(summary.missingNodeResultCount, 0);
    QCOMPARE(summary.missingElementResultCount, 0);

    QCOMPARE(summary.maxDisplacementNode, 3);
    QVERIFY(std::fabs(summary.maxDisplacement - kTheoryMaxDisplacement) < 1e-6);

    // 轴力符号跟 TASDataTypes 一致：拉为正、压为负，所以最大值是杆1、最小值是杆2。
    QCOMPARE(summary.maxTensionElement, 1);
    QVERIFY(std::fabs(summary.maxTension - kTheoryForceElement1) < 0.5);
    QCOMPARE(summary.maxCompressionElement, 2);
    QVERIFY(std::fabs(summary.maxCompression - kTheoryForceElement2) < 0.5);

    QCOMPARE(summary.tensionCount, 1);
    QCOMPARE(summary.compressionCount, 2);
    QCOMPARE(summary.zeroForceCount, 0);
}

void TASResultTests::summaryCountsMissingResults()
{
    TAS::TASProject project = makeSmallProject();
    project.nodes.append({3, 8.0, 0.0});

    const TAS::ResultSummary summary = TAS::ResultAnalyzer::summarize(project);
    QCOMPARE(summary.missingNodeResultCount, 1);
    QCOMPARE(summary.missingElementResultCount, 0);

    const QStringList problems = TAS::ResultAnalyzer::validate(project);
    QVERIFY(problems.join(QStringLiteral(";")).contains(QStringLiteral("缺少位移结果")));
}

void TASResultTests::suggestScaleKeepsDeformationVisible()
{
    TAS::TASProject project;
    QVERIFY(loadSampleProject(project));

    const double scale = TAS::ResultAnalyzer::suggestScale(project);
    QVERIFY(scale > 1.0);

    const double diagonal = std::sqrt(4.0 * 4.0 + 3.0 * 3.0);
    const TAS::ResultSummary summary = TAS::ResultAnalyzer::summarize(project);
    const double ratio = scale * summary.maxDisplacement / diagonal;
    QVERIFY2(ratio > 0.02 && ratio < 0.25, qPrintable(QStringLiteral("ratio=%1").arg(ratio)));
}

void TASResultTests::displacedGeometryAppliesScale()
{
    TAS::TASProject project = makeSmallProject();

    const QVector<TAS::DisplacedNode> raw = TAS::ResultAnalyzer::displacedGeometry(project, 1.0);
    QCOMPARE(raw.size(), 2);
    QCOMPARE(raw.at(0).id, 1);
    QVERIFY(std::fabs(raw.at(0).xDeformed) < 1e-12);
    QVERIFY(std::fabs(raw.at(1).xDeformed - (4.0 + 1.0e-4)) < 1e-12);
    QVERIFY(std::fabs(raw.at(1).yDeformed - (-2.0e-4)) < 1e-12);

    const QVector<TAS::DisplacedNode> amplified = TAS::ResultAnalyzer::displacedGeometry(project, 100.0);
    QVERIFY(std::fabs(amplified.at(1).xDeformed - (4.0 + 1.0e-2)) < 1e-12);
    QVERIFY(std::fabs(amplified.at(1).yDeformed - (-2.0e-2)) < 1e-12);
    QVERIFY(std::fabs(amplified.at(1).magnitude - raw.at(1).magnitude) < 1e-15);
}

void TASResultTests::validateDetectsUnknownAndDuplicateIds()
{
    TAS::TASProject project = makeSmallProject();
    project.nodeResults.append({99, 0.0, 0.0});
    project.elementResults.append({1, 100.0});

    const QStringList problems = TAS::ResultAnalyzer::validate(project);
    const QString joined = problems.join(QStringLiteral(";"));

    QVERIFY(joined.contains(QStringLiteral("节点 99")));
    QVERIFY(joined.contains(QStringLiteral("重复")));
}

void TASResultTests::validateDetectsNonFiniteValues()
{
    TAS::TASProject project = makeSmallProject();
    project.nodeResults[1].uy = std::nan("");

    const QStringList problems = TAS::ResultAnalyzer::validate(project);
    QVERIFY(problems.join(QStringLiteral(";")).contains(QStringLiteral("不是有效数值")));

    const TAS::ResultSummary summary = TAS::ResultAnalyzer::summarize(project);
    QVERIFY(std::isfinite(summary.maxDisplacement));
}

void TASResultTests::csvExportContainsBothSections()
{
    TAS::TASProject project;
    QVERIFY(loadSampleProject(project));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("result.csv"));

    QString error;
    QVERIFY2(TAS::ResultFileIO::exportCsv(project, path, &error), qPrintable(error));

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray data = file.readAll();

    // BOM 是给 Excel 看的，少了它中文表头会变乱码。
    QVERIFY(data.startsWith(QByteArray("\xEF\xBB\xBF")));

    const QString text = QString::fromUtf8(data);
    QVERIFY(text.contains(QStringLiteral("[节点位移]")));
    QVERIFY(text.contains(QStringLiteral("[杆件轴力]")));
    QVERIFY(text.contains(QStringLiteral("节点编号,UX,UY,合位移")));
    QVERIFY(text.contains(QStringLiteral("杆件编号,节点1,节点2,轴力,受力状态")));
    QVERIFY(text.contains(QStringLiteral("3333.3,拉")));
    QVERIFY(text.contains(QStringLiteral("-6009.3,压")));
    QVERIFY(text.contains(QStringLiteral("三杆三角桁架示例（理论解）")));
}

void TASResultTests::csvExportRequiresResults()
{
    TAS::TASProject project;
    project.nodes = {{1, 0.0, 0.0}, {2, 1.0, 0.0}};

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QString error;
    QVERIFY(!TAS::ResultFileIO::exportCsv(project, dir.filePath(QStringLiteral("empty.csv")), &error));
    QVERIFY(!error.isEmpty());
}

void TASResultTests::jsonRoundTripPreservesValues()
{
    TAS::TASProject project;
    QVERIFY(loadSampleProject(project));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("result.tasres"));

    QString error;
    QVERIFY2(TAS::ResultFileIO::exportJson(project, path, &error), qPrintable(error));

    QVector<TAS::NodeResult> nodeResults;
    QVector<TAS::ElementResult> elementResults;
    QVERIFY2(TAS::ResultFileIO::readFile(path, nodeResults, elementResults, &error), qPrintable(error));

    QCOMPARE(nodeResults.size(), project.nodeResults.size());
    QCOMPARE(elementResults.size(), project.elementResults.size());
    QCOMPARE(nodeResults.at(2).nodeId, 3);
    QVERIFY(std::fabs(nodeResults.at(2).uy - kTheoryUyNode3) < 1e-9);
    QVERIFY(std::fabs(elementResults.at(1).axialForce - kTheoryForceElement2) < 1e-9);

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    QVERIFY(document.isObject());
    QCOMPARE(document.object().value(QStringLiteral("format")).toString(), QStringLiteral("TAS-Result"));
    QCOMPARE(document.object().value(QStringLiteral("project")).toString(), project.name);
}

void TASResultTests::importIntoProjectWritesResults()
{
    TAS::TASProject source;
    QVERIFY(loadSampleProject(source));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("export.tasres"));
    QString error;
    QVERIFY2(TAS::ResultFileIO::exportJson(source, path, &error), qPrintable(error));

    TAS::TASProject target;
    target.nodes = source.nodes;
    target.elements = source.elements;
    QVERIFY(TAS::ResultAnalyzer::validate(target).size() >= 1);

    QVERIFY2(TAS::ResultFileIO::importInto(path, target, &error), qPrintable(error));
    QCOMPARE(target.nodeResults.size(), 3);
    QCOMPARE(target.elementResults.size(), 3);
    QVERIFY(TAS::ResultAnalyzer::hasResults(target));
    QVERIFY(TAS::ResultAnalyzer::validate(target).isEmpty());
}

void TASResultTests::importRejectsWrongFormat()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("bad.tasres"));

    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray("{\"format\":\"Other\",\"version\":1}"));
    file.close();

    QVector<TAS::NodeResult> nodeResults;
    QVector<TAS::ElementResult> elementResults;
    QString error;
    QVERIFY(!TAS::ResultFileIO::readFile(path, nodeResults, elementResults, &error));
    QVERIFY(error.contains(QStringLiteral("format")));

    QFile broken(dir.filePath(QStringLiteral("broken.tasres")));
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write(QByteArray("{"));
    broken.close();

    QVERIFY(!TAS::ResultFileIO::readFile(broken.fileName(), nodeResults, elementResults, &error));
    QVERIFY(!error.isEmpty());
}

void TASResultTests::sampleResultFileImportsIntoDraftProject()
{
    TAS::TASProject project;
    QString error;
    QVERIFY2(TAS::TASProject::load(sampleProjectPath(QStringLiteral("sample_three_bar_truss.tasproj")),
                                   project, &error),
             qPrintable(error));
    QVERIFY(!TAS::ResultAnalyzer::hasResults(project));

    QVERIFY2(TAS::ResultFileIO::importInto(
                 sampleProjectPath(QStringLiteral("sample_three_bar_truss_result.tasres")), project, &error),
             qPrintable(error));

    QVERIFY(TAS::ResultAnalyzer::hasResults(project));
    QVERIFY2(TAS::ResultAnalyzer::validate(project).isEmpty(),
             qPrintable(TAS::ResultAnalyzer::validate(project).join(QStringLiteral(";"))));

    const TAS::ResultSummary summary = TAS::ResultAnalyzer::summarize(project);
    QCOMPARE(summary.nodeResultCount, 3);
    QCOMPARE(summary.elementResultCount, 3);
    QCOMPARE(summary.maxDisplacementNode, 3);
    QVERIFY(std::fabs(summary.maxDisplacement - kTheoryMaxDisplacement) < 1e-6);
    QVERIFY(std::fabs(summary.maxTension - kTheoryForceElement1) < 0.5);
    QVERIFY(std::fabs(summary.maxCompression - kTheoryForceElement2) < 0.5);
}

void TASResultTests::pageShowsResultsFromProject()
{
    TAS::TASProject project;
    QVERIFY(loadSampleProject(project));

    TAS::ProjectManager manager;
    const QString filePath = sampleProjectPath(QStringLiteral("sample_three_bar_truss_solved.tasproj"));
    QVERIFY(manager.openProject(filePath));

    TAS::ResultPage page;
    page.setProjectManager(&manager);

    QCOMPARE(page.nodeTableRowCount(), 3);
    QCOMPARE(page.elementTableRowCount(), 3);
    QVERIFY(page.currentProblems().isEmpty());

    auto* statusLabel = page.findChild<QLabel*>(QStringLiteral("resultStatus"));
    QVERIFY(statusLabel != nullptr);
    QVERIFY(statusLabel->text().contains(QStringLiteral("节点位移 3")));

    auto* tensionLabel = page.findChild<QLabel*>(QStringLiteral("resultMaxTension"));
    QVERIFY(tensionLabel != nullptr);
    QVERIFY(tensionLabel->text().contains(QStringLiteral("3333.3")));

    auto* compressionLabel = page.findChild<QLabel*>(QStringLiteral("resultMaxCompression"));
    QVERIFY(compressionLabel != nullptr);
    QVERIFY(compressionLabel->text().contains(QStringLiteral("-6009.3")));

    auto* countLabel = page.findChild<QLabel*>(QStringLiteral("resultForceCount"));
    QVERIFY(countLabel != nullptr);
    QVERIFY(countLabel->text().contains(QStringLiteral("拉 1")));

    auto* nodeTable = page.findChild<QTableWidget*>(QStringLiteral("resultNodeTable"));
    QVERIFY(nodeTable != nullptr);
    QCOMPARE(nodeTable->item(2, 0)->text(), QStringLiteral("3"));
    QVERIFY(nodeTable->item(2, 2)->text().startsWith(QStringLiteral("-0.00015")));

    auto* elementTable = page.findChild<QTableWidget*>(QStringLiteral("resultElementTable"));
    QVERIFY(elementTable != nullptr);
    QCOMPARE(elementTable->item(0, 4)->text(), QStringLiteral("拉"));
    QCOMPARE(elementTable->item(1, 4)->text(), QStringLiteral("压"));

    QVERIFY(page.deformedView() != nullptr);
    QCOMPARE(page.deformedView()->displacedNodes().size(), 3);
}

void TASResultTests::pageShowsEmptyState()
{
    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("空工程"));

    TAS::ResultPage page;
    page.setProjectManager(&manager);

    QCOMPARE(page.nodeTableRowCount(), 0);
    QCOMPARE(page.elementTableRowCount(), 0);

    auto* statusLabel = page.findChild<QLabel*>(QStringLiteral("resultStatus"));
    QVERIFY(statusLabel != nullptr);
    QCOMPARE(statusLabel->text(), QStringLiteral("尚无计算结果"));

    auto* problemLabel = page.findChild<QLabel*>(QStringLiteral("resultProblem"));
    QVERIFY(problemLabel != nullptr);
    QVERIFY(!page.currentProblems().isEmpty());

    QString error;
    QVERIFY(!page.exportCsvFile(QStringLiteral("unused.csv"), &error));
    QVERIFY(!error.isEmpty());
}

void TASResultTests::pageImportMarksProjectModified()
{
    TAS::TASProject source;
    QVERIFY(loadSampleProject(source));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("import.tasres"));
    QString error;
    QVERIFY2(TAS::ResultFileIO::exportJson(source, path, &error), qPrintable(error));

    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("导入测试"));
    manager.mutableProject().nodes = source.nodes;
    manager.mutableProject().elements = source.elements;
    manager.markModified(false);

    TAS::ResultPage page;
    page.setProjectManager(&manager);
    QCOMPARE(page.nodeTableRowCount(), 3);
    QVERIFY(!TAS::ResultAnalyzer::hasResults(manager.project()));
    QVERIFY(!manager.isModified());

    QVERIFY2(page.importResultFile(path, &error), qPrintable(error));
    QVERIFY(TAS::ResultAnalyzer::hasResults(manager.project()));
    QVERIFY(manager.isModified());
    QCOMPARE(page.nodeTableRowCount(), 3);
    QVERIFY(page.currentProblems().isEmpty());
}

void TASResultTests::pageAutoScaleUpdatesView()
{
    TAS::TASProject project;
    QVERIFY(loadSampleProject(project));

    TAS::ProjectManager manager;
    QVERIFY(manager.openProject(sampleProjectPath(QStringLiteral("sample_three_bar_truss_solved.tasproj"))));

    TAS::ResultPage page;
    page.setProjectManager(&manager);

    const double before = page.deformedView()->scale();
    page.autoScale();
    const double after = page.deformedView()->scale();

    QVERIFY(after > 0.0);
    QVERIFY(after != before);
    QVERIFY(std::fabs(after - TAS::ResultAnalyzer::suggestScale(manager.project())) < 1e-9);

    page.applyScale(500.0);
    QVERIFY(std::fabs(page.deformedView()->scale() - 500.0) < 1e-9);
}

void TASResultTests::pageRegisteredInMainWindow()
{
    TAS::MainWindow window;
    auto* page = new TAS::ResultPage();
    page->setProjectManager(window.projectManager());

    QVERIFY(window.registerModulePage(QString::fromLatin1(TAS::ModuleKeys::Result), page));
    QCOMPARE(window.modulePage(TAS::ModuleKeys::Result), page);
}

void TASResultTests::captureScreenshotsForDocs()
{
    const QString targetDir = qEnvironmentVariable("TAS_SHOT_DIR");
    if (targetDir.isEmpty())
        QSKIP("未设置 TAS_SHOT_DIR，跳过截图生成");

    TAS::ProjectManager manager;
    QVERIFY(manager.openProject(sampleProjectPath(QStringLiteral("sample_three_bar_truss_solved.tasproj"))));

    TAS::ResultPage page;
    page.setProjectManager(&manager);
    page.autoScale();
    page.resize(1240, 820);
    page.show();
    QTest::qWait(120);

    QVERIFY(page.grab().save(targetDir + QStringLiteral("/成员6_结果展示_变形图.png")));

    auto* tabs = page.findChild<QTabWidget*>(QStringLiteral("resultTabs"));
    QVERIFY(tabs != nullptr);

    tabs->setCurrentIndex(1);
    QTest::qWait(60);
    QVERIFY(page.grab().save(targetDir + QStringLiteral("/成员6_结果展示_节点位移.png")));

    tabs->setCurrentIndex(2);
    QTest::qWait(60);
    QVERIFY(page.grab().save(targetDir + QStringLiteral("/成员6_结果展示_杆件轴力.png")));
}

QTEST_MAIN(TASResultTests)

#include "TASResultTests.moc"
