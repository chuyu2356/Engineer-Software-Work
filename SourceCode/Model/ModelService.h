#pragma once

#include "Common/ProjectManager.h"
#include "Common/TASDataTypes.h"
#include "Model/ModelImporter.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace TAS
{
    /**
     * @brief 模型几何诊断结果。只做节点/杆件层面的检查，不替代成员7的求解前统一校验。
     */
    struct GeometryReport
    {
        int nodeCount = 0;
        int elementCount = 0;
        int connectedComponentCount = 0;
        double minX = 0.0;
        double minY = 0.0;
        double maxX = 0.0;
        double maxY = 0.0;
        double minLength = 0.0;
        double maxLength = 0.0;
        QVector<int> isolatedNodeIds;
        QStringList warnings;

        bool hasGeometry() const { return nodeCount > 0 || elementCount > 0; }
        double width() const { return maxX - minX; }
        double height() const { return maxY - minY; }
    };

    /**
     * @brief 成员2：在 ProjectManager 上进行桁架几何数据的增删改和诊断。
     *
     * 所有成功修改都会清除已失效的节点/杆件结果，并调用 markModified(true)。
     * 失败时不修改工程数据。E/A 的具体材料合法性属于成员3/成员7，本类只保证有限且允许导入时的 0 占位值。
     */
    class ModelService
    {
    public:
        static bool validateNode(const Node& node, QString* error = nullptr);
        static bool validateElement(const QVector<Node>& nodes, const Element& element,
                                    QString* error = nullptr);

        static bool replaceGeometry(ProjectManager& manager, const ImportedGeometry& geometry,
                                    QString* error = nullptr);

        static bool addNode(ProjectManager& manager, const Node& node, QString* error = nullptr);
        static bool updateNode(ProjectManager& manager, int originalId, const Node& updated,
                               QString* error = nullptr);
        static bool removeNode(ProjectManager& manager, int id, QString* error = nullptr);

        static bool addElement(ProjectManager& manager, const Element& element, QString* error = nullptr);
        static bool updateElement(ProjectManager& manager, int originalId, const Element& updated,
                                  QString* error = nullptr);
        static bool removeElement(ProjectManager& manager, int id, QString* error = nullptr);

        static double elementLength(const TASProject& project, const Element& element);
        static GeometryReport analyze(const TASProject& project);

    private:
        static void clearResults(TASProject& project);
        static bool fail(QString* error, const QString& message);
    };
}
