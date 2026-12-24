#include "Common/ProjectManager.h"
#include "Parameter/MaterialModule.h"
#ifdef TAS_PARAMETER_TEST_SOLVER
#include "Solver/OpenRadiossDeck.h"
#endif

#include <QtTest>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <functional>
#include <memory>

class MaterialIntegrationTests : public QObject
{
    Q_OBJECT
    std::unique_ptr<TAS::MainWindow> window;
    TAS::ProjectManager* manager;
    QWidget* page;
    QTableWidget* elements;
    QTableWidget* nodes;
    const QString sample = QStringLiteral(TAS_SAMPLE_DIR "/sample_three_bar_truss.tasproj");

    void edit(const char* buttonName, const std::function<void(QDialog*)>& action)
    {
        auto* button = page->findChild<QPushButton*>(buttonName);
        QVERIFY(button && button->isEnabled());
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

    static void confirm(QDialog* dialog)
    {
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    }

private slots:
    void init()
    {
        window = std::make_unique<TAS::MainWindow>();
        manager = window->projectManager();
        auto* placeholder = window->modulePage(TAS::ModuleKeys::Material);
        QVERIFY(TAS::installMaterialPage(*window));
        page = window->modulePage(TAS::ModuleKeys::Material);
        QVERIFY(page && page != placeholder);
        elements = page->findChild<QTableWidget*>("materialTable");
        nodes = page->findChild<QTableWidget*>("nodeParameterTable");
        QVERIFY(elements && nodes);
        QCOMPARE(elements->rowCount(), 0);
        QVERIFY(window->openProjectFile(sample));
        window->showModulePage(TAS::ModuleKeys::Material);
        auto* stack = window->findChild<QStackedWidget*>("pageStack");
        QVERIFY(stack && stack->currentWidget() == page);
        QCOMPARE(elements->rowCount(), 3);
        QCOMPARE(nodes->rowCount(), 3);
    }

    void cleanup() { window.reset(); }

    void sharedEditAndReopen()
    {
        auto& project = manager->mutableProject();
        project.nodeResults = {{3, 0, -0.1}};
        project.elementResults = {{1, 100}};
        project.inactiveLoadCases = {{"wind", {{3, -8, 0}}}};
        manager->markModified(false);
        QSignalSpy changes(manager, &TAS::ProjectManager::projectChanged);
        elements->selectAll();
        edit("editMaterial", [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("modulus")->setText("2.1e11");
            dialog->findChild<QLineEdit*>("area")->setText("0.0012");
            dialog->findChild<QLineEdit*>("poisson")->setText("0.29");
            confirm(dialog);
        });
        QCOMPARE(changes.count(), 1);
        QVERIFY(manager->isModified());
        QVERIFY(project.nodeResults.isEmpty() && project.elementResults.isEmpty());
        for (const auto& e : project.elements)
        {
            QCOMPARE(e.E, 2.1e11);
            QCOMPARE(e.A, 0.0012);
            QVERIFY(e.nu.has_value());
            QCOMPARE(*e.nu, 0.29);
        }
        page->findChild<QTabWidget*>("parameterTabs")->setCurrentIndex(1);
        nodes->selectRow(2);
        edit("editNodeCoordinates", [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("nodeY")->setText("3.2");
            confirm(dialog);
        });
        QCOMPARE(changes.count(), 2);
        QCOMPARE(project.nodes.at(2).y, 3.2);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("shared.tasproj");
        QVERIFY(window->saveProjectAsFile(file));
        QVERIFY(!manager->isModified());
        QVERIFY(window->openProjectFile(sample));
        QCOMPARE(project.nodes.at(2).y, 3.);
        QVERIFY(!project.elements.at(0).nu.has_value());
        QVERIFY(window->openProjectFile(file));
        QCOMPARE(elements->item(1, 3)->text(), QString("0.0012"));
        QCOMPARE(nodes->item(2, 2)->text(), QString("3.2"));
        QCOMPARE(project.elements.at(2).E, 2.1e11);
        QVERIFY(project.elements.at(0).nu.has_value());
        QCOMPARE(*project.elements.at(0).nu, 0.29);
        QCOMPARE(elements->item(0, 4)->text(), QString("0.29"));
        QCOMPARE(project.loads.at(0).fy, -10000.);
        QCOMPARE(project.boundaryConditions.size(), 2);
        QCOMPARE(project.inactiveLoadCases.size(), 1);
        QCOMPARE(project.inactiveLoadCases.first().loads.first().fx, -8.);
    }

#ifdef TAS_PARAMETER_TEST_SOLVER
    void solverInputUsesEditedParameters()
    {
        elements->selectAll();
        edit("editMaterial", [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("modulus")->setText("1.95e11");
            dialog->findChild<QLineEdit*>("area")->setText("0.0025");
            dialog->findChild<QLineEdit*>("poisson")->setText("0.28");
            confirm(dialog);
        });
        QString deck, error;
        QVERIFY2(TAS::OpenRadiossDeck::generateStarter(manager->project(), &deck, &error), qPrintable(error));
        const auto lines = deck.split('\n');
        const int material = lines.indexOf("/MAT/LAW1/1");
        const int section = lines.indexOf("/PROP/TYPE2/1");
        QVERIFY(material >= 0 && section >= 0);
        QCOMPARE(lines.value(material + 3).left(20).toDouble(), 1.95e11);
        QVERIFY(qAbs(lines.value(material + 3).mid(20, 20).toDouble() - 0.28) < 1e-12);
        QCOMPARE(lines.value(section + 2).left(20).toDouble(), 0.0025);
    }
#endif

    void externalChangesRefreshPage()
    {
        auto& project = manager->mutableProject();
        project.unitSystem = "mm-N-MPa";
        project.elements = {{7, 2, 1, 205000, 72}};
        project.elements[0].nu = 0.27;
        project.nodes = {{1, 0, 0}, {2, 120, 0}};
        manager->markModified();
        QCOMPARE(elements->rowCount(), 1);
        QCOMPARE(nodes->rowCount(), 2);
        QCOMPARE(elements->item(0, 0)->text(), QString("7"));
        QCOMPARE(elements->item(0, 3)->text(), QString("72"));
        QCOMPARE(elements->item(0, 4)->text(), QString("0.27"));
        QVERIFY(elements->horizontalHeaderItem(2)->text().contains("MPa"));
        QCOMPARE(nodes->horizontalHeaderItem(1)->text(), QString("X (mm)"));
        QCOMPARE(nodes->item(1, 1)->text(), QString("120"));
    }

    void poissonEditsSharedProject()
    {
        QSignalSpy changes(manager, &TAS::ProjectManager::projectChanged);
        elements->selectRow(0);
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            QVERIFY(ratio && ratio->isEnabled());
            QVERIFY(ratio->placeholderText().contains("未设置"));
            ratio->setText("0.5");
            confirm(dialog);
            QVERIFY(dialog->isVisible());
            QVERIFY(dialog->findChild<QLabel*>("parameterError")->text().contains("泊松比"));
            ratio->setText("0.3");
            confirm(dialog);
            QVERIFY(!dialog->isVisible());
        });
        QCOMPARE(changes.count(), 1);
        QVERIFY(manager->isModified());
        QVERIFY(manager->project().elements.at(0).nu.has_value());
        QCOMPARE(*manager->project().elements.at(0).nu, 0.3);
        QCOMPARE(elements->item(0, 4)->text(), QString("0.3"));

