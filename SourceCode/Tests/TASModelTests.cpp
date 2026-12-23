#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

#include "Common/ProjectManager.h"
#include "Common/TASProject.h"
#include "Model/ModelImporter.h"
#include "Model/ModelService.h"

namespace
{
    QString modelPath(const QString& name)
    {
        return QDir(QString::fromUtf8(TAS_MODEL_DIR)).filePath(name);
    }

    QString invalidPath(const QString& name)
    {
        return QDir(QString::fromUtf8(TAS_MODEL_TEST_DIR)).filePath(QStringLiteral("invalid/") + name);
    }

    bool fuzzyEqual(double first, double second, double tolerance = 1.0e-9)
    {
        const double scale = std::max(1.0, std::max(std::fabs(first), std::fabs(second)));
        return std::fabs(first - second) <= tolerance * scale;
    }

    QString makeWritableDirectory(const QString& name)
    {
        const QString path = QDir(QCoreApplication::applicationDirPath())
                                 .filePath(QStringLiteral("tas-model-test-data/") + name);
        QDir(path).removeRecursively();
        QDir().mkpath(path);
        return path;
    }

    bool parseTextCsv(const QString& text, TAS::ImportedGeometry& geometry,
                      QString* error = nullptr, QString* code = nullptr)
    {
        return TAS::ModelImporter::parseCsv(text.toUtf8(), geometry, error, code);
    }
}

class TASModelTests : public QObject
{
    Q_OBJECT
private slots:
    void csvImportSimple();
    void csvImportCantilever();
    void csvBomCrlfWhitespaceAccepted();
    void csvEmptyRejected();
    void csvBadColumnCountRejected();
    void csvBadCoordinateRejected();
    void csvDuplicateNodeRejected();
    void csvUnknownNodeRejected();
    void csvSelfLoopRejected();
    void csvZeroLengthRejected();
    void csvMissingSectionRejected();
    void gmshImportSimple();
    void gmshProjectionWarning();
    void gmshUnsupportedVersionRejected();
    void gmshBinaryRejected();
    void gmshTriangleRejected();
    void gmshMalformedRejected();
    void importFileErrors();
    void replaceGeometryPreservesEaAndClearsDependents();
    void addAndUpdateNode();
    void nodeRenameCascadesReferences();
    void removeNodeBlockedWhenReferenced();
    void elementCrudAndValidation();
    void geometryAnalysisValid();
    void geometryAnalysisDetectsDisconnectedAndIsolated();
    void projectSaveReopenImportedGeometry();
};

void TASModelTests::csvImportSimple()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY2(TAS::ModelImporter::importFile(modelPath(QStringLiteral("truss_simple.tasmodel.csv")),
                                            geometry, &error, &code), qPrintable(error));
    QCOMPARE(code, QString());
    QCOMPARE(geometry.formatName, QStringLiteral("TAS 模型 CSV"));
    QCOMPARE(geometry.nodes.size(), 5);
    QCOMPARE(geometry.elements.size(), 7);
    QCOMPARE(geometry.nodes.at(4).id, 5);
    QVERIFY(fuzzyEqual(geometry.nodes.at(4).x, 3.0));
    QVERIFY(fuzzyEqual(geometry.nodes.at(4).y, 1.5));
    QCOMPARE(geometry.elements.at(6).id, 7);
    QCOMPARE(geometry.elements.at(6).node1, 3);
    QCOMPARE(geometry.elements.at(6).node2, 5);
    for (const TAS::Element& element : geometry.elements)
    {
        QCOMPARE(element.E, 0.0);
        QCOMPARE(element.A, 0.0);
    }
    QVERIFY(geometry.warnings.isEmpty());
}

void TASModelTests::csvImportCantilever()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QVERIFY2(TAS::ModelImporter::importFile(modelPath(QStringLiteral("truss_cantilever.tasmodel.csv")),
                                            geometry, &error), qPrintable(error));
    QCOMPARE(geometry.nodes.size(), 6);
    QCOMPARE(geometry.elements.size(), 9);
    QCOMPARE(geometry.nodes.last().id, 6);
    QVERIFY(fuzzyEqual(geometry.nodes.last().x, 4.0));
    QVERIFY(fuzzyEqual(geometry.nodes.last().y, 2.0));
}

