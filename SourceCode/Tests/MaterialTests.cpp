#include <QtTest>
#include <functional>
#include <QCheckBox>
#include <QTabWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include "Common/ProjectManager.h"
#include "Parameter/MaterialPage.h"
#include "Parameter/ParameterDocument.h"

class MaterialTests : public QObject
{
    Q_OBJECT
    TAS::ParameterDocument document;
    TAS::MaterialPage material{&document};
    TAS::ProjectManager* manager = document.manager();
    QWidget* page = &material;
    QTableWidget* table = page->findChild<QTableWidget*>("materialTable");
    QPushButton* edit = page->findChild<QPushButton*>("editMaterial");

    QTableWidget* nodes = page->findChild<QTableWidget*>("nodeParameterTable");
    QPushButton* editNode = page->findChild<QPushButton*>("editNodeCoordinates");
    QTabWidget* tabs = page->findChild<QTabWidget*>("parameterTabs");

    void interact(QPushButton* button, const std::function<void(QDialog*)>& action)
    {
        QVERIFY(button->isEnabled());
        bool opened = false;
        QTimer timer;
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, this, [&] {
            auto* dialog = page->findChild<QDialog*>();
            if (!dialog) return;
            opened = true;
            action(dialog);
            if (dialog->isVisible()) dialog->reject();
        });
        timer.start(0);
        button->click();
        QVERIFY(opened);
    }

    void confirm(QDialog* dialog, const QString& error = {})
    {
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        QCOMPARE(dialog->isVisible(), !error.isEmpty());
        if (!error.isEmpty())
        {
            const auto message = dialog->findChild<QLabel*>("parameterError")->text();
            QVERIFY2(message.contains(error), qPrintable(message));
        }
    }

    void submit(QString modulus, QString area, QString poisson = {}, QString error = {})
    {
        interact(edit, [&](QDialog* dialog) {
            if (!modulus.isNull()) dialog->findChild<QLineEdit*>("modulus")->setText(modulus);
            if (!area.isNull()) dialog->findChild<QLineEdit*>("area")->setText(area);
            if (!poisson.isNull()) dialog->findChild<QLineEdit*>("poisson")->setText(poisson);
            confirm(dialog, error);
        });
    }

    void moveNode(int row, const QString& x, const QString& y, const QString& error = {})
    {
        tabs->setCurrentIndex(1);
        nodes->selectRow(row);
        interact(editNode, [&](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("nodeX")->setText(x);
            dialog->findChild<QLineEdit*>("nodeY")->setText(y);
            confirm(dialog, error);
        });
    }

