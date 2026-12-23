#include "Model/ModelService.h"

#include <QHash>
#include <QQueue>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>

namespace TAS
{
    namespace
    {
        int findNodeIndex(const TASProject& project, int id)
        {
            for (int index = 0; index < project.nodes.size(); ++index)
            {
                if (project.nodes.at(index).id == id)
                    return index;
            }
            return -1;
        }

        int findElementIndex(const TASProject& project, int id)
        {
            for (int index = 0; index < project.elements.size(); ++index)
            {
                if (project.elements.at(index).id == id)
                    return index;
            }
            return -1;
        }

        const Node* findNode(const TASProject& project, int id)
        {
            for (const Node& node : project.nodes)
            {
                if (node.id == id)
                    return &node;
            }
            return nullptr;
        }

        bool sameEndpoints(const Element& first, const Element& second)
        {
            return (first.node1 == second.node1 && first.node2 == second.node2) ||
                   (first.node1 == second.node2 && first.node2 == second.node1);
        }
    }

    bool ModelService::fail(QString* error, const QString& message)
    {
        if (error != nullptr)
            *error = message;
        return false;
    }

    void ModelService::clearResults(TASProject& project)
    {
        project.nodeResults.clear();
        project.elementResults.clear();
    }

    bool ModelService::validateNode(const Node& node, QString* error)
    {
        if (node.id <= 0)
            return fail(error, QStringLiteral("节点编号必须为正整数。"));
        if (!std::isfinite(node.x) || !std::isfinite(node.y))
            return fail(error, QStringLiteral("节点 %1 的坐标必须为有限实数。").arg(node.id));
        return true;
    }

    bool ModelService::validateElement(const QVector<Node>& nodes, const Element& element,
                                       QString* error)
    {
        if (element.id <= 0)
            return fail(error, QStringLiteral("杆件编号必须为正整数。"));
        const Node* first = nullptr;
        const Node* second = nullptr;
        for (const Node& node : nodes)
        {
            if (node.id == element.node1)
                first = &node;
            if (node.id == element.node2)
                second = &node;
        }
        if (first == nullptr)
            return fail(error, QStringLiteral("杆件 %1 的起始节点 %2 不存在。").arg(element.id).arg(element.node1));
        if (second == nullptr)
            return fail(error, QStringLiteral("杆件 %1 的终止节点 %2 不存在。").arg(element.id).arg(element.node2));
        if (element.node1 == element.node2)
            return fail(error, QStringLiteral("杆件 %1 的起始节点与终止节点不能相同。").arg(element.id));
        if (std::hypot(second->x - first->x, second->y - first->y) <= 0.0)
            return fail(error, QStringLiteral("杆件 %1 的两端节点坐标重合，长度必须大于零。").arg(element.id));
        if (!std::isfinite(element.E) || !std::isfinite(element.A))
            return fail(error, QStringLiteral("杆件 %1 的 E/A 必须为有限数值。").arg(element.id));
        return true;
    }