void TASModelTests::csvBomCrlfWhitespaceAccepted()
{
    const QString text = QStringLiteral(
        "# UTF-8 BOM + CRLF + 空白\r\n"
        " [nodes] \r\n"
        " ID , X , Y \r\n"
        " 10 , -2.5 , 1.25 \r\n"
        " 20 , 3.5 , -4.75 \r\n"
        "\r\n"
        "# 注释行\r\n"
        "[elements]\r\n"
        "id,node1,node2\r\n"
        "100,10,20\r\n");
    QByteArray raw = QByteArray("\xEF\xBB\xBF") + text.toUtf8();
    TAS::ImportedGeometry geometry;
    QString error;
    QVERIFY2(TAS::ModelImporter::parseCsv(raw, geometry, &error), qPrintable(error));
    QCOMPARE(geometry.nodes.size(), 2);
    QCOMPARE(geometry.elements.size(), 1);
    QCOMPARE(geometry.nodes.at(0).id, 10);
    QVERIFY(fuzzyEqual(geometry.nodes.at(0).x, -2.5));
    QVERIFY(fuzzyEqual(geometry.nodes.at(1).y, -4.75));
    QCOMPARE(geometry.elements.at(0).id, 100);
}

void TASModelTests::csvEmptyRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::parseCsv(QByteArray(), geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("FILE_EMPTY"));
    QVERIFY(error.contains(QStringLiteral("为空")));
}

void TASModelTests::csvBadColumnCountRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("bad_column_count.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("CSV_COLUMN_COUNT"));
    QVERIFY(error.contains(QStringLiteral("第 3 行")));
}

void TASModelTests::csvBadCoordinateRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("bad_coordinate.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("INVALID_COORDINATE"));
    QVERIFY(error.contains(QStringLiteral("第 3 行")));
    QVERIFY(error.contains(QStringLiteral("不是有限数值")));
}

void TASModelTests::csvDuplicateNodeRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("duplicate_node.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("DUPLICATE_NODE_ID"));
    QVERIFY(error.contains(QStringLiteral("节点编号 1 重复")));
}

void TASModelTests::csvUnknownNodeRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("unknown_node.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("UNKNOWN_ELEMENT_NODE"));
    QVERIFY(error.contains(QStringLiteral("不存在的节点 99")));
}

void TASModelTests::csvSelfLoopRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("self_loop.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("SELF_LOOP"));
    QVERIFY(error.contains(QStringLiteral("不允许自环")));
}

void TASModelTests::csvZeroLengthRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("zero_length.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("ZERO_LENGTH_ELEMENT"));
    QVERIFY(error.contains(QStringLiteral("坐标重合")));
}

void TASModelTests::csvMissingSectionRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("missing_section.csv")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("CSV_SCHEMA_ERROR"));
    QVERIFY(error.contains(QStringLiteral("[ELEMENTS]")));
}

void TASModelTests::gmshImportSimple()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY2(TAS::ModelImporter::importFile(modelPath(QStringLiteral("truss_simple.msh")),
                                            geometry, &error, &code), qPrintable(error));
    QCOMPARE(code, QString());
    QCOMPARE(geometry.formatName, QStringLiteral("Gmsh 2.2 ASCII"));
    QCOMPARE(geometry.nodes.size(), 5);
    QCOMPARE(geometry.elements.size(), 7);
    QCOMPARE(geometry.nodes.at(3).id, 4);
    QVERIFY(fuzzyEqual(geometry.nodes.at(3).x, 1.0));
    QVERIFY(fuzzyEqual(geometry.nodes.at(3).y, 1.5));
    QCOMPARE(geometry.elements.at(0).id, 1);
    QCOMPARE(geometry.elements.at(0).node1, 1);
    QCOMPARE(geometry.elements.at(0).node2, 2);
    QCOMPARE(geometry.elements.at(6).id, 7);
    QCOMPARE(geometry.elements.at(6).node1, 3);
    QCOMPARE(geometry.elements.at(6).node2, 5);
    for (const TAS::Element& element : geometry.elements)
    {
        QCOMPARE(element.E, 0.0);
        QCOMPARE(element.A, 0.0);
    }
    QVERIFY(geometry.warnings.isEmpty());
}

