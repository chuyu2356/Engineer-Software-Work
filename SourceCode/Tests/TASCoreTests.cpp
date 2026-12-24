#include <QtTest>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <cmath>
#include <limits>

#include "Common/ProjectManager.h"
#include "Common/TASProject.h"

namespace
{
    TAS::TASProject makeSampleProject()
    {
        TAS::TASProject project;
        project.name = QStringLiteral("三杆平面桁架");
        project.description = QStringLiteral("单元测试用三杆三角桁架");
        project.unitSystem = QStringLiteral("m-N-Pa");
        project.solver.solverName = QStringLiteral("OpenRadioss");
        project.solver.executablePath = QStringLiteral("C:/OpenRadioss/exec/starter_win64.exe");
        project.solver.enginePath = QStringLiteral("C:/OpenRadioss/exec/engine_win64.exe");
        project.solver.workingDirectory = QStringLiteral("C:/work/tas");
        project.solver.inputFileName = QStringLiteral("tas_model_0000.rad");
        project.solver.outputFileName = QStringLiteral("tas_results.tasres");
        project.solver.analysisMethod = QStringLiteral("dynamic-relaxation");
        project.solver.density = 7850.0;
        project.solver.relaxationPeriod = 0.01;
        project.solver.relaxationTime = 0.2;
        project.solver.threads = 4;
        project.solver.timeoutSeconds = 120;

        project.nodes = {{1, 0.0, 0.0}, {2, 4.0, 0.0}, {3, 2.0, 3.0}};
        project.elements = {
            {1, 1, 2, 2.0e11, 0.001},
            {2, 1, 3, 2.0e11, 0.001},
            {3, 2, 3, 2.0e11, 0.001},
        };
        project.loads = {{3, 0.0, -10000.0}};
        project.boundaryConditions = {{1, true, true}, {2, false, true}};
        project.nodeResults = {{1, 0.0, 0.0}, {2, 0.0, 0.0}, {3, -0.001, -0.006}};
        project.elementResults = {{1, -5000.0}, {2, 8333.333333333334}, {3, 8333.333333333334}};
        return project;
    }

    bool fuzzyEqual(double lhs, double rhs)
    {
        const double scale = std::max(1.0, std::max(std::fabs(lhs), std::fabs(rhs)));
        return std::fabs(lhs - rhs) <= 1.0e-9 * scale;
    }

    QString writeFile(const QTemporaryDir& dir, const QString& name, const QByteArray& contents)
    {
        const QString path = dir.filePath(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return QString();
        file.write(contents);
        file.close();
        return path;
    }
}

class TASCoreTests : public QObject
{
    Q_OBJECT
private slots:
    void defaults();
    void roundTrip();
    void optionalPoissonCompatibility();
    void rejectsInvalidPoisson();
    void loadsBundledSample();
    void rejectsMalformedJson();
    void rejectsWrongFormat();
    void rejectsFutureVersion();
    void managerSaveAndReopen();
    void managerOpenMissingFileFails();
    void managerSaveWithoutPathFails();
};

void TASCoreTests::defaults()
{
    const TAS::TASProject project;
    QCOMPARE(project.name, QStringLiteral("未命名工程"));
    QCOMPARE(project.unitSystem, QStringLiteral("m-N-Pa"));
    QCOMPARE(project.solver.solverName, QStringLiteral("OpenRadioss"));
    QCOMPARE(project.solver.outputFileName, QStringLiteral("tas_results.tasres"));
    QCOMPARE(project.solver.analysisMethod, QStringLiteral("dynamic-relaxation"));
    QCOMPARE(project.solver.threads, 1);
    QCOMPARE(project.solver.timeoutSeconds, 300);
    QVERIFY(project.nodes.isEmpty());
    QVERIFY(project.elements.isEmpty());
    QVERIFY(project.loads.isEmpty());
    QVERIFY(project.boundaryConditions.isEmpty());
    QCOMPARE(TAS::TASProject::FormatVersion, 2);
    QCOMPARE(QString::fromLatin1(TAS::TASProject::FormatName), QStringLiteral("TAS-Project"));
}

void TASCoreTests::roundTrip()
{
    TAS::TASProject source = makeSampleProject();
    source.elements[0].nu = 0.3;

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("roundtrip.tasproj"));

