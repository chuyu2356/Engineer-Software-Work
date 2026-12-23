#include "Model/ModelImporter.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>

namespace TAS
{
    namespace
    {
        constexpr qint64 MaxModelFileBytes = 10 * 1024 * 1024;

        bool fail(QString* error, QString* errorCode, const QString& code, const QString& message)
        {
            if (errorCode != nullptr)
                *errorCode = code;
            if (error != nullptr)
                *error = message;
            return false;
        }

        QStringList splitLines(const QString& text)
        {
            QString normalized = text;
            normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
            normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
            return normalized.split(QLatin1Char('\n'));
        }

        double nodeDistance(const Node& first, const Node& second)
        {
            return std::hypot(second.x - first.x, second.y - first.y);
        }

        bool parseIntStrict(const QString& text, int& value)
        {
            bool ok = false;
            const int parsed = text.trimmed().toInt(&ok, 10);
            if (!ok)
                return false;
            value = parsed;
            return true;
        }

        bool parseDoubleStrict(const QString& text, double& value)
        {
            bool ok = false;
            const double parsed = text.trimmed().toDouble(&ok);
            if (!ok || !std::isfinite(parsed))
                return false;
            value = parsed;
            return true;
        }
    }

    bool ModelImporter::validateGeometry(const QVector<Node>& nodes, const QVector<Element>& elements,
                                         QString* error, QString* errorCode)
    {
        if (nodes.isEmpty())
            return fail(error, errorCode, QStringLiteral("EMPTY_NODES"), QStringLiteral("模型至少需要一个节点。"));
        if (elements.isEmpty())
            return fail(error, errorCode, QStringLiteral("EMPTY_ELEMENTS"), QStringLiteral("模型至少需要一根杆件。"));

        QSet<int> nodeIds;
        QHash<int, const Node*> nodeById;
        nodeIds.reserve(nodes.size());
        for (int index = 0; index < nodes.size(); ++index)
        {
            const Node& node = nodes[index];
            if (node.id <= 0)
                return fail(error, errorCode, QStringLiteral("INVALID_NODE_ID"),
                            QStringLiteral("节点编号必须为正整数（nodes[%1]）。").arg(index));
            if (nodeIds.contains(node.id))
                return fail(error, errorCode, QStringLiteral("DUPLICATE_NODE_ID"),
                            QStringLiteral("节点编号 %1 重复（nodes[%2]）。").arg(node.id).arg(index));
            if (!std::isfinite(node.x) || !std::isfinite(node.y))
                return fail(error, errorCode, QStringLiteral("NON_FINITE_COORDINATE"),
                            QStringLiteral("节点 %1 的坐标必须为有限实数。").arg(node.id));
            nodeIds.insert(node.id);
            nodeById.insert(node.id, &node);
        }

        QSet<int> elementIds;
        elementIds.reserve(elements.size());
        for (int index = 0; index < elements.size(); ++index)
        {
            const Element& element = elements[index];
            if (element.id <= 0)
                return fail(error, errorCode, QStringLiteral("INVALID_ELEMENT_ID"),
                            QStringLiteral("杆件编号必须为正整数（elements[%1]）。").arg(index));
            if (elementIds.contains(element.id))
                return fail(error, errorCode, QStringLiteral("DUPLICATE_ELEMENT_ID"),
                            QStringLiteral("杆件编号 %1 重复（elements[%2]）。").arg(element.id).arg(index));
            if (!nodeById.contains(element.node1))
                return fail(error, errorCode, QStringLiteral("UNKNOWN_ELEMENT_NODE"),
                            QStringLiteral("杆件 %1 的 node1 引用了不存在的节点 %2。")
                                .arg(element.id).arg(element.node1));
            if (!nodeById.contains(element.node2))
                return fail(error, errorCode, QStringLiteral("UNKNOWN_ELEMENT_NODE"),
                            QStringLiteral("杆件 %1 的 node2 引用了不存在的节点 %2。")
                                .arg(element.id).arg(element.node2));
            if (element.node1 == element.node2)
                return fail(error, errorCode, QStringLiteral("SELF_LOOP"),
                            QStringLiteral("杆件 %1 的起点与终点均为节点 %2，不允许自环。")
                                .arg(element.id).arg(element.node1));
            if (nodeDistance(*nodeById.value(element.node1), *nodeById.value(element.node2)) <= 0.0)
                return fail(error, errorCode, QStringLiteral("ZERO_LENGTH_ELEMENT"),
                            QStringLiteral("杆件 %1 的两端节点坐标重合，长度必须大于零。").arg(element.id));
            if (!std::isfinite(element.E) || !std::isfinite(element.A))
                return fail(error, errorCode, QStringLiteral("NON_FINITE_PROPERTY"),
                            QStringLiteral("杆件 %1 的 E/A 必须为有限数值。").arg(element.id));
            elementIds.insert(element.id);
        }
        return true;
    }

