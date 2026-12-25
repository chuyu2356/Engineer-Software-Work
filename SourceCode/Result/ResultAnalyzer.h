#pragma once

#include "Common/TASProject.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace TAS
{
    struct DisplacedNode
    {
        int id = 0;
        double x = 0.0;
        double y = 0.0;
        double ux = 0.0;
        double uy = 0.0;
        double xDeformed = 0.0;
        double yDeformed = 0.0;
        double magnitude = 0.0;
    };

    struct ResultSummary
    {
        bool hasResults = false;

        int nodeResultCount = 0;
        int elementResultCount = 0;
        int missingNodeResultCount = 0;
        int missingElementResultCount = 0;

        int maxDisplacementNode = 0;
        double maxDisplacement = 0.0;

        int maxDxNode = 0;
        double maxDx = 0.0;
        int maxDyNode = 0;
        double maxDy = 0.0;

        int maxTensionElement = 0;
        double maxTension = 0.0;
        int maxCompressionElement = 0;
        double maxCompression = 0.0;

        int tensionCount = 0;
        int compressionCount = 0;
        int zeroForceCount = 0;
    };

    // 只算数，不碰界面。界面和单元测试走的是同一份逻辑，省得显示值和导出值各算一套。
    class ResultAnalyzer
    {
    public:
        static bool hasResults(const TASProject& project);

        static ResultSummary summarize(const TASProject& project);
        static double displacementMagnitude(const NodeResult& result);
        static QVector<DisplacedNode> displacedGeometry(const TASProject& project, double scale);

        static double suggestScale(const TASProject& project);

        static QStringList validate(const TASProject& project);

        static QString formatNumber(double value, int precision = 6);
    };
}