    QString error;
    QVERIFY2(source.save(path, &error), qPrintable(error));
    QVERIFY(QFile::exists(path));

    TAS::TASProject loaded;
    error.clear();
    QVERIFY2(TAS::TASProject::load(path, loaded, &error), qPrintable(error));

    QCOMPARE(loaded.name, source.name);
    QCOMPARE(loaded.description, source.description);
    QCOMPARE(loaded.unitSystem, source.unitSystem);
    QCOMPARE(loaded.solver.solverName, source.solver.solverName);
    QCOMPARE(loaded.solver.executablePath, source.solver.executablePath);
    QCOMPARE(loaded.solver.enginePath, source.solver.enginePath);
    QCOMPARE(loaded.solver.workingDirectory, source.solver.workingDirectory);
    QCOMPARE(loaded.solver.inputFileName, source.solver.inputFileName);
    QCOMPARE(loaded.solver.outputFileName, source.solver.outputFileName);
    QCOMPARE(loaded.solver.analysisMethod, source.solver.analysisMethod);
    QVERIFY(fuzzyEqual(loaded.solver.density, source.solver.density));
    QVERIFY(fuzzyEqual(loaded.solver.relaxationPeriod, source.solver.relaxationPeriod));
    QVERIFY(fuzzyEqual(loaded.solver.relaxationTime, source.solver.relaxationTime));
    QCOMPARE(loaded.solver.threads, source.solver.threads);
    QCOMPARE(loaded.solver.timeoutSeconds, source.solver.timeoutSeconds);

    QCOMPARE(loaded.nodes.size(), source.nodes.size());
    for (int index = 0; index < source.nodes.size(); ++index)
    {
        QCOMPARE(loaded.nodes[index].id, source.nodes[index].id);
        QVERIFY(fuzzyEqual(loaded.nodes[index].x, source.nodes[index].x));
        QVERIFY(fuzzyEqual(loaded.nodes[index].y, source.nodes[index].y));
    }

    QCOMPARE(loaded.elements.size(), source.elements.size());
    for (int index = 0; index < source.elements.size(); ++index)
    {
        QCOMPARE(loaded.elements[index].id, source.elements[index].id);
        QCOMPARE(loaded.elements[index].node1, source.elements[index].node1);
        QCOMPARE(loaded.elements[index].node2, source.elements[index].node2);
        QVERIFY(fuzzyEqual(loaded.elements[index].E, source.elements[index].E));
        QVERIFY(fuzzyEqual(loaded.elements[index].A, source.elements[index].A));
        QCOMPARE(loaded.elements[index].nu.has_value(), source.elements[index].nu.has_value());
        if (source.elements[index].nu)
            QVERIFY(fuzzyEqual(*loaded.elements[index].nu, *source.elements[index].nu));
    }

    QCOMPARE(loaded.loads.size(), source.loads.size());
    QCOMPARE(loaded.loads[0].nodeId, source.loads[0].nodeId);
    QVERIFY(fuzzyEqual(loaded.loads[0].fx, source.loads[0].fx));
    QVERIFY(fuzzyEqual(loaded.loads[0].fy, source.loads[0].fy));

    QCOMPARE(loaded.boundaryConditions.size(), source.boundaryConditions.size());
    QCOMPARE(loaded.boundaryConditions[0].nodeId, source.boundaryConditions[0].nodeId);
    QCOMPARE(loaded.boundaryConditions[0].fixX, source.boundaryConditions[0].fixX);
    QCOMPARE(loaded.boundaryConditions[0].fixY, source.boundaryConditions[0].fixY);
    QCOMPARE(loaded.boundaryConditions[1].fixX, source.boundaryConditions[1].fixX);
    QCOMPARE(loaded.boundaryConditions[1].fixY, source.boundaryConditions[1].fixY);

