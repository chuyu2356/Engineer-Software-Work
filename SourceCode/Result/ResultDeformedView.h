#pragma once

#include "Common/TASProject.h"
#include "Result/ResultAnalyzer.h"

#include <QHash>
#include <QWidget>

namespace TAS
{
    class ResultDeformedView : public QWidget
    {
        Q_OBJECT
    public:
        explicit ResultDeformedView(QWidget* parent = nullptr);

        void setProject(const TASProject& project);
        const TASProject& project() const { return m_project; }

        void setScale(double scale);
        double scale() const { return m_scale; }

        void setShowUndeformed(bool show);
        bool showUndeformed() const { return m_showUndeformed; }

        void setShowNodeIds(bool show);
        bool showNodeIds() const { return m_showNodeIds; }

        const QVector<DisplacedNode>& displacedNodes() const { return m_nodes; }

        QSize minimumSizeHint() const override;
        QSize sizeHint() const override;
    protected:
        void paintEvent(QPaintEvent* event) override;

    private:
        void rebuild();

        TASProject m_project;
        QVector<DisplacedNode> m_nodes;
        QHash<int, ElementResult> m_elementResults;
        double m_scale = 1.0;
        bool m_showUndeformed = true;
        bool m_showNodeIds = true;
    };
}