    bool ModelImporter::parseCsv(const QByteArray& utf8Data, ImportedGeometry& geometry,
                                 QString* error, QString* errorCode)
    {
        geometry = ImportedGeometry();
        if (utf8Data.isEmpty())
            return fail(error, errorCode, QStringLiteral("FILE_EMPTY"), QStringLiteral("模型文件为空，无法导入。"));

        QString text = QString::fromUtf8(utf8Data);
        if (text.contains(QChar::ReplacementCharacter))
            return fail(error, errorCode, QStringLiteral("ENCODING_ERROR"),
                        QStringLiteral("CSV 文件不是有效的 UTF-8 文本。"));
        if (!text.isEmpty() && text.at(0) == QChar(0xFEFF))
            text.remove(0, 1);

        enum class Section { None, Nodes, Elements };
        Section section = Section::None;
        bool seenNodes = false;
        bool seenElements = false;
        bool seenNodeHeader = false;
        bool seenElementHeader = false;
        const QStringList lines = splitLines(text);

        for (int index = 0; index < lines.size(); ++index)
        {
            const int lineNumber = index + 1;
            const QString line = lines.at(index).trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                continue;

            if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']')))
            {
                const QString name = line.mid(1, line.size() - 2).trimmed().toUpper();
                if (name == QStringLiteral("NODES"))
                {
                    if (seenNodes)
                        return fail(error, errorCode, QStringLiteral("CSV_SYNTAX_ERROR"),
                                    QStringLiteral("CSV 第 %1 行：[NODES] 段重复。").arg(lineNumber));
                    seenNodes = true;
                    section = Section::Nodes;
                }
                else if (name == QStringLiteral("ELEMENTS"))
                {
                    if (seenElements)
                        return fail(error, errorCode, QStringLiteral("CSV_SYNTAX_ERROR"),
                                    QStringLiteral("CSV 第 %1 行：[ELEMENTS] 段重复。").arg(lineNumber));
                    seenElements = true;
                    section = Section::Elements;
                }
                else
                {
                    return fail(error, errorCode, QStringLiteral("CSV_SYNTAX_ERROR"),
                                QStringLiteral("CSV 第 %1 行：未知段 [%2]，仅支持 [NODES]、[ELEMENTS]。")
                                    .arg(lineNumber).arg(name));
                }
                continue;
            }

            if (section == Section::None)
                return fail(error, errorCode, QStringLiteral("CSV_SYNTAX_ERROR"),
                            QStringLiteral("CSV 第 %1 行位于段标题之前。").arg(lineNumber));

            const QStringList columns = line.split(QLatin1Char(','));
            QStringList normalizedColumns;
            normalizedColumns.reserve(columns.size());
            for (const QString& column : columns)
                normalizedColumns.append(column.trimmed().toLower());

            if (section == Section::Nodes)
            {
                if (!seenNodeHeader)
                {
                    if (normalizedColumns != QStringList({QStringLiteral("id"), QStringLiteral("x"), QStringLiteral("y")}))
                        return fail(error, errorCode, QStringLiteral("CSV_SCHEMA_ERROR"),
                                    QStringLiteral("CSV 第 %1 行：[NODES] 表头应为 id,x,y（当前为 %2）。")
                                        .arg(lineNumber).arg(columns.join(QLatin1Char(','))));
                    seenNodeHeader = true;
                    continue;
                }
                if (columns.size() != 3)
                    return fail(error, errorCode, QStringLiteral("CSV_COLUMN_COUNT"),
                                QStringLiteral("CSV 第 %1 行：节点记录应有 3 列（id,x,y），实际为 %2 列。")
                                    .arg(lineNumber).arg(columns.size()));
                Node node;
                double x = 0.0;
                double y = 0.0;
                if (!parseIntStrict(columns.at(0), node.id))
                    return fail(error, errorCode, QStringLiteral("INVALID_NODE_ID"),
                                QStringLiteral("CSV 第 %1 行：节点 id “%2”不是整数。")
                                    .arg(lineNumber).arg(columns.at(0).trimmed()));
                if (!parseDoubleStrict(columns.at(1), x))
                    return fail(error, errorCode, QStringLiteral("INVALID_COORDINATE"),
                                QStringLiteral("CSV 第 %1 行：节点 %2 的 x 不是有限数值。").arg(lineNumber).arg(node.id));
                if (!parseDoubleStrict(columns.at(2), y))
                    return fail(error, errorCode, QStringLiteral("INVALID_COORDINATE"),
                                QStringLiteral("CSV 第 %1 行：节点 %2 的 y 不是有限数值。").arg(lineNumber).arg(node.id));
                node.x = x;
                node.y = y;
                geometry.nodes.append(node);
            }
            else
            {
                if (!seenElementHeader)
                {
                    if (normalizedColumns != QStringList({QStringLiteral("id"), QStringLiteral("node1"),
                                                          QStringLiteral("node2")}))
                        return fail(error, errorCode, QStringLiteral("CSV_SCHEMA_ERROR"),
                                    QStringLiteral("CSV 第 %1 行：[ELEMENTS] 表头应为 id,node1,node2（当前为 %2）。")
                                        .arg(lineNumber).arg(columns.join(QLatin1Char(','))));
                    seenElementHeader = true;
                    continue;
                }
                if (columns.size() != 3)
                    return fail(error, errorCode, QStringLiteral("CSV_COLUMN_COUNT"),
                                QStringLiteral("CSV 第 %1 行：杆件记录应有 3 列（id,node1,node2），实际为 %2 列。")
                                    .arg(lineNumber).arg(columns.size()));
                Element element;
                if (!parseIntStrict(columns.at(0), element.id))
                    return fail(error, errorCode, QStringLiteral("INVALID_ELEMENT_ID"),
                                QStringLiteral("CSV 第 %1 行：杆件 id “%2”不是整数。")
                                    .arg(lineNumber).arg(columns.at(0).trimmed()));
                if (!parseIntStrict(columns.at(1), element.node1))
                    return fail(error, errorCode, QStringLiteral("INVALID_ELEMENT_NODE"),
                                QStringLiteral("CSV 第 %1 行：杆件 %2 的 node1 不是整数。").arg(lineNumber).arg(element.id));
                if (!parseIntStrict(columns.at(2), element.node2))
                    return fail(error, errorCode, QStringLiteral("INVALID_ELEMENT_NODE"),
                                QStringLiteral("CSV 第 %1 行：杆件 %2 的 node2 不是整数。").arg(lineNumber).arg(element.id));
                element.E = 0.0;
                element.A = 0.0;
                geometry.elements.append(element);
            }
        }

        if (!seenNodes || !seenNodeHeader)
            return fail(error, errorCode, QStringLiteral("CSV_SCHEMA_ERROR"),
                        QStringLiteral("CSV 缺少 [NODES] 段或 id,x,y 表头。"));
        if (!seenElements || !seenElementHeader)
            return fail(error, errorCode, QStringLiteral("CSV_SCHEMA_ERROR"),
                        QStringLiteral("CSV 缺少 [ELEMENTS] 段或 id,node1,node2 表头。"));
        if (!validateGeometry(geometry.nodes, geometry.elements, error, errorCode))
            return false;
        geometry.formatName = QStringLiteral("TAS 模型 CSV");
        return true;
    }

    bool ModelImporter::parseGmsh22(const QByteArray& utf8Data, ImportedGeometry& geometry,
                                    QString* error, QString* errorCode)
    {
        geometry = ImportedGeometry();
        if (utf8Data.isEmpty())
            return fail(error, errorCode, QStringLiteral("FILE_EMPTY"), QStringLiteral("模型文件为空，无法导入。"));
        const QString text = QString::fromUtf8(utf8Data);
        if (text.contains(QChar::ReplacementCharacter))
            return fail(error, errorCode, QStringLiteral("ENCODING_ERROR"),
                        QStringLiteral("Gmsh 文件不是有效的 UTF-8 文本。"));

        struct NumberedLine { int number = 0; QString text; };
        QHash<QString, QVector<NumberedLine>> sections;
        const QStringList lines = splitLines(text);
        QString currentSection;
        bool missingEnd = false;
        for (int index = 0; index < lines.size(); ++index)
        {
            const QString line = lines.at(index).trimmed();
            if (currentSection.isEmpty())
            {
                if (line.startsWith(QLatin1Char('$')) && !line.startsWith(QStringLiteral("$End")))
                    currentSection = line.mid(1);
                continue;
            }
            if (line == QLatin1Char('$') + QStringLiteral("End") + currentSection)
            {
                currentSection.clear();
                continue;
            }
            sections[currentSection].append({index + 1, line});
        }
        if (!currentSection.isEmpty())
            missingEnd = true;
        if (missingEnd)
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("Gmsh 文件末段 $%1 缺少 $End%1。").arg(currentSection));
        if (!sections.contains(QStringLiteral("MeshFormat")))
            return fail(error, errorCode, QStringLiteral("GMSH_SCHEMA_ERROR"),
                        QStringLiteral("缺少 $MeshFormat 段，不是有效的 Gmsh 网格。"));

        QVector<NumberedLine> formatLines;
        for (const NumberedLine& line : sections.value(QStringLiteral("MeshFormat")))
        {
            if (!line.text.isEmpty())
            {
                formatLines.append(line);
                break;
            }
        }
        if (formatLines.isEmpty())
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("$MeshFormat 段没有格式信息。"));
        const QStringList format = formatLines.first().text.split(QRegularExpression(QStringLiteral("\\s+")),
                                                                   QString::SkipEmptyParts);
        if (format.size() < 3)
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("Gmsh 第 %1 行：$MeshFormat 数据不足 3 列。").arg(formatLines.first().number));
        double version = 0.0;
        int fileType = 0;
        if (!parseDoubleStrict(format.at(0), version) || !parseIntStrict(format.at(1), fileType))
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("Gmsh 第 %1 行：$MeshFormat 的版本或文件类型无效。").arg(formatLines.first().number));
        if (fileType != 0)
            return fail(error, errorCode, QStringLiteral("UNSUPPORTED_GMSH_BINARY"),
                        QStringLiteral("仅支持 Gmsh 2.2 ASCII 文本网格，不支持二进制网格。"));
        if (std::fabs(version - 2.2) > 1.0e-9)
            return fail(error, errorCode, QStringLiteral("UNSUPPORTED_GMSH_VERSION"),
                        QStringLiteral("仅支持 Gmsh 2.2，当前文件版本为 %1。").arg(format.at(0)));
        if (!sections.contains(QStringLiteral("Nodes")))
            return fail(error, errorCode, QStringLiteral("GMSH_SCHEMA_ERROR"),
                        QStringLiteral("Gmsh 文件缺少 $Nodes 段。"));
        if (!sections.contains(QStringLiteral("Elements")))
            return fail(error, errorCode, QStringLiteral("GMSH_SCHEMA_ERROR"),
                        QStringLiteral("Gmsh 文件缺少 $Elements 段。"));

        QVector<NumberedLine> nonEmpty;
        for (const NumberedLine& line : sections.value(QStringLiteral("Nodes")))
        {
            if (!line.text.isEmpty())
                nonEmpty.append(line);
        }
        if (nonEmpty.isEmpty())
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("$Nodes 段缺少节点数量。"));
        int declaredNodes = 0;
        if (!parseIntStrict(nonEmpty.first().text, declaredNodes) || declaredNodes <= 0)
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("Gmsh 第 %1 行：$Nodes 的节点数量无效。").arg(nonEmpty.first().number));
        if (nonEmpty.size() - 1 < declaredNodes)
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("$Nodes 声明 %1 个节点，但实际记录不足。").arg(declaredNodes));

        QSet<int> nodeIds;
        QHash<int, Node> nodeById;
        bool zNonZero = false;
        for (int index = 1; index <= declaredNodes; ++index)
        {
            const NumberedLine& record = nonEmpty.at(index);
            const QStringList parts = record.text.split(QRegularExpression(QStringLiteral("\\s+")),
                                                        QString::SkipEmptyParts);
            int id = 0;
            double x = 0.0;
            double y = 0.0;
            double z = 0.0;
            if (parts.size() < 4 || !parseIntStrict(parts.at(0), id) ||
                !parseDoubleStrict(parts.at(1), x) || !parseDoubleStrict(parts.at(2), y) ||
                !parseDoubleStrict(parts.at(3), z))
                return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                            QStringLiteral("Gmsh 第 %1 行：节点记录格式错误，应为 tag x y z。").arg(record.number));
            if (id <= 0)
                return fail(error, errorCode, QStringLiteral("INVALID_NODE_ID"),
                            QStringLiteral("Gmsh 第 %1 行：节点标签必须为正整数。").arg(record.number));
            if (nodeIds.contains(id))
                return fail(error, errorCode, QStringLiteral("DUPLICATE_NODE_ID"),
                            QStringLiteral("Gmsh 第 %1 行：节点标签 %2 重复。").arg(record.number).arg(id));
            if (std::fabs(z) > 1.0e-12)
                zNonZero = true;
            nodeIds.insert(id);
            nodeById.insert(id, Node{id, x, y});
            geometry.nodes.append(Node{id, x, y});
        }

        nonEmpty.clear();
        for (const NumberedLine& line : sections.value(QStringLiteral("Elements")))
        {
            if (!line.text.isEmpty())
                nonEmpty.append(line);
        }
        if (nonEmpty.isEmpty())
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("$Elements 段缺少单元数量。"));
        int declaredElements = 0;
        if (!parseIntStrict(nonEmpty.first().text, declaredElements) || declaredElements <= 0)
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("Gmsh 第 %1 行：$Elements 的单元数量无效。").arg(nonEmpty.first().number));
        if (nonEmpty.size() - 1 < declaredElements)
            return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                        QStringLiteral("$Elements 声明 %1 个单元，但实际记录不足。").arg(declaredElements));

        QSet<int> elementIds;
        for (int index = 1; index <= declaredElements; ++index)
        {
            const NumberedLine& record = nonEmpty.at(index);
            const QStringList parts = record.text.split(QRegularExpression(QStringLiteral("\\s+")),
                                                        QString::SkipEmptyParts);
            QVector<int> values;
            values.reserve(parts.size());
            for (const QString& part : parts)
            {
                int value = 0;
                if (!parseIntStrict(part, value))
                    return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                                QStringLiteral("Gmsh 第 %1 行：单元记录包含非整数。").arg(record.number));
                values.append(value);
            }
            if (values.size() < 4)
                return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                            QStringLiteral("Gmsh 第 %1 行：单元记录字段不足。").arg(record.number));
            const int elementId = values.at(0);
            const int elementType = values.at(1);
            const int tagCount = values.at(2);
            if (elementId <= 0 || tagCount < 0)
                return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                            QStringLiteral("Gmsh 第 %1 行：单元编号或标签数无效。").arg(record.number));
            if (elementType != 1)
                return fail(error, errorCode, QStringLiteral("UNSUPPORTED_ELEMENT_TYPE"),
                            QStringLiteral("Gmsh 第 %1 行：单元 %2 的类型为 %3；桁架线模型仅支持两节点线单元（type 1）。")
                                .arg(record.number).arg(elementId).arg(elementType));
            if (values.size() != 5 + tagCount)
                return fail(error, errorCode, QStringLiteral("GMSH_SYNTAX_ERROR"),
                            QStringLiteral("Gmsh 第 %1 行：两节点线单元 %2 的连接节点数不是 2。")
                                .arg(record.number).arg(elementId));
            const int node1 = values.at(3 + tagCount);
            const int node2 = values.at(4 + tagCount);
            if (elementIds.contains(elementId))
                return fail(error, errorCode, QStringLiteral("DUPLICATE_ELEMENT_ID"),
                            QStringLiteral("Gmsh 第 %1 行：线单元标签 %2 重复。").arg(record.number).arg(elementId));
            if (!nodeIds.contains(node1) || !nodeIds.contains(node2))
                return fail(error, errorCode, QStringLiteral("UNKNOWN_ELEMENT_NODE"),
                            QStringLiteral("Gmsh 第 %1 行：线单元 %2 引用了不存在的节点（%3, %4）。")
                                .arg(record.number).arg(elementId).arg(node1).arg(node2));
            if (node1 == node2)
                return fail(error, errorCode, QStringLiteral("SELF_LOOP"),
                            QStringLiteral("Gmsh 第 %1 行：线单元 %2 的起点与终点相同。").arg(record.number).arg(elementId));
            elementIds.insert(elementId);
            geometry.elements.append(Element{elementId, node1, node2, 0.0, 0.0});
        }

        if (!validateGeometry(geometry.nodes, geometry.elements, error, errorCode))
            return false;
        geometry.formatName = QStringLiteral("Gmsh 2.2 ASCII");
        if (zNonZero)
            geometry.warnings.append(QStringLiteral("输入网格含非零 Z 坐标，已按 XY 平面投影导入。"));
        return true;
    }

    bool ModelImporter::importFile(const QString& filePath, ImportedGeometry& geometry,
                                   QString* error, QString* errorCode)
    {
        geometry = ImportedGeometry();
        const QString path = filePath.trimmed();
        if (path.isEmpty())
            return fail(error, errorCode, QStringLiteral("FILE_NOT_FOUND"), QStringLiteral("模型文件路径为空。"));
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile())
            return fail(error, errorCode, QStringLiteral("FILE_NOT_FOUND"),
                        QStringLiteral("找不到模型文件：%1").arg(path));
        if (info.size() > MaxModelFileBytes)
            return fail(error, errorCode, QStringLiteral("FILE_TOO_LARGE"),
                        QStringLiteral("模型文件超过 10 MiB 限制，无法导入。"));

        QFile file(info.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly))
            return fail(error, errorCode, QStringLiteral("FILE_UNREADABLE"),
                        QStringLiteral("无法读取模型文件：%1").arg(file.errorString()));
        const QByteArray raw = file.readAll();
        file.close();
        if (raw.isEmpty())
            return fail(error, errorCode, QStringLiteral("FILE_EMPTY"), QStringLiteral("模型文件为空，无法导入。"));

        const QString suffix = info.suffix().toLower();
        if (suffix == QStringLiteral("csv"))
            return parseCsv(raw, geometry, error, errorCode);
        if (suffix == QStringLiteral("msh"))
            return parseGmsh22(raw, geometry, error, errorCode);
        return fail(error, errorCode, QStringLiteral("UNSUPPORTED_FORMAT"),
                    QStringLiteral("不支持的文件类型 “.%1”；请选择 TAS 模型 CSV（.csv）或 Gmsh 2.2 ASCII（.msh）。")
                        .arg(info.suffix()));
    }
}
