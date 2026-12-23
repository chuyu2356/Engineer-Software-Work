#pragma once

#include "Common/TASDataTypes.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace TAS
{
    /**
     * @brief 一次成功导入得到的纯几何数据。
     *
     * 导入器只生成节点和杆件连接关系，不生成材料、荷载或结果。
     * 导入杆件的 E、A 均置为 0，由成员3的材料与截面模块继续设置。
     */
    struct ImportedGeometry
    {
        QVector<Node> nodes;
        QVector<Element> elements;
        QString formatName;
        QStringList warnings;
    };

    /**
     * @brief 成员2：桁架几何模型导入器。
     *
     * 支持：
     * - TAS 模型 CSV：包含 [NODES]、[ELEMENTS] 两段的 UTF-8 CSV；
     * - Gmsh 2.2 ASCII：只接受两节点一维线单元（element type 1）。
     *
     * 导入采用“先完整解析并校验，再返回数据”的策略；失败时不产生半成品。
     */
    class ModelImporter
    {
    public:
        static bool importFile(const QString& filePath, ImportedGeometry& geometry,
                               QString* error = nullptr, QString* errorCode = nullptr);

        static bool parseCsv(const QByteArray& utf8Data, ImportedGeometry& geometry,
                             QString* error = nullptr, QString* errorCode = nullptr);

        static bool parseGmsh22(const QByteArray& utf8Data, ImportedGeometry& geometry,
                                QString* error = nullptr, QString* errorCode = nullptr);

        static bool validateGeometry(const QVector<Node>& nodes, const QVector<Element>& elements,
                                     QString* error = nullptr, QString* errorCode = nullptr);
    };
}