    QCOMPARE(loaded.nodeResults.size(), source.nodeResults.size());
    QCOMPARE(loaded.nodeResults[2].nodeId, source.nodeResults[2].nodeId);
    QVERIFY(fuzzyEqual(loaded.nodeResults[2].ux, source.nodeResults[2].ux));
    QVERIFY(fuzzyEqual(loaded.nodeResults[2].uy, source.nodeResults[2].uy));

    QCOMPARE(loaded.elementResults.size(), source.elementResults.size());
    QCOMPARE(loaded.elementResults[0].elementId, source.elementResults[0].elementId);
    QVERIFY(fuzzyEqual(loaded.elementResults[0].axialForce, source.elementResults[0].axialForce));
    QVERIFY(fuzzyEqual(loaded.elementResults[1].axialForce, source.elementResults[1].axialForce));
}

void TASCoreTests::optionalPoissonCompatibility()
{
    TAS::TASProject project = makeSampleProject();
    const auto plain = project.toJson();
    for (const auto& value : plain.value("elements").toArray())
        QVERIFY(!value.toObject().contains("nu"));

    // 按团队约定，nu 是 v1/v2 的可选附加字段，不单独提升 version。
    project.elements[0].nu = 0.3;
    project.elements[1].nu = 0.0;
    const auto json = project.toJson();
    QCOMPARE(json.value("version").toInt(), 1);
    const auto encoded = json.value("elements").toArray();
    QCOMPARE(encoded[0].toObject().value("nu").toDouble(), 0.3);
    QVERIFY(encoded[1].toObject().contains("nu"));
    QCOMPARE(encoded[1].toObject().value("nu").toDouble(), 0.0);
    QVERIFY(!encoded[2].toObject().contains("nu"));

    TAS::TASProject loaded;
    QString error;
    QVERIFY2(TAS::TASProject::fromJson(json, loaded, &error), qPrintable(error));
    QVERIFY(loaded.elements[0].nu.has_value());
    QVERIFY(loaded.elements[1].nu.has_value());
    QVERIFY(!loaded.elements[2].nu.has_value());
    QCOMPARE(*loaded.elements[0].nu, 0.3);
    QCOMPARE(*loaded.elements[1].nu, 0.0);

    // 旧工程没有 nu 字段：全部保持未设置。
    TAS::TASProject legacy;
    QVERIFY2(TAS::TASProject::fromJson(plain, legacy, &error), qPrintable(error));
    for (const auto& element : legacy.elements)
        QVERIFY(!element.nu.has_value());

    // 旧独立编辑器在 v1 工程里写出的 nu 也可由公共模型读取，并仍按 v1 保存。
    TAS::TASProject fromOldEditor;
    QVERIFY2(TAS::TASProject::fromJson(json, fromOldEditor, &error), qPrintable(error));
    QCOMPARE(fromOldEditor.toJson().value("version").toInt(), 1);
    QVERIFY(fromOldEditor.toJson().value("elements").toArray()[0].toObject().contains("nu"));

    // v2（多工况）与 nu 同时存在时保持 v2，工况元数据和 nu 都往返。
    project.activeLoadCaseName = QStringLiteral("wind");
    project.inactiveLoadCases = {{QStringLiteral("service"), {{3, -8.0, 0.0}}}};
    const auto multi = project.toJson();
    QCOMPARE(multi.value("version").toInt(), 2);
    TAS::TASProject multiLoaded;
    QVERIFY2(TAS::TASProject::fromJson(multi, multiLoaded, &error), qPrintable(error));
    QCOMPARE(multiLoaded.activeLoadCaseName, QStringLiteral("wind"));
    QCOMPARE(multiLoaded.inactiveLoadCases.size(), 1);
    QVERIFY(multiLoaded.elements[0].nu.has_value());
    QCOMPARE(*multiLoaded.elements[0].nu, 0.3);
    QVERIFY(multiLoaded.elements[1].nu.has_value());
    QCOMPARE(*multiLoaded.elements[1].nu, 0.0);
}