void TASModelTests::gmshProjectionWarning()
{
    const QByteArray raw = QByteArray(
        "$MeshFormat\n2.2 0 8\n$EndMeshFormat\n"
        "$Nodes\n2\n1 0 0 5\n2 3 4 -2\n$EndNodes\n"
        "$Elements\n1\n7 1 0 1 2\n$EndElements\n");
    TAS::ImportedGeometry geometry;
    QString error;
    QVERIFY2(TAS::ModelImporter::parseGmsh22(raw, geometry, &error), qPrintable(error));
    QCOMPARE(geometry.nodes.size(), 2);
    QVERIFY(fuzzyEqual(geometry.nodes.at(1).x, 3.0));
    QVERIFY(fuzzyEqual(geometry.nodes.at(1).y, 4.0));
    QCOMPARE(geometry.warnings.size(), 1);
    QVERIFY(geometry.warnings.first().contains(QStringLiteral("Z 坐标")));
}

void TASModelTests::gmshUnsupportedVersionRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("gmsh_v41.msh")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("UNSUPPORTED_GMSH_VERSION"));
    QVERIFY(error.contains(QStringLiteral("4.1")));
}

void TASModelTests::gmshBinaryRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("gmsh_binary.msh")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("UNSUPPORTED_GMSH_BINARY"));
    QVERIFY(error.contains(QStringLiteral("二进制")));
}

void TASModelTests::gmshTriangleRejected()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(invalidPath(QStringLiteral("gmsh_triangle.msh")),
                                            geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("UNSUPPORTED_ELEMENT_TYPE"));
    QVERIFY(error.contains(QStringLiteral("类型为 2")));
    QVERIFY(error.contains(QStringLiteral("type 1")));
}

void TASModelTests::gmshMalformedRejected()
{
    const QByteArray raw = QByteArray(
        "$MeshFormat\n2.2 0 8\n$EndMeshFormat\n$Nodes\n2\n1 0 0 0\n2 1 0 0\n$EndNodes\n"
        "$Elements\n1\n1 1 0 1 2\n");
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::parseGmsh22(raw, geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("GMSH_SYNTAX_ERROR"));
    QVERIFY(error.contains(QStringLiteral("$EndElements")));
}

