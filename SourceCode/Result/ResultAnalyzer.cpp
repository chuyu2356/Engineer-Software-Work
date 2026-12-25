#include "Result/ResultAnalyzer.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace TAS
{
    namespace
    {
        // 轴力小于 1e-9 就当成零杆，不然纯数值噪声也会被算成一堆微小拉压杆。
        constexpr double kZeroTolerance = 1e-9;
        bool isFinite(double value)
        {
            return std::isfinite(value);
        }

        double roundToNiceNumber(double value)
        {
            if (!(value > 0.0) || !isFinite(value))
                return 1.0;

            const double exponent = std::floor(std::log10(value));
            const double base = std::pow(10.0, exponent);
            const double normalized = value / base;

            double nice = 1.0;
            if (normalized >= 5.0)
                nice = 5.0;
            else if (normalized >= 2.0)
                nice = 2.0;

            return nice * base;
        }

        QHash<int, NodeResult> nodeResultMap(const TASProject& project)
        {
            QHash<int, NodeResult> map;
            map.reserve(project.nodeResults.size());
            for (const NodeResult& result : project.nodeResults)
                map.insert(result.nodeId, result);
            return map;
        }

        QHash<int, ElementResult> elementResultMap(const TASProject& project)
        {
            QHash<int, ElementResult> map;
            map.reserve(project.elementResults.size());
            for (const ElementResult& result : project.elementResults)
                map.insert(result.elementId, result);
            return map;
        }
    }

    bool ResultAnalyzer::hasResults(const TASProject& project)
    {
        return !project.nodeResults.isEmpty() || !project.elementResults.isEmpty();
    }

    double ResultAnalyzer::displacementMagnitude(const NodeResult& result)
    {
        return std::sqrt(result.ux * result.ux + result.uy * result.uy);
    }

    ResultSummary ResultAnalyzer::summarize(const TASProject& project)
    {
        ResultSummary summary;
        summary.hasResults = hasResults(project);
        summary.nodeResultCount = project.nodeResults.size();
        summary.elementResultCount = project.elementResults.size();

        const QHash<int, NodeResult> nodeMap = nodeResultMap(project);

        double maxDisplacement = -1.0;
        double maxDx = -1.0;
        double maxDy = -1.0;

        for (const Node& node : project.nodes)
        {
            const auto it = nodeMap.constFind(node.id);
            if (it == nodeMap.constEnd())
            {
                ++summary.missingNodeResultCount;
                continue;
            }

            const NodeResult& result = it.value();
            const double magnitude = displacementMagnitude(result);
            if (magnitude > maxDisplacement)
            {
                maxDisplacement = magnitude;
                summary.maxDisplacement = magnitude;
                summary.maxDisplacementNode = node.id;
            }

            const double absUx = std::fabs(result.ux);
            if (absUx > maxDx)
            {
                maxDx = absUx;
                summary.maxDx = result.ux;
                summary.maxDxNode = node.id;
            }

            const double absUy = std::fabs(result.uy);
            if (absUy > maxDy)
            {
                maxDy = absUy;
                summary.maxDy = result.uy;
                summary.maxDyNode = node.id;
            }
        }

        QSet<int> modelElementIds;
        modelElementIds.reserve(project.elements.size());
        const QHash<int, ElementResult> elementMap = elementResultMap(project);

        for (const Element& element : project.elements)
        {
            modelElementIds.insert(element.id);

            const auto it = elementMap.constFind(element.id);
            if (it == elementMap.constEnd())
            {
                ++summary.missingElementResultCount;
                continue;
            }

            const double force = it.value().axialForce;
            if (force > kZeroTolerance)
            {
                ++summary.tensionCount;
                if (force > summary.maxTension)
                {
                    summary.maxTension = force;
                    summary.maxTensionElement = element.id;
                }
            }
            else if (force < -kZeroTolerance)
            {
                ++summary.compressionCount;
                if (force < summary.maxCompression)
                {
                    summary.maxCompression = force;
                    summary.maxCompressionElement = element.id;
                }
            }
            else
            {
                ++summary.zeroForceCount;
            }
        }

        return summary;
    }

    QVector<DisplacedNode> ResultAnalyzer::displacedGeometry(const TASProject& project, double scale)
    {
        const QHash<int, NodeResult> nodeMap = nodeResultMap(project);

        QVector<DisplacedNode> displaced;
        displaced.reserve(project.nodes.size());

        for (const Node& node : project.nodes)
        {
            DisplacedNode item;
            item.id = node.id;
            item.x = node.x;
            item.y = node.y;

            const auto it = nodeMap.constFind(node.id);
            if (it != nodeMap.constEnd())
            {
                item.ux = it.value().ux;
                item.uy = it.value().uy;
            }

            item.magnitude = std::sqrt(item.ux * item.ux + item.uy * item.uy);
            item.xDeformed = node.x + scale * item.ux;
            item.yDeformed = node.y + scale * item.uy;
            displaced.append(item);
        }

        return displaced;
    }

    // 放大系数是给眼睛用的。桁架位移常在 1e-4 量级，不放大整张图跟没变形一样。
    double ResultAnalyzer::suggestScale(const TASProject& project)
    {
        if (project.nodes.isEmpty())
            return 1.0;

        double minX = project.nodes.first().x;
        double maxX = minX;
        double minY = project.nodes.first().y;
        double maxY = minY;
        for (const Node& node : project.nodes)
        {
            minX = std::min(minX, node.x);
            maxX = std::max(maxX, node.x);
            minY = std::min(minY, node.y);
            maxY = std::max(maxY, node.y);
        }

        const double spanX = maxX - minX;
        const double spanY = maxY - minY;
        const double diagonal = std::sqrt(spanX * spanX + spanY * spanY);
        if (!(diagonal > 0.0))
            return 1.0;

        const ResultSummary summary = summarize(project);
        if (!(summary.maxDisplacement > 0.0))
            return 1.0;

        // 以对角线的一成为目标，放大后看得清，又不至于把桁架拉得认不出来。
        const double targetRatio = 0.1;
        const double raw = targetRatio * diagonal / summary.maxDisplacement;
        if (!isFinite(raw))
            return 1.0;

        // 取整成 1/2/5×10ⁿ，界面上就别出现 1837 这种数字了。
        const double nice = roundToNiceNumber(raw);
        return std::min(std::max(nice, 1e-3), 1e6);
    }

    QStringList ResultAnalyzer::validate(const TASProject& project)
    {
        QStringList problems;

        if (!hasResults(project))
        {
            problems << QStringLiteral("工程中没有任何计算结果，请先完成求解或导入结果文件（*.tasres）。");
            return problems;
        }

        QSet<int> modelNodeIds;
        for (const Node& node : project.nodes)
            modelNodeIds.insert(node.id);

        QSet<int> modelElementIds;
        for (const Element& element : project.elements)
            modelElementIds.insert(element.id);

        QSet<int> seenNodeIds;
        for (const NodeResult& result : project.nodeResults)
        {
            if (!isFinite(result.ux) || !isFinite(result.uy))
            {
                problems << QStringLiteral("节点 %1 的位移结果不是有效数值（NaN 或无穷大）。").arg(result.nodeId);
                continue;
            }
            if (seenNodeIds.contains(result.nodeId))
                problems << QStringLiteral("节点 %1 存在重复的位移结果条目。").arg(result.nodeId);
            seenNodeIds.insert(result.nodeId);

            if (!modelNodeIds.contains(result.nodeId))
                problems << QStringLiteral("节点 %1 的位移结果在模型中不存在，结果与模型不匹配。").arg(result.nodeId);
        }

        QSet<int> seenElementIds;
        for (const ElementResult& result : project.elementResults)
        {
            if (!isFinite(result.axialForce))
            {
                problems << QStringLiteral("杆件 %1 的轴力结果不是有效数值（NaN 或无穷大）。").arg(result.elementId);
                continue;
            }
            if (seenElementIds.contains(result.elementId))
                problems << QStringLiteral("杆件 %1 存在重复的轴力结果条目。").arg(result.elementId);
            seenElementIds.insert(result.elementId);

            if (!modelElementIds.contains(result.elementId))
                problems << QStringLiteral("杆件 %1 的轴力结果在模型中不存在，结果与模型不匹配。").arg(result.elementId);
        }

        const ResultSummary summary = summarize(project);

        if (summary.missingNodeResultCount > 0)
        {
            problems << QStringLiteral("有 %1 个节点缺少位移结果，变形图按 0 位移绘制。")
                            .arg(summary.missingNodeResultCount);
        }
        if (summary.missingElementResultCount > 0)
        {
            problems << QStringLiteral("有 %1 个杆件缺少轴力结果，按 0 轴力着色。")
                            .arg(summary.missingElementResultCount);
        }

        if (problems.size() > 20)
        {
            const int omitted = problems.size() - 20;
            problems = problems.mid(0, 20);
            problems << QStringLiteral("（其余 %1 条问题已省略）").arg(omitted);
        }

        return problems;
    }

    QString ResultAnalyzer::formatNumber(double value, int precision)
    {
        if (!isFinite(value))
            return QStringLiteral("—");
        if (std::fabs(value) < 1e-12)
            return QStringLiteral("0");
        return QString::number(value, 'g', precision);
    }
}
