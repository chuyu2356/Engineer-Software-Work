#include "Result/ResultFileIO.h"

#include "Result/ResultAnalyzer.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStringList>

#include <cmath>
#include <limits>

namespace TAS
{
    namespace
    {
        bool setError(QString* error, const QString& message)
        {
            if (error != nullptr)
                *error = message;
            return false;
        }

        bool readInt(const QJsonValue& value, const QString& context, int& out, QString* error)
        {
            if (!value.isDouble())
                return setError(error, QStringLiteral("%1 必须为整数。").arg(context));
            const double number = value.toDouble();
            if (!std::isfinite(number) || std::floor(number) != number ||
                number < static_cast<double>(std::numeric_limits<int>::min()) ||
                number > static_cast<double>(std::numeric_limits<int>::max()))
            {
                return setError(error, QStringLiteral("%1 不是有效整数。").arg(context));
            }
            out = static_cast<int>(number);
            return true;
        }

        bool readDouble(const QJsonValue& value, const QString& context, double& out, QString* error)
        {
            if (!value.isDouble())
                return setError(error, QStringLiteral("%1 必须为数值。").arg(context));
            out = value.toDouble();
            if (!std::isfinite(out))
                return setError(error, QStringLiteral("%1 不是有效有限数值。").arg(context));
            return true;
        }

        QString csvField(const QString& value)
        {
            if (!value.contains(QLatin1Char(',')) && !value.contains(QLatin1Char('"')) &&
                !value.contains(QLatin1Char('\n')) && !value.contains(QLatin1Char('\r')))
            {
                return value;
            }
            QString escaped = value;
            escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
            return QStringLiteral("\"%1\"").arg(escaped);
        }

        QString forceStateText(double axialForce)
        {
            constexpr double tolerance = 1e-9;
            if (axialForce > tolerance)
                return QStringLiteral("拉");
            if (axialForce < -tolerance)
                return QStringLiteral("压");
            return QStringLiteral("零杆");
        }

        bool writeFile(const QString& filePath, const QByteArray& data, bool withBom, QString* error)
        {
            QSaveFile file(filePath);
            if (!file.open(QIODevice::WriteOnly))
                return setError(error, QStringLiteral("无法写入文件：%1").arg(file.errorString()));

            if (withBom)
            {
                // Excel 不认 UTF-8 的猜测，前面不加 BOM 的话中文列名和“拉/压”会变乱码。
                const QByteArray bom("\xEF\xBB\xBF", 3);
                if (file.write(bom) != bom.size())
                {
                    file.cancelWriting();
                    return setError(error, QStringLiteral("写入文件失败：%1").arg(file.errorString()));
                }
            }

            if (file.write(data) != data.size())
            {
                file.cancelWriting();
                return setError(error, QStringLiteral("写入文件失败：%1").arg(file.errorString()));
            }

            if (!file.commit())
                return setError(error, QStringLiteral("提交文件失败：%1").arg(file.errorString()));

            return true;
        }
    }

    QJsonObject ResultFileIO::toJson(const TASProject& project)
    {
        QJsonObject root;
        root.insert(QStringLiteral("format"), QString::fromLatin1(FormatName));
        root.insert(QStringLiteral("version"), FormatVersion);
        root.insert(QStringLiteral("project"), project.name);
        root.insert(QStringLiteral("unitSystem"), project.unitSystem);
        root.insert(QStringLiteral("solver"), project.solver.solverName);
        root.insert(QStringLiteral("generatedAt"),
                    QDateTime::currentDateTime().toString(Qt::ISODate));

        QJsonArray nodeArray;
        for (const NodeResult& result : project.nodeResults)
        {
            QJsonObject object;
            object.insert(QStringLiteral("nodeId"), result.nodeId);
            object.insert(QStringLiteral("ux"), result.ux);
            object.insert(QStringLiteral("uy"), result.uy);
            nodeArray.append(object);
        }
        root.insert(QStringLiteral("nodeResults"), nodeArray);

        QJsonArray elementArray;
        for (const ElementResult& result : project.elementResults)
        {
            QJsonObject object;
            object.insert(QStringLiteral("elementId"), result.elementId);
            object.insert(QStringLiteral("axialForce"), result.axialForce);
            elementArray.append(object);
        }
        root.insert(QStringLiteral("elementResults"), elementArray);

        return root;
    }