void TASModelTests::importFileErrors()
{
    TAS::ImportedGeometry geometry;
    QString error;
    QString code;
    QVERIFY(!TAS::ModelImporter::importFile(modelPath(QStringLiteral("not-exist.csv")), geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("FILE_NOT_FOUND"));
    QVERIFY(error.contains(QStringLiteral("找不到模型文件")));

    QVERIFY(!TAS::ModelImporter::importFile(modelPath(QStringLiteral("README.md")), geometry, &error, &code));
    QCOMPARE(code, QStringLiteral("UNSUPPORTED_FORMAT"));
    QVERIFY(error.contains(QStringLiteral(".md")));
}

void TASModelTests::replaceGeometryPreservesEaAndClearsDependents()
{
    TAS::ProjectManager manager;
    QVERIFY(manager.newProject(QStringLiteral("保留工程"), QStringLiteral("描述"),
                               QStringLiteral("mm-N-MPa"), false));
    TAS::TASProject& project = manager.mutableProject();
    project.nodes = {{1, 0.0, 0.0}, {2, 2.0, 0.0}, {3, 0.0, 2.0}};
    project.elements = {{1, 1, 2, 100.0, 0.1}, {2, 2, 3, 200.0, 0.2}};
    project.loads = {{3, 1.0, -2.0}};
    project.boundaryConditions = {{1, true, true}};
    project.nodeResults = {{1, 0.0, 0.0}};
    project.elementResults = {{1, 3.0}};

    TAS::ImportedGeometry geometry;
    QString error;
    QVERIFY2(TAS::ModelImporter::importFile(modelPath(QStringLiteral("truss_simple.tasmodel.csv")),
                                            geometry, &error), qPrintable(error));
    QVERIFY2(TAS::ModelService::replaceGeometry(manager, geometry, &error), qPrintable(error));
    const TAS::TASProject& result = manager.project();
    QCOMPARE(result.nodes.size(), 5);
    QCOMPARE(result.elements.size(), 7);
    QCOMPARE(result.name, QStringLiteral("保留工程"));
    QCOMPARE(result.description, QStringLiteral("描述"));
    QCOMPARE(result.unitSystem, QStringLiteral("mm-N-MPa"));
    QVERIFY(result.loads.isEmpty());
    QVERIFY(result.boundaryConditions.isEmpty());
    QVERIFY(result.nodeResults.isEmpty());
    QVERIFY(result.elementResults.isEmpty());
    QCOMPARE(result.elements.at(0).E, 100.0);
    QCOMPARE(result.elements.at(0).A, 0.1);
    QCOMPARE(result.elements.at(1).E, 200.0);
    QCOMPARE(result.elements.at(1).A, 0.2);
    for (int index = 2; index < result.elements.size(); ++index)
    {
        QCOMPARE(result.elements.at(index).E, 0.0);
        QCOMPARE(result.elements.at(index).A, 0.0);
    }
    QVERIFY(manager.isModified());
}

void TASModelTests::addAndUpdateNode()
{
    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("手工建模"), QString(), QStringLiteral("m-N-Pa"), false);
    QString error;
    QVERIFY2(TAS::ModelService::addNode(manager, {1, 0.0, 0.0}, &error), qPrintable(error));
    QVERIFY2(TAS::ModelService::addNode(manager, {2, 3.0, 4.0}, &error), qPrintable(error));
    QCOMPARE(manager.project().nodes.size(), 2);
    QVERIFY(manager.isModified());

    QVERIFY(!TAS::ModelService::addNode(manager, {1, 9.0, 9.0}, &error));
    QVERIFY(error.contains(QStringLiteral("节点编号 1 已存在")));
    QCOMPARE(manager.project().nodes.size(), 2);

    QVERIFY2(TAS::ModelService::updateNode(manager, 2, {2, 6.0, 8.0}, &error), qPrintable(error));
    QVERIFY(fuzzyEqual(manager.project().nodes.at(1).x, 6.0));
    QVERIFY(fuzzyEqual(manager.project().nodes.at(1).y, 8.0));

    QVERIFY(!TAS::ModelService::updateNode(manager, 2, {1, 1.0, 1.0}, &error));
    QVERIFY(error.contains(QStringLiteral("不能改为重复编号")));
    QVERIFY(!TAS::ModelService::updateNode(manager, 99, {99, 1.0, 1.0}, &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));
}

void TASModelTests::nodeRenameCascadesReferences()
{
    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("改号"), QString(), QStringLiteral("m-N-Pa"), false);
    TAS::TASProject& project = manager.mutableProject();
    project.nodes = {{1, 0.0, 0.0}, {2, 2.0, 0.0}};
    project.elements = {{1, 1, 2, 0.0, 0.0}};
    project.loads = {{2, 10.0, -20.0}};
    project.boundaryConditions = {{2, true, false}};
    project.nodeResults = {{2, 0.1, 0.2}};
    project.elementResults = {{1, 5.0}};
    manager.markModified(true);

    QString error;
    QVERIFY2(TAS::ModelService::updateNode(manager, 2, {9, 2.0, 0.0}, &error), qPrintable(error));
    const TAS::TASProject& result = manager.project();
    QCOMPARE(result.nodes.at(1).id, 9);
    QCOMPARE(result.elements.at(0).node2, 9);
    QCOMPARE(result.loads.at(0).nodeId, 9);
    QCOMPARE(result.boundaryConditions.at(0).nodeId, 9);
    QVERIFY(result.nodeResults.isEmpty());
    QVERIFY(result.elementResults.isEmpty());
}

void TASModelTests::removeNodeBlockedWhenReferenced()
{
    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("删除"), QString(), QStringLiteral("m-N-Pa"), false);
    TAS::TASProject& project = manager.mutableProject();
    project.nodes = {{1, 0.0, 0.0}, {2, 2.0, 0.0}, {9, 5.0, 5.0}};
    project.elements = {{1, 1, 2, 0.0, 0.0}};
    project.loads = {{2, 0.0, -1.0}};
    project.boundaryConditions = {{1, true, true}};
    manager.markModified(false);
    QString error;
    QVERIFY(!TAS::ModelService::removeNode(manager, 1, &error));
    QVERIFY(error.contains(QStringLiteral("杆件 [1]")));
    QVERIFY(error.contains(QStringLiteral("支座约束")));
    QCOMPARE(manager.project().nodes.size(), 3);
    QVERIFY(!manager.isModified());

    QVERIFY(!TAS::ModelService::removeNode(manager, 2, &error));
    QVERIFY(error.contains(QStringLiteral("节点荷载")));
    QCOMPARE(manager.project().nodes.size(), 3);

    QVERIFY2(TAS::ModelService::removeNode(manager, 9, &error), qPrintable(error));
    QCOMPARE(manager.project().nodes.size(), 2);
    QVERIFY(manager.isModified());
    QVERIFY(!TAS::ModelService::removeNode(manager, 9, &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));
}