        elements->selectRow(0);
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            QVERIFY(ratio && ratio->isEnabled());
            QCOMPARE(ratio->text(), QString("0.3"));
            ratio->clear();
            confirm(dialog);
        });
        QVERIFY(!manager->project().elements.at(0).nu.has_value());
        QCOMPARE(elements->item(0, 4)->text(), QString("未设置"));
        QVERIFY(!manager->project().toJson()["elements"].toArray()[0].toObject().contains("nu"));
    }

    void embeddedZeroSurvivesReopen()
    {
        elements->selectRow(1);
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            QVERIFY(ratio->isEnabled());
            ratio->setText("0");
            confirm(dialog);
            QVERIFY(!dialog->isVisible());
        });
        auto& project = manager->project();
        QVERIFY(project.elements.at(1).nu.has_value());
        QCOMPARE(*project.elements.at(1).nu, 0.0);
        QVERIFY(!project.elements.at(0).nu.has_value());
        QVERIFY(!project.elements.at(2).nu.has_value());
        QCOMPARE(elements->item(1, 4)->text(), QString("0"));
        QCOMPARE(elements->item(0, 4)->text(), QString("未设置"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("explicit-zero-nu.tasproj");
        QVERIFY(window->saveProjectAsFile(file));
        TAS::TASProject disk;
        QString error;
        QVERIFY2(TAS::TASProject::load(file, disk, &error), qPrintable(error));
        QVERIFY(disk.elements.at(1).nu.has_value());
        QCOMPARE(*disk.elements.at(1).nu, 0.0);
        QVERIFY(!disk.elements.at(0).nu.has_value());
        QFile saved(file);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const auto root = QJsonDocument::fromJson(saved.readAll()).object();
        QVERIFY(root.value("elements").toArray()[1].toObject().contains("nu"));
        QCOMPARE(root.value("elements").toArray()[1].toObject().value("nu").toDouble(), 0.0);
        QVERIFY(!root.value("elements").toArray()[0].toObject().contains("nu"));
        QCOMPARE(root.value("version").toInt(), 1);

        QVERIFY(window->openProjectFile(sample));
        QVERIFY(!manager->project().elements.at(1).nu.has_value());
        QVERIFY(window->openProjectFile(file));
        QVERIFY(manager->project().elements.at(1).nu.has_value());
        QCOMPARE(*manager->project().elements.at(1).nu, 0.0);
        QVERIFY(!manager->project().elements.at(0).nu.has_value());
        QCOMPARE(elements->item(1, 4)->text(), QString("0"));
    }

    void embeddedPoissonMixedFields()
    {
        auto& project = manager->mutableProject();
        project.elements[0].nu = 0.2;
        manager->markModified(false);
        QCOMPARE(elements->item(0, 4)->text(), QString("0.2"));
        QCOMPARE(elements->item(1, 4)->text(), QString("未设置"));

        elements->selectAll();
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            auto* clear = dialog->findChild<QCheckBox*>("clearPoisson");
            QVERIFY(ratio->isEnabled());
            QVERIFY(ratio->text().isEmpty());
            QVERIFY(ratio->placeholderText().contains("多个值"));
            QVERIFY(clear && !clear->isChecked());
            dialog->findChild<QLineEdit*>("area")->setText("0.0015");
            confirm(dialog);
        });
        // 混合值留空保留各杆原值。
        QCOMPARE(project.elements.at(0).A, 0.0015);
        QVERIFY(project.elements.at(0).nu.has_value());
        QCOMPARE(*project.elements.at(0).nu, 0.2);
        QVERIFY(!project.elements.at(1).nu.has_value());
        QVERIFY(!project.elements.at(2).nu.has_value());

        // 混合时填写统一值可批量设置。
        elements->selectAll();
        edit("editMaterial", [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("poisson")->setText("0.33");
            confirm(dialog);
        });
        for (const auto& e : project.elements)
        {
            QVERIFY(e.nu.has_value());
            QCOMPARE(*e.nu, 0.33);
        }

        // 单杆清空后回到未设置。
        elements->selectRow(0);
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            QCOMPARE(ratio->text(), QString("0.33"));
            ratio->clear();
            confirm(dialog);
        });
        QVERIFY(!project.elements.at(0).nu.has_value());
        QCOMPARE(elements->item(0, 4)->text(), QString("未设置"));
        QVERIFY(project.elements.at(1).nu.has_value());

        // 混合状态勾选清除后所有所选杆件的 nu 都被移除。
        elements->selectAll();
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            auto* clear = dialog->findChild<QCheckBox*>("clearPoisson");
            QVERIFY(clear);
            clear->setChecked(true);
            QVERIFY(!ratio->isEnabled());
            confirm(dialog);
        });
        for (const auto& e : project.elements)
            QVERIFY(!e.nu.has_value());
        QCOMPARE(elements->item(0, 4)->text(), QString("未设置"));
    }

    void embeddedStoredInvalidPoissonIsFlagged()
    {
        auto& project = manager->mutableProject();
        project.elements[0].nu = 0.5;
        manager->markModified(false);
        QCOMPARE(elements->item(0, 5)->text(), QString("ν 无效"));
        elements->selectRow(0);
        edit("editMaterial", [](QDialog* dialog) {
            auto* ratio = dialog->findChild<QLineEdit*>("poisson");
            QCOMPARE(ratio->text(), QString("0.5"));
            confirm(dialog);
            QVERIFY(dialog->isVisible());
            QVERIFY(dialog->findChild<QLabel*>("parameterError")->text().contains("泊松比"));
        });
        QVERIFY(project.elements.at(0).nu.has_value());
        QCOMPARE(*project.elements.at(0).nu, 0.5);
        QVERIFY(!manager->isModified());
        elements->selectRow(0);
        edit("editMaterial", [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("poisson")->setText("0.25");
            confirm(dialog);
            QVERIFY(!dialog->isVisible());
        });
        QVERIFY(project.elements.at(0).nu.has_value());
        QCOMPARE(*project.elements.at(0).nu, 0.25);
        QCOMPARE(elements->item(0, 5)->text(), QString("有效"));
        QVERIFY(manager->isModified());
    }

    void legacyStandalonePoissonIsReadable()
    {
        QFile input(sample);
        QVERIFY(input.open(QIODevice::ReadOnly));
        QJsonParseError parse;
        auto root = QJsonDocument::fromJson(input.readAll(), &parse).object();
        QCOMPARE(parse.error, QJsonParseError::NoError);
        QCOMPARE(root.value("version").toInt(), 1);
        auto elementsJson = root.value("elements").toArray();
        auto first = elementsJson[0].toObject();
        first.insert("nu", 0.31);
        elementsJson[0] = first;
        auto second = elementsJson[1].toObject();
        second.insert("nu", 0.0);
        elementsJson[1] = second;
        root.insert("elements", elementsJson);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("legacy-standalone.tasproj");
        QFile output(file);
        QVERIFY(output.open(QIODevice::WriteOnly));
        output.write(QJsonDocument(root).toJson());
        output.close();

        QVERIFY(window->openProjectFile(file));
        QCOMPARE(elements->item(0, 4)->text(), QString("0.31"));
        QCOMPARE(elements->item(1, 4)->text(), QString("0"));
        QCOMPARE(elements->item(2, 4)->text(), QString("未设置"));
        QVERIFY(manager->project().elements.at(1).nu.has_value());
        QCOMPARE(*manager->project().elements.at(1).nu, 0.0);

        const auto savedFile = dir.filePath("legacy-standalone-resaved.tasproj");
        QVERIFY(window->saveProjectAsFile(savedFile));
        TAS::TASProject saved;
        QVERIFY(TAS::TASProject::load(savedFile, saved));
        QVERIFY(saved.elements.at(0).nu.has_value());
        QCOMPARE(*saved.elements.at(0).nu, 0.31);
        QVERIFY(saved.elements.at(1).nu.has_value());
        QCOMPARE(*saved.elements.at(1).nu, 0.0);
        QVERIFY(!saved.elements.at(2).nu.has_value());
        // 按最新团队约定，nu 是 v1/v2 的可选附加字段，旧编辑器 v1 文件另存仍为 v1。
        QCOMPARE(saved.toJson().value("version").toInt(), 1);
    }

    void invalidBatchPreservesResults()
    {
        manager->mutableProject().elementResults = {{1, 100}};
        manager->markModified(false);
        const auto before = manager->project().toJson();
        elements->selectAll();
        edit("editMaterial", [](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("modulus")->setText("1e11");
            dialog->findChild<QLineEdit*>("area")->setText("0");
            confirm(dialog);
            QVERIFY(dialog->isVisible());
            QVERIFY(dialog->findChild<QLabel*>("parameterError")->text().contains("截面面积"));
        });
        QCOMPARE(manager->project().toJson(), before);
        QVERIFY(!manager->isModified());
    }

    void switchDuringEdit()
    {
        elements->selectRow(2);
        edit("editMaterial", [&](QDialog* dialog) {
            dialog->findChild<QLineEdit*>("area")->setText("5");
            QVERIFY(manager->newProject("empty", {}, "m-N-Pa", false));
            QVERIFY(!dialog->isVisible());
        });
        QCOMPARE(elements->rowCount(), 0);
        QCOMPARE(nodes->rowCount(), 0);
        QVERIFY(!manager->isModified());
        QVERIFY(window->openProjectFile(sample));
        QCOMPARE(manager->project().elements.at(2).A, 0.001);
    }
};

QTEST_MAIN(MaterialIntegrationTests)
#include "MaterialIntegrationTests.moc"