    bool ResultFileIO::fromJson(const QJsonObject& root, QVector<NodeResult>& nodeResults,
                                QVector<ElementResult>& elementResults, QString* error)
    {
        // 先认门牌号：format 不对就直接退回去，别硬解析后面的字段。
        if (root.value(QStringLiteral("format")).toString() != QLatin1String(FormatName))
            return setError(error, QStringLiteral("不是有效的 TAS 结果文件：format 字段缺失或不匹配。"));

        const QJsonValue versionValue = root.value(QStringLiteral("version"));
        if (!versionValue.isDouble())
            return setError(error, QStringLiteral("结果文件缺少有效的 version 字段。"));

        const double version = versionValue.toDouble();
        if (!std::isfinite(version) || std::floor(version) != version || version < 1)
            return setError(error, QStringLiteral("结果文件版本号无效。"));
        if (version > FormatVersion)
        {
            return setError(error, QStringLiteral("结果文件版本 %1 高于当前支持的版本 %2。")
                                       .arg(static_cast<int>(version))
                                       .arg(FormatVersion));
        }

        const QJsonValue nodeValue = root.value(QStringLiteral("nodeResults"));
        if (!nodeValue.isArray())
            return setError(error, QStringLiteral("结果文件缺少 nodeResults 数组。"));

        QVector<NodeResult> parsedNodes;
        const QJsonArray nodeArray = nodeValue.toArray();
        parsedNodes.reserve(nodeArray.size());
        for (int index = 0; index < nodeArray.size(); ++index)
        {
            if (!nodeArray.at(index).isObject())
                return setError(error, QStringLiteral("nodeResults[%1] 必须为对象。").arg(index));

            const QJsonObject object = nodeArray.at(index).toObject();
            const QString prefix = QStringLiteral("nodeResults[%1].").arg(index);
            NodeResult result;
            if (!readInt(object.value(QStringLiteral("nodeId")), prefix + QStringLiteral("nodeId"),
                         result.nodeId, error) ||
                !readDouble(object.value(QStringLiteral("ux")), prefix + QStringLiteral("ux"),
                            result.ux, error) ||
                !readDouble(object.value(QStringLiteral("uy")), prefix + QStringLiteral("uy"),
                            result.uy, error))
            {
                return false;
            }
            parsedNodes.append(result);
        }

        const QJsonValue elementValue = root.value(QStringLiteral("elementResults"));
        if (!elementValue.isArray())
            return setError(error, QStringLiteral("结果文件缺少 elementResults 数组。"));

        QVector<ElementResult> parsedElements;
        const QJsonArray elementArray = elementValue.toArray();
        parsedElements.reserve(elementArray.size());
        for (int index = 0; index < elementArray.size(); ++index)
        {
            if (!elementArray.at(index).isObject())
                return setError(error, QStringLiteral("elementResults[%1] 必须为对象。").arg(index));

            const QJsonObject object = elementArray.at(index).toObject();
            const QString prefix = QStringLiteral("elementResults[%1].").arg(index);
            ElementResult result;
            if (!readInt(object.value(QStringLiteral("elementId")), prefix + QStringLiteral("elementId"),
                         result.elementId, error) ||
                !readDouble(object.value(QStringLiteral("axialForce")), prefix + QStringLiteral("axialForce"),
                            result.axialForce, error))
            {
                return false;
            }
            parsedElements.append(result);
        }

        nodeResults = parsedNodes;
        elementResults = parsedElements;
        return true;
    }