void TASModelTests::elementCrudAndValidation()
{
    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("杆件"), QString(), QStringLiteral("m-N-Pa"), false);
    for (const TAS::Node& node : QVector<TAS::Node>{{1, 0.0, 0.0}, {2, 3.0, 4.0}, {3, 6.0, 0.0}, {4, 0.0, 0.0}})
        QVERIFY(TAS::ModelService::addNode(manager, node));
    QString error;
    QVERIFY2(TAS::ModelService::addElement(manager, {1, 1, 2, 10.0, 0.5}, &error), qPrintable(error));
    QVERIFY(manager.project().nodeResults.isEmpty());
    QVERIFY(!TAS::ModelService::addElement(manager, {1, 2, 3, 10.0, 0.5}, &error));
    QVERIFY(error.contains(QStringLiteral("已存在")));
    QVERIFY(!TAS::ModelService::addElement(manager, {2, 99, 2, 0.0, 0.0}, &error));
    QVERIFY(error.contains(QStringLiteral("起始节点 99 不存在")));
    QVERIFY(!TAS::ModelService::addElement(manager, {2, 2, 2, 0.0, 0.0}, &error));
    QVERIFY(error.contains(QStringLiteral("不能相同")));
    QVERIFY(!TAS::ModelService::addElement(manager, {2, 1, 4, 0.0, 0.0}, &error));
    QVERIFY(error.contains(QStringLiteral("坐标重合")));
    QCOMPARE(manager.project().elements.size(), 1);
    QVERIFY(fuzzyEqual(TAS::ModelService::elementLength(manager.project(), manager.project().elements.first()), 5.0));

    manager.mutableProject().elementResults = {{1, 42.0}};
    QVERIFY2(TAS::ModelService::updateElement(manager, 1, {2, 1, 3, 10.0, 0.5}, &error), qPrintable(error));
    QCOMPARE(manager.project().elements.size(), 1);
    QCOMPARE(manager.project().elements.first().id, 2);
    QCOMPARE(manager.project().elements.first().node2, 3);
    QCOMPARE(manager.project().elements.first().E, 10.0);
    QCOMPARE(manager.project().elements.first().A, 0.5);
    QVERIFY(manager.project().elementResults.isEmpty());

    QVERIFY2(TAS::ModelService::addElement(manager, {3, 2, 3, 0.0, 0.0}, &error), qPrintable(error));
    QVERIFY(!TAS::ModelService::updateElement(manager, 3, {2, 2, 3, 0.0, 0.0}, &error));
    QVERIFY(error.contains(QStringLiteral("不能改为重复编号")));
    QVERIFY2(TAS::ModelService::removeElement(manager, 2, &error), qPrintable(error));
    QCOMPARE(manager.project().elements.size(), 1);
    QCOMPARE(manager.project().elements.first().id, 3);
    QVERIFY(!TAS::ModelService::removeElement(manager, 2, &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));
}