void TASCoreTests::rejectsInvalidPoisson()
{
    TAS::TASProject project = makeSampleProject();
    project.elements[0].nu = 0.3;
    const auto root = project.toJson();

    QVector<QJsonValue> invalid;
    invalid << QJsonValue(QStringLiteral("0.3")) << QJsonValue(true)
            << QJsonValue(QJsonValue::Null) << QJsonValue(QJsonArray{0.3})
            << QJsonValue(std::numeric_limits<double>::infinity());
    for (const auto& bad : invalid)
    {
        auto broken = root;
        auto elements = broken.value("elements").toArray();
        auto first = elements[0].toObject();
        first.insert(QStringLiteral("nu"), bad);
        elements[0] = first;
        broken.insert(QStringLiteral("elements"), elements);
        TAS::TASProject out;
        QString error;
        QVERIFY(!TAS::TASProject::fromJson(broken, out, &error));
        QVERIFY2(error.contains(QStringLiteral("elements[0].nu")), qPrintable(error));
    }

    // 读取只做类型/有限性检查；历史越界值保留，由材料页或求解前校验拦截。
    auto stored = root;
    auto elements = stored.value("elements").toArray();
    auto first = elements[0].toObject();
    first.insert(QStringLiteral("nu"), 0.5);
    elements[0] = first;
    stored.insert(QStringLiteral("elements"), elements);
    TAS::TASProject out;
    QString error;
    QVERIFY2(TAS::TASProject::fromJson(stored, out, &error), qPrintable(error));
    QVERIFY(out.elements[0].nu.has_value());
    QCOMPARE(*out.elements[0].nu, 0.5);
}

void TASCoreTests::loadsBundledSample()
{
    const QString path = QString::fromUtf8(TAS_SAMPLE_DIR) +
                         QStringLiteral("/sample_three_bar_truss.tasproj");
    QVERIFY2(QFile::exists(path), qPrintable(path));

    TAS::TASProject project;
    QString error;
    QVERIFY2(TAS::TASProject::load(path, project, &error), qPrintable(error));

    QCOMPARE(project.name, QStringLiteral("三杆三角桁架示例（草案）"));
    QCOMPARE(project.unitSystem, QStringLiteral("m-N-Pa"));
    QCOMPARE(project.solver.solverName, QStringLiteral("OpenRadioss"));
    QCOMPARE(project.nodes.size(), 3);
    QCOMPARE(project.elements.size(), 3);
    QCOMPARE(project.loads.size(), 1);
    QCOMPARE(project.boundaryConditions.size(), 2);
    QCOMPARE(project.nodes[2].x, 2.0);
    QCOMPARE(project.nodes[2].y, 3.0);
    QVERIFY(fuzzyEqual(project.elements[0].E, 2.0e11));
    QVERIFY(fuzzyEqual(project.elements[0].A, 0.001));
    QVERIFY(!project.elements[0].nu.has_value());
    QVERIFY(fuzzyEqual(project.loads[0].fy, -10000.0));
    QVERIFY(project.boundaryConditions[0].fixX);
    QVERIFY(project.boundaryConditions[0].fixY);
    QVERIFY(!project.boundaryConditions[1].fixX);
    QVERIFY(project.boundaryConditions[1].fixY);
}

void TASCoreTests::rejectsMalformedJson()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = writeFile(dir, QStringLiteral("broken.tasproj"),
                                   QByteArray("{ \"format\": \"TAS-Project\", "));
    QVERIFY(!path.isEmpty());

    TAS::TASProject project;
    QString error;
    QVERIFY(!TAS::TASProject::load(path, project, &error));
    QVERIFY(!error.isEmpty());
}