    bool ResultFileIO::readFile(const QString& filePath, QVector<NodeResult>& nodeResults,
                                QVector<ElementResult>& elementResults, QString* error)
    {
        if (filePath.trimmed().isEmpty())
            return setError(error, QStringLiteral("结果文件路径为空。"));

        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly))
            return setError(error, QStringLiteral("无法读取结果文件：%1").arg(file.errorString()));

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError)
        {
            return setError(error, QStringLiteral("结果文件 JSON 解析失败（位置 %1）：%2")
                                       .arg(parseError.offset)
                                       .arg(parseError.errorString()));
        }
        if (!document.isObject())
            return setError(error, QStringLiteral("结果文件根节点必须为 JSON 对象。"));

        return fromJson(document.object(), nodeResults, elementResults, error);
    }

    bool ResultFileIO::importInto(const QString& filePath, TASProject& project, QString* error)
    {
        QVector<NodeResult> nodeResults;
        QVector<ElementResult> elementResults;
        if (!readFile(filePath, nodeResults, elementResults, error))
            return false;

        project.nodeResults = nodeResults;
        project.elementResults = elementResults;
        return true;
    }

    bool ResultFileIO::exportJson(const TASProject& project, const QString& filePath, QString* error)
    {
        if (filePath.trimmed().isEmpty())
            return setError(error, QStringLiteral("导出路径为空。"));

        const QByteArray data = QJsonDocument(toJson(project)).toJson(QJsonDocument::Indented);
        return writeFile(filePath, data, false, error);
    }

    bool ResultFileIO::exportCsv(const TASProject& project, const QString& filePath, QString* error)
    {
        if (filePath.trimmed().isEmpty())
            return setError(error, QStringLiteral("导出路径为空。"));

        if (!ResultAnalyzer::hasResults(project))
            return setError(error, QStringLiteral("当前工程没有计算结果，无法导出。"));

        QHash<int, NodeResult> nodeMap;
        for (const NodeResult& result : project.nodeResults)
            nodeMap.insert(result.nodeId, result);

        QHash<int, ElementResult> elementMap;
        for (const ElementResult& result : project.elementResults)
            elementMap.insert(result.elementId, result);

        QStringList lines;
        lines << QStringLiteral("# TAS 结果导出（二维桁架结构受力分析软件）");
        lines << QStringLiteral("# 工程,%1").arg(csvField(project.name));
        lines << QStringLiteral("# 单位体系,%1").arg(csvField(project.unitSystem));
        lines << QStringLiteral("# 求解器,%1").arg(csvField(project.solver.solverName));
        lines << QStringLiteral("# 导出时间,%1")
                     .arg(QDateTime::currentDateTime().toString(Qt::ISODate));
        lines << QStringLiteral("# 说明,轴力受拉为正、受压为负；位移为工程长度单位");
        lines << QString();

        lines << QStringLiteral("[节点位移]");
        lines << QStringLiteral("节点编号,UX,UY,合位移");
        for (const Node& node : project.nodes)
        {
            const auto it = nodeMap.constFind(node.id);
            if (it == nodeMap.constEnd())
            {
                lines << QStringLiteral("%1,,,").arg(node.id);
                continue;
            }

            const NodeResult& result = it.value();
            lines << QStringLiteral("%1,%2,%3,%4")
                         .arg(node.id)
                         .arg(ResultAnalyzer::formatNumber(result.ux, 10))
                         .arg(ResultAnalyzer::formatNumber(result.uy, 10))
                         .arg(ResultAnalyzer::formatNumber(ResultAnalyzer::displacementMagnitude(result), 10));
        }

        lines << QString();
        lines << QStringLiteral("[杆件轴力]");
        lines << QStringLiteral("杆件编号,节点1,节点2,轴力,受力状态");
        for (const Element& element : project.elements)
        {
            const auto it = elementMap.constFind(element.id);
            if (it == elementMap.constEnd())
            {
                lines << QStringLiteral("%1,%2,%3,,")
                             .arg(element.id)
                             .arg(element.node1)
                             .arg(element.node2);
                continue;
            }

            const double force = it.value().axialForce;
            lines << QStringLiteral("%1,%2,%3,%4,%5")
                         .arg(element.id)
                         .arg(element.node1)
                         .arg(element.node2)
                         .arg(ResultAnalyzer::formatNumber(force, 10))
                         .arg(forceStateText(force));
        }

        const QByteArray data = (lines.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n")).toUtf8();
        return writeFile(filePath, data, true, error);
    }
}
