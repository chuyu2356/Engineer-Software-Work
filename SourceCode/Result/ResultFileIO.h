#pragma once

#include "Common/TASProject.h"

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace TAS
{
    class ResultFileIO
    {
    public:
        static constexpr const char* FormatName = "TAS-Result";
        static constexpr int FormatVersion = 1;
        static QJsonObject toJson(const TASProject& project);

        static bool fromJson(const QJsonObject& root, QVector<NodeResult>& nodeResults,
                             QVector<ElementResult>& elementResults, QString* error = nullptr);

        static bool readFile(const QString& filePath, QVector<NodeResult>& nodeResults,
                             QVector<ElementResult>& elementResults, QString* error = nullptr);

        static bool importInto(const QString& filePath, TASProject& project, QString* error = nullptr);
        static bool exportJson(const TASProject& project, const QString& filePath, QString* error = nullptr);

        static bool exportCsv(const TASProject& project, const QString& filePath, QString* error = nullptr);
    };
}