void TASCoreTests::rejectsWrongFormat()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QJsonObject object{{QStringLiteral("format"), QStringLiteral("Other-Project")},
                             {QStringLiteral("version"), 1},
                             {QStringLiteral("name"), QStringLiteral("x")}};
    const QString path = writeFile(dir, QStringLiteral("wrong-format.tasproj"),
                                   QJsonDocument(object).toJson());
    QVERIFY(!path.isEmpty());

    TAS::TASProject project;
    QString error;
    QVERIFY(!TAS::TASProject::load(path, project, &error));
    QVERIFY(error.contains(QStringLiteral("format")));
}

void TASCoreTests::rejectsFutureVersion()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QJsonObject object{{QStringLiteral("format"), QStringLiteral("TAS-Project")},
                             {QStringLiteral("version"), TAS::TASProject::FormatVersion + 1},
                             {QStringLiteral("name"), QStringLiteral("x")}};
    const QString path = writeFile(dir, QStringLiteral("future.tasproj"),
                                   QJsonDocument(object).toJson());
    QVERIFY(!path.isEmpty());

    TAS::TASProject project;
    QString error;
    QVERIFY(!TAS::TASProject::load(path, project, &error));
    QVERIFY(error.contains(QStringLiteral("版本")));
}

void TASCoreTests::managerSaveAndReopen()
{
    TAS::ProjectManager manager;
    QSignalSpy projectSpy(&manager, &TAS::ProjectManager::projectChanged);
    QSignalSpy modifiedSpy(&manager, &TAS::ProjectManager::modificationChanged);

    QVERIFY(manager.newProject(QStringLiteral("工程 A"), QStringLiteral("描述"), QStringLiteral("m-N-Pa"), true));
    QVERIFY(manager.isModified());
    QCOMPARE(manager.displayName(), QStringLiteral("工程 A"));
    QVERIFY(projectSpy.count() >= 1);
    QVERIFY(modifiedSpy.count() >= 1);

    manager.mutableProject() = makeSampleProject();
    manager.markModified();
    QVERIFY(manager.isModified());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("manager.tasproj"));

    QString error;
    QVERIFY2(manager.saveProjectAs(path, &error), qPrintable(error));
    QVERIFY(!manager.isModified());
    QCOMPARE(manager.filePath(), QFileInfo(path).absoluteFilePath());

    TAS::ProjectManager reopened;
    error.clear();
    QVERIFY2(reopened.openProject(path, &error), qPrintable(error));
    QVERIFY(!reopened.isModified());
    QCOMPARE(reopened.project().name, QStringLiteral("三杆平面桁架"));
    QCOMPARE(reopened.project().nodes.size(), 3);
    QCOMPARE(reopened.project().elements.size(), 3);
    QCOMPARE(reopened.project().loads.size(), 1);
    QCOMPARE(reopened.project().boundaryConditions.size(), 2);
    QCOMPARE(reopened.project().solver.solverName, QStringLiteral("OpenRadioss"));
}

void TASCoreTests::managerOpenMissingFileFails()
{
    TAS::ProjectManager manager;
    QString error;
    QVERIFY(!manager.openProject(QStringLiteral("E:/FastCAE/TrussAnalysisSystem/does-not-exist.tasproj"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(manager.project().nodes.isEmpty());
}

void TASCoreTests::managerSaveWithoutPathFails()
{
    TAS::ProjectManager manager;
    QVERIFY(manager.newProject(QStringLiteral("临时工程")));
    QString error;
    QVERIFY(!manager.saveProject(&error));
    QVERIFY(!error.isEmpty());
    QVERIFY(manager.isModified());
}

QTEST_GUILESS_MAIN(TASCoreTests)

#include "TASCoreTests.moc"