void TASModelTests::geometryAnalysisValid()
{
    TAS::ProjectManager manager;
    manager.newProject();
    TAS::ImportedGeometry geometry;
    QString error;
    QVERIFY(TAS::ModelImporter::importFile(modelPath(QStringLiteral("truss_simple.tasmodel.csv")),
                                           geometry, &error));
    QVERIFY(TAS::ModelService::replaceGeometry(manager, geometry, &error));
    const TAS::GeometryReport report = TAS::ModelService::analyze(manager.project());
    QCOMPARE(report.nodeCount, 5);
    QCOMPARE(report.elementCount, 7);
    QCOMPARE(report.connectedComponentCount, 1);
    QVERIFY(report.isolatedNodeIds.isEmpty());
    QVERIFY(report.warnings.isEmpty());
    QVERIFY(fuzzyEqual(report.minX, 0.0));
    QVERIFY(fuzzyEqual(report.maxX, 4.0));
    QVERIFY(fuzzyEqual(report.minY, 0.0));
    QVERIFY(fuzzyEqual(report.maxY, 1.5));
    QVERIFY(fuzzyEqual(report.width(), 4.0));
    QVERIFY(fuzzyEqual(report.height(), 1.5));
    QVERIFY(fuzzyEqual(report.minLength, std::sqrt(3.25)));
    QVERIFY(fuzzyEqual(report.maxLength, 2.0));

    int length2Count = 0;
    int diagonalCount = 0;
    for (const TAS::Element& element : manager.project().elements)
    {
        const double length = TAS::ModelService::elementLength(manager.project(), element);
        if (fuzzyEqual(length, 2.0))
            ++length2Count;
        if (fuzzyEqual(length, std::sqrt(3.25)))
            ++diagonalCount;
    }
    QCOMPARE(length2Count, 3);
    QCOMPARE(diagonalCount, 4);
}

void TASModelTests::geometryAnalysisDetectsDisconnectedAndIsolated()
{
    TAS::TASProject project;
    project.nodes = {{1, 0.0, 0.0}, {2, 1.0, 0.0}, {3, 3.0, 0.0}, {4, 4.0, 0.0}};
    project.elements = {{1, 1, 2, 0.0, 0.0}};
    const TAS::GeometryReport report = TAS::ModelService::analyze(project);
    QCOMPARE(report.nodeCount, 4);
    QCOMPARE(report.elementCount, 1);
    QCOMPARE(report.connectedComponentCount, 3);
    QCOMPARE(report.isolatedNodeIds, QVector<int>({3, 4}));
    QCOMPARE(report.warnings.size(), 2);
    QVERIFY(report.warnings.join(QStringLiteral("|")).contains(QStringLiteral("不连通")));
    QVERIFY(report.warnings.join(QStringLiteral("|")).contains(QStringLiteral("孤立节点：3、4")));
    QVERIFY(fuzzyEqual(report.minLength, 1.0));
    QVERIFY(fuzzyEqual(report.maxLength, 1.0));

    const TAS::GeometryReport empty = TAS::ModelService::analyze(TAS::TASProject());
    QVERIFY(!empty.hasGeometry());
    QCOMPARE(empty.warnings.size(), 1);
}

void TASModelTests::projectSaveReopenImportedGeometry()
{
    TAS::ProjectManager manager;
    manager.newProject(QStringLiteral("导入后保存"), QStringLiteral("模型往返测试"),
                       QStringLiteral("m-N-Pa"), false);
    TAS::ImportedGeometry geometry;
    QString error;
    QVERIFY(TAS::ModelImporter::importFile(modelPath(QStringLiteral("truss_simple.tasmodel.csv")),
                                           geometry, &error));
    QVERIFY(TAS::ModelService::replaceGeometry(manager, geometry, &error));
    manager.mutableProject().elements[0].E = 2.1e11;
    manager.mutableProject().elements[0].A = 0.01;
    manager.markModified(true);
    const QString dir = makeWritableDirectory(QStringLiteral("roundtrip"));
    QVERIFY(!dir.isEmpty());
    const QString path = dir + QStringLiteral("/imported.tasproj");
    QVERIFY2(manager.saveProjectAs(path, &error), qPrintable(error));
    QVERIFY(!manager.isModified());
    TAS::TASProject reopened;
    QVERIFY2(TAS::TASProject::load(path, reopened, &error), qPrintable(error));
    QCOMPARE(reopened.nodes.size(), 5);
    QCOMPARE(reopened.elements.size(), 7);
    QCOMPARE(reopened.nodes.at(3).id, 4);
    QVERIFY(fuzzyEqual(reopened.nodes.at(3).x, 1.0));
    QVERIFY(fuzzyEqual(reopened.nodes.at(3).y, 1.5));
    QCOMPARE(reopened.elements.at(0).node1, 1);
    QCOMPARE(reopened.elements.at(0).node2, 2);
    QCOMPARE(reopened.elements.at(0).E, 2.1e11);
    QCOMPARE(reopened.elements.at(0).A, 0.01);
    QCOMPARE(reopened.elements.at(6).node2, 5);
}

QTEST_MAIN(TASModelTests)

#include "TASModelTests.moc"