    bool ModelService::replaceGeometry(ProjectManager& manager, const ImportedGeometry& geometry,
                                       QString* error)
    {
        QString code;
        QString message;
        if (!ModelImporter::validateGeometry(geometry.nodes, geometry.elements, &message, &code))
            return fail(error, message);

        TASProject& project = manager.mutableProject();
        QHash<int, Element> oldById;
        for (const Element& oldElement : project.elements)
            oldById.insert(oldElement.id, oldElement);

        QVector<Element> newElements = geometry.elements;
        for (Element& element : newElements)
        {
            const auto old = oldById.constFind(element.id);
            if (old != oldById.constEnd() && sameEndpoints(old.value(), element))
            {
                element.E = old.value().E;
                element.A = old.value().A;
            }
            else
            {
                // 几何导入不越权设置材料/截面；未匹配旧杆件时使用 0 占位，等待成员3设置。
                element.E = 0.0;
                element.A = 0.0;
            }
        }

        project.nodes = geometry.nodes;
        project.elements = newElements;
        // 替换整个几何后，原荷载、约束、结果引用的对象可能已不存在，统一清空避免悬空数据。
        project.loads.clear();
        project.boundaryConditions.clear();
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    bool ModelService::addNode(ProjectManager& manager, const Node& node, QString* error)
    {
        if (!validateNode(node, error))
            return false;
        TASProject& project = manager.mutableProject();
        if (findNodeIndex(project, node.id) >= 0)
            return fail(error, QStringLiteral("节点编号 %1 已存在，不能重复添加。").arg(node.id));
        project.nodes.append(node);
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    bool ModelService::updateNode(ProjectManager& manager, int originalId, const Node& updated,
                                  QString* error)
    {
        if (!validateNode(updated, error))
            return false;
        TASProject& project = manager.mutableProject();
        const int index = findNodeIndex(project, originalId);
        if (index < 0)
            return fail(error, QStringLiteral("要编辑的节点 %1 不存在。").arg(originalId));
        if (updated.id != originalId && findNodeIndex(project, updated.id) >= 0)
            return fail(error, QStringLiteral("节点编号 %1 已存在，不能改为重复编号。").arg(updated.id));

        project.nodes[index] = updated;
        if (updated.id != originalId)
        {
            // 节点改号时同步更新其他模块引用，避免产生悬空杆件/荷载/约束。
            for (Element& element : project.elements)
            {
                if (element.node1 == originalId)
                    element.node1 = updated.id;
                if (element.node2 == originalId)
                    element.node2 = updated.id;
            }
            for (Load& load : project.loads)
            {
                if (load.nodeId == originalId)
                    load.nodeId = updated.id;
            }
            for (BoundaryCondition& boundary : project.boundaryConditions)
            {
                if (boundary.nodeId == originalId)
                    boundary.nodeId = updated.id;
            }
        }
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    bool ModelService::removeNode(ProjectManager& manager, int id, QString* error)
    {
        TASProject& project = manager.mutableProject();
        const int index = findNodeIndex(project, id);
        if (index < 0)
            return fail(error, QStringLiteral("要删除的节点 %1 不存在。").arg(id));

        QStringList elementRefs;
        QStringList loadRefs;
        QStringList boundaryRefs;
        for (const Element& element : project.elements)
        {
            if (element.node1 == id || element.node2 == id)
                elementRefs.append(QString::number(element.id));
        }
        for (const Load& load : project.loads)
        {
            if (load.nodeId == id)
                loadRefs.append(QString::number(id));
        }
        for (const BoundaryCondition& boundary : project.boundaryConditions)
        {
            if (boundary.nodeId == id)
                boundaryRefs.append(QString::number(id));
        }
        QStringList references;
        if (!elementRefs.isEmpty())
            references.append(QStringLiteral("杆件 [%1]").arg(elementRefs.join(QStringLiteral(", "))));
        if (!loadRefs.isEmpty())
            references.append(QStringLiteral("节点荷载（%1 条）").arg(loadRefs.size()));
        if (!boundaryRefs.isEmpty())
            references.append(QStringLiteral("支座约束（%1 条）").arg(boundaryRefs.size()));
        if (!references.isEmpty())
            return fail(error, QStringLiteral("节点 %1 被%2引用，不能直接删除；请先删除相关对象。")
                                     .arg(id).arg(references.join(QStringLiteral("、"))));

        project.nodes.removeAt(index);
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    bool ModelService::addElement(ProjectManager& manager, const Element& element, QString* error)
    {
        TASProject& project = manager.mutableProject();
        if (findElementIndex(project, element.id) >= 0)
            return fail(error, QStringLiteral("杆件编号 %1 已存在，不能重复添加。").arg(element.id));
        if (!validateElement(project.nodes, element, error))
            return false;
        project.elements.append(element);
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    bool ModelService::updateElement(ProjectManager& manager, int originalId, const Element& updated,
                                     QString* error)
    {
        TASProject& project = manager.mutableProject();
        const int index = findElementIndex(project, originalId);
        if (index < 0)
            return fail(error, QStringLiteral("要编辑的杆件 %1 不存在。").arg(originalId));
        if (updated.id != originalId && findElementIndex(project, updated.id) >= 0)
            return fail(error, QStringLiteral("杆件编号 %1 已存在，不能改为重复编号。").arg(updated.id));
        if (!validateElement(project.nodes, updated, error))
            return false;
        project.elements[index] = updated;
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    bool ModelService::removeElement(ProjectManager& manager, int id, QString* error)
    {
        TASProject& project = manager.mutableProject();
        const int index = findElementIndex(project, id);
        if (index < 0)
            return fail(error, QStringLiteral("要删除的杆件 %1 不存在。").arg(id));
        // 杆件没有其他模块的外键引用；结果可能在几何变更后失效，清空即可。
        project.elements.removeAt(index);
        clearResults(project);
        manager.markModified(true);
        return true;
    }

    double ModelService::elementLength(const TASProject& project, const Element& element)
    {
        const Node* first = findNode(project, element.node1);
        const Node* second = findNode(project, element.node2);
        if (first == nullptr || second == nullptr)
            return std::numeric_limits<double>::quiet_NaN();
        return std::hypot(second->x - first->x, second->y - first->y);
    }

    GeometryReport ModelService::analyze(const TASProject& project)
    {
        GeometryReport report;
        report.nodeCount = project.nodes.size();
        report.elementCount = project.elements.size();
        if (!report.hasGeometry())
        {
            report.warnings.append(QStringLiteral("尚未建立模型：请导入 CSV/Gmsh 模型，或手工添加节点和杆件。"));
            return report;
        }

        double minX = std::numeric_limits<double>::max();
        double minY = std::numeric_limits<double>::max();
        double maxX = std::numeric_limits<double>::lowest();
        double maxY = std::numeric_limits<double>::lowest();
        QHash<int, int> adjacencyIndex;
        QVector<QVector<int>> adjacency;
        QVector<int> degree(project.nodes.size(), 0);
        adjacencyIndex.reserve(project.nodes.size());
        adjacency.reserve(project.nodes.size());
        for (int index = 0; index < project.nodes.size(); ++index)
        {
            const Node& node = project.nodes.at(index);
            adjacencyIndex.insert(node.id, index);
            adjacency.append(QVector<int>());
            minX = std::min(minX, node.x);
            minY = std::min(minY, node.y);
            maxX = std::max(maxX, node.x);
            maxY = std::max(maxY, node.y);
        }
        report.minX = minX;
        report.minY = minY;
        report.maxX = maxX;
        report.maxY = maxY;

        double minLength = std::numeric_limits<double>::max();
        double maxLength = std::numeric_limits<double>::lowest();
        bool hasLength = false;
        for (const Element& element : project.elements)
        {
            const auto firstIt = adjacencyIndex.constFind(element.node1);
            const auto secondIt = adjacencyIndex.constFind(element.node2);
            if (firstIt == adjacencyIndex.constEnd() || secondIt == adjacencyIndex.constEnd())
                continue;
            adjacency[firstIt.value()].append(secondIt.value());
            adjacency[secondIt.value()].append(firstIt.value());
            ++degree[firstIt.value()];
            ++degree[secondIt.value()];
            const double length = elementLength(project, element);
            if (std::isfinite(length))
            {
                hasLength = true;
                minLength = std::min(minLength, length);
                maxLength = std::max(maxLength, length);
            }
        }
        if (hasLength)
        {
            report.minLength = minLength;
            report.maxLength = maxLength;
        }

        QVector<bool> visited(project.nodes.size(), false);
        int components = 0;
        for (int start = 0; start < project.nodes.size(); ++start)
        {
            if (visited.at(start))
                continue;
            ++components;
            QQueue<int> queue;
            queue.enqueue(start);
            visited[start] = true;
            while (!queue.isEmpty())
            {
                const int current = queue.dequeue();
                for (int neighbour : adjacency.at(current))
                {
                    if (!visited.at(neighbour))
                    {
                        visited[neighbour] = true;
                        queue.enqueue(neighbour);
                    }
                }
            }
            if (degree.at(start) == 0)
                report.isolatedNodeIds.append(project.nodes.at(start).id);
        }
        report.connectedComponentCount = components;

        if (project.elements.isEmpty())
            report.warnings.append(QStringLiteral("仅有节点，尚未建立杆件。"));
        if (components > 1 && !project.elements.isEmpty())
            report.warnings.append(QStringLiteral("模型包含 %1 个不连通部分。").arg(components));
        if (!report.isolatedNodeIds.isEmpty())
        {
            QStringList ids;
            for (int id : report.isolatedNodeIds)
                ids.append(QString::number(id));
            report.warnings.append(QStringLiteral("存在孤立节点：%1（未连接任何杆件）。")
                                       .arg(ids.join(QStringLiteral("、"))));
        }
        return report;
    }
}