private slots:
    void init()
    {
        QVERIFY(table && edit && nodes && editNode && tabs);
        tabs->setCurrentIndex(0);
        QVERIFY(document.fromJson(TAS::TASProject().toJson()));
        QCOMPARE(table->rowCount(), 0);
        QVERIFY(!edit->isEnabled());
        QCOMPARE(nodes->rowCount(), 0);
        QVERIFY(!editNode->isEnabled());
        TAS::TASProject p;
        p.name = "M3";
        p.unitSystem = "mm-N-MPa";
        p.nodes = {{1,0,0}, {2,1,0}, {3,1,1}};
        p.elements = {{42,1,2,210000,70}, {7,2,3,190000,80}};
        p.nodeResults = {{2,1,1}};
        p.elementResults = {{7,20}};
        QVERIFY(document.fromJson(p.toJson()));
        QCOMPARE(table->rowCount(), 2);
        QVERIFY(table->horizontalHeaderItem(2)->text().contains("MPa"));
        table->selectRow(1);
    }

    void sampleRoundTrip()
    {
        QVERIFY(document.openProjectFile(QStringLiteral(TAS_SAMPLE_DIR "/sample_three_bar_truss.tasproj")));
        QCOMPARE(table->rowCount(), 3);
        table->selectAll();
        QVERIFY(!document.poisson(0).has_value());
        QVERIFY(!document.toJson()["elements"].toArray()[0].toObject().contains("nu"));
        QCOMPARE(nodes->horizontalHeaderItem(1)->text(), QString("X (m)"));
        submit("2.1e11", "1.2e-3", "0.3");
        moveNode(2, "-2.5", "3.2e0");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("copy.tasproj");
        QVERIFY(document.saveProjectAsFile(path));
        QVERIFY(document.openProjectFile(path));
        QCOMPARE(manager->project().elements.size(), 3);
        for (const auto& e : manager->project().elements)
        {
            QCOMPARE(e.E, 2.1e11);
            QCOMPARE(e.A, 0.0012);
        }
        for (int row = 0; row < 3; ++row)
            QVERIFY(document.poisson(row) && *document.poisson(row) == 0.3);
        const auto& p = manager->project();
        QCOMPARE(p.nodes[2].id, 3);
        QCOMPARE(p.nodes[2].x, -2.5);
        QCOMPARE(p.nodes[2].y, 3.2);
        QCOMPARE(p.elements[1].node2, 3);
        QCOMPARE(p.loads[0].nodeId, 3);
        QCOMPARE(p.loads[0].fy, -10000.);
        QCOMPARE(p.boundaryConditions.size(), 2);
        QCOMPARE(nodes->item(2,1)->text(), QString("-2.5"));
        QCOMPARE(table->item(2,4)->text(), QString("0.3"));
    }

    void multiCaseRoundTrip()
    {
        auto p = manager->project();
        p.activeLoadCaseName = "service";
        p.loads = {{2, 0, -15}};
        p.inactiveLoadCases = {{"wind", {{3, -8, 0}}}};
        p.boundaryConditions = {{1, true, true}, {2, false, true}};
        auto root = p.toJson();
        QCOMPARE(root["version"].toInt(), 2);
        root["extra"] = QStringLiteral("preserved");
        auto elements = root["elements"].toArray();
        auto first = elements[0].toObject();
        first["tag"] = "keep";
        elements[0] = first;
        root["elements"] = elements;
        QVERIFY(document.fromJson(root));
        table->selectAll();
        submit("201000", "60", "0.27");
        moveNode(2, "2", "3");
        QTemporaryDir dir;
        const auto file = dir.filePath("cases.tasproj");
        QVERIFY(dir.isValid());
        QVERIFY(document.saveProjectAsFile(file));
        QVERIFY(document.openProjectFile(file));
        const auto saved = document.toJson();
        for (const auto& key : {"version", "activeLoadCaseName", "inactiveLoadCases", "loads",
                                "boundaryConditions", "solver", "extra"})
            QCOMPARE(saved[key], root.value(key));
        QCOMPARE(saved["elements"].toArray()[0].toObject()["tag"].toString(), QString("keep"));
        QVERIFY(manager->project().nodeResults.isEmpty());
        QVERIFY(manager->project().elementResults.isEmpty());
        QVERIFY(document.poisson(1) && *document.poisson(1) == 0.27);
        TAS::TASProject shared;
        QVERIFY(TAS::TASProject::load(file, shared));
        QCOMPARE(shared.elements[1].E, 201000.);
        QCOMPARE(shared.elements[0].A, 60.);
        QCOMPARE(shared.nodes[2].y, 3.);
        QCOMPARE(shared.inactiveLoadCases[0].loads[0].fx, -8.);
    }

    void failedFileOperationKeepsChanges()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        submit("205000", "88", "0");
        const auto before = document.toJson();
        QString error;
        QVERIFY(!document.saveProjectAsFile(dir.filePath("missing/failed.tasproj"), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!document.openProjectFile(dir.filePath("missing.tasproj"), &error));
        auto broken = before;
        auto elements = broken["elements"].toArray();
        auto first = elements[0].toObject();
        first["nu"] = "bad";
        elements[0] = first;
        broken["elements"] = elements;
        QVERIFY(!document.fromJson(broken, &error));
        QCOMPARE(document.toJson(), before);
        QVERIFY(manager->isModified());
        QVERIFY(document.poisson(1).has_value());
        QCOMPARE(*document.poisson(1), 0.);
    }

    void singleAndReopen()
    {
        submit("2.05e5", "12.5");
        QVERIFY(manager->isModified());
        const auto& p = manager->project();
        QVERIFY(p.nodeResults.isEmpty() && p.elementResults.isEmpty());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("material.tasproj");
        QVERIFY(document.saveProjectAsFile(path));
        QVERIFY(document.fromJson(TAS::TASProject().toJson()));
        QVERIFY(table->horizontalHeaderItem(3)->text().contains("(m²)"));
        QVERIFY(document.openProjectFile(path));
        QCOMPARE(p.elements.size(), 2);
        QCOMPARE(p.elements[0].E, 210000.);
        QCOMPARE(p.elements[0].A, 70.);
        QCOMPARE(p.elements[1].id, 7);
        QCOMPARE(p.elements[1].E, 205000.);
        QCOMPARE(p.elements[1].A, 12.5);
        QCOMPARE(table->item(1,3)->text(), QString("12.5"));
    }

    void mixedBatch()
    {
        table->selectAll();
        submit({}, "2e2");
        const auto& elements = manager->project().elements;
        QCOMPARE(elements[0].E, 210000.);
        QCOMPARE(elements[1].E, 190000.);
        QCOMPARE(elements[0].A, 200.);
        QCOMPARE(elements[1].A, 200.);
    }

    void unchanged()
    {
        submit({}, {});
        QVERIFY(!manager->isModified());
        QCOMPARE(manager->project().elementResults.size(), 1);
    }

    void invalid_data()
    {
        QTest::addColumn<QString>("bad");
        QTest::newRow("empty") << QString("");
        QTest::newRow("whitespace") << QString("  ");
        QTest::newRow("zero") << QString("0");
        QTest::newRow("negative") << QString("-1");
        QTest::newRow("nan") << QString("NaN");
        QTest::newRow("infinite") << QString("inf");
        QTest::newRow("overflow") << QString("1e999");
        QTest::newRow("underflow") << QString("1e-999");
        QTest::newRow("letters") << QString("x");
    }

    void invalid()
    {
        QFETCH(QString, bad);
        const auto before = document.toJson();
        submit(bad, "30", "0.3", "杆件 7 的弹性模量");
        submit("1e5", bad, "0.3", "杆件 7 的截面面积");
        QVERIFY(!manager->isModified());
        QCOMPARE(document.toJson(), before);
    }

    void invalidMixedBatch()
    {
        manager->mutableProject().elements[1].E = 0;
        manager->markModified(false);
        QVERIFY(table->item(1,5)->text().contains("E"));
        table->selectAll();
        submit({}, "55", {}, "杆件 7");
        QCOMPARE(manager->project().elements[0].A, 70.);
        QVERIFY(!manager->isModified());
        submit("200000", "55");
        QCOMPARE(manager->project().elements[1].E, 200000.);
        QCOMPARE(manager->project().elements[0].A, 55.);
    }

    void positiveLimits()
    {
        submit("1e-12", "1e-20");
        const auto& e = manager->project().elements[1];
        QVERIFY(e.E == 1e-12);
        QVERIFY(e.A == 1e-20);
    }

    void poissonRange_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<bool>("accepted");
        QTest::newRow("below-min") << QString("-1.01") << false;
        QTest::newRow("min") << QString("-1") << false;
        QTest::newRow("above-min") << QString("-0.999999") << true;
        QTest::newRow("zero") << QString("0") << true;
        QTest::newRow("below-max") << QString("0.499999") << true;
        QTest::newRow("max") << QString("0.5") << false;
        QTest::newRow("above-max") << QString("0.51") << false;
        QTest::newRow("nan") << QString("NaN") << false;
        QTest::newRow("inf") << QString("-inf") << false;
        QTest::newRow("overflow") << QString("1e999") << false;
        QTest::newRow("text") << QString("a") << false;
    }

    void poissonRange()
    {
        QFETCH(QString, input);
        QFETCH(bool, accepted);
        const auto before = document.toJson();
        submit({}, {}, input, accepted ? QString() : QString("杆件 7 的泊松比"));
        QCOMPARE(manager->isModified(), accepted);
        if (!accepted)
        {
            QCOMPARE(document.toJson(), before);
            return;
        }
        const auto& project = manager->project();
        QCOMPARE(project.elements[1].E, 190000.);
        QCOMPARE(project.elements[1].A, 80.);
        TAS::ParameterDocument copy;
        QVERIFY(copy.fromJson(document.toJson()));
        QVERIFY(copy.poisson(1).has_value());
        QCOMPARE(*copy.poisson(1), input.toDouble());
        QVERIFY(!copy.poisson(0).has_value());
        table->selectRow(1);
        submit({}, {}, "");
        QVERIFY(!document.poisson(1).has_value());
        QVERIFY(!document.toJson()["elements"].toArray()[1].toObject().contains("nu"));
    }

    void mixedPoisson()
    {
        document.setPoisson(0, 0.2);
        manager->markModified(false);
        table->selectAll();
        submit({}, "90");
        QVERIFY(document.poisson(0) && *document.poisson(0) == 0.2);
        QVERIFY(!document.poisson(1));
        table->selectAll();
        interact(edit, [&](QDialog* dialog) {
            dialog->findChild<QCheckBox*>("clearPoisson")->setChecked(true);
            confirm(dialog);
        });
        QVERIFY(!document.poisson(0) && !document.poisson(1));
    }

    void zeroPoissonRoundTrip()
    {
        table->selectAll();
        submit("2.0e5", "10", "0");
        const auto json = document.toJson();
        QCOMPARE(json["version"].toInt(), 1);
        for (const auto& value : json["elements"].toArray())
        {
            QVERIFY(value.toObject().contains("nu"));
            QCOMPARE(value.toObject().value("nu").toDouble(), 0.0);
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("zero-nu.tasproj");
        QVERIFY(document.saveProjectAsFile(path));
        QVERIFY(document.openProjectFile(path));
        for (int row = 0; row < table->rowCount(); ++row)
        {
            QVERIFY(document.poisson(row).has_value());
            QCOMPARE(*document.poisson(row), 0.0);
        }
        TAS::TASProject shared;
        QVERIFY(TAS::TASProject::load(path, shared));
        QCOMPARE(shared.elements.size(), 2);
        QVERIFY(shared.elements.at(0).nu.has_value() && shared.elements.at(1).nu.has_value());
        QCOMPARE(*shared.elements.at(0).nu, 0.0);
        QCOMPARE(*shared.elements.at(1).nu, 0.0);
    }

    void badStoredPoisson()
    {
        const auto& p = manager->project();
        auto root = p.toJson();
        auto elements = root["elements"].toArray();
        auto e = elements[1].toObject();
        e["nu"] = "0.3";
        elements[1] = e;
        root["elements"] = elements;
        TAS::ParameterDocument copy;
        QString error;
        QVERIFY(!copy.fromJson(root, &error));
        QVERIFY(error.contains("elements[1].nu"));
        document.setPoisson(1, 0.5);
        manager->markModified(false);
        QVERIFY(table->item(1,5)->text().contains("ν"));
        table->selectAll();
        submit({}, "25", {}, "杆件 7 的泊松比");
        QCOMPARE(p.elements[0].A, 70.);
        QVERIFY(!manager->isModified());
        submit({}, "25", "0.25");
        QCOMPARE(p.elements[0].A, 25.);
        QCOMPARE(table->item(1,5)->text(), QString("有效"));
    }

    void invalidNode_data()
    {
        QTest::addColumn<QString>("x");
        QTest::addColumn<QString>("y");
        QTest::addColumn<QString>("expected");
        QTest::newRow("empty-x") << QString("") << QString("1") << QString("X 坐标");
        QTest::newRow("blank-y") << QString("-3") << QString("  ") << QString("Y 坐标");
        QTest::newRow("nan") << QString("NaN") << QString("2") << QString("X 坐标");
        QTest::newRow("inf") << QString("1") << QString("inf") << QString("Y 坐标");
        QTest::newRow("overflow") << QString("1e400") << QString("1") << QString("X 坐标");
        QTest::newRow("collapse-start") << QString("0") << QString("0") << QString("杆件 42");
        QTest::newRow("collapse-end") << QString("1") << QString("1") << QString("杆件 7");
    }

    void invalidNode()
    {
        QFETCH(QString, x);
        QFETCH(QString, y);
        QFETCH(QString, expected);
        const auto before = document.toJson();
        moveNode(1, x, y, expected);
        QVERIFY(!manager->isModified());
        QCOMPARE(document.toJson(), before);
    }

    void nodeChange()
    {
        QCOMPARE(nodes->horizontalHeaderItem(2)->text(), QString("Y (mm)"));
        const auto& p = manager->project();
        QSignalSpy changes(manager, &TAS::ProjectManager::projectChanged);
        moveNode(1, "1", "0");
        QCOMPARE(changes.count(), 0);
        QCOMPARE(p.nodeResults.size(), 1);
        moveNode(1, "0", "-1.25e2");
        QCOMPARE(changes.count(), 1);
        QVERIFY(manager->isModified());
        QCOMPARE(p.nodes[1].x, 0.);
        QCOMPARE(p.nodes[1].y, -125.);
        QVERIFY(p.nodeResults.isEmpty() && p.elementResults.isEmpty());
    }

    void cancelAndRefresh()
    {
        const auto before = document.toJson();
        interact(edit, [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("modulus")->setText("50000");
            dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel)->click();
        });
        QCOMPARE(document.toJson(), before);
        QVERIFY(!manager->isModified());
        tabs->setCurrentIndex(1);
        nodes->selectRow(2);
        interact(editNode, [&](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("nodeY")->setText("10");
            QVERIFY(document.fromJson(TAS::TASProject().toJson()));
            QVERIFY(!dialog->isVisible());
        });
        QCOMPARE(nodes->rowCount(), 0);
        QVERIFY(manager->project().nodes.isEmpty() && !manager->isModified());
    }
};

QTEST_MAIN(MaterialTests)
#include "MaterialTests.moc"
