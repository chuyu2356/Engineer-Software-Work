#include "Model/TrussModelView.h"

#include <QFont>
#include <QFontMetricsF>
#include <QGraphicsEllipseItem>
#include <QGraphicsItem>
#include <QGraphicsLineItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QPen>
#include <QShowEvent>
#include <QStyle>
#include <QStyleOptionGraphicsItem>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace TAS
{
    namespace
    {
        const QColor CanvasBackground(QStringLiteral("#F8FAFC"));
        const QColor GridDotColor(QStringLiteral("#D8E0EC"));
        const QColor ElementColor(QStringLiteral("#2563EB"));
        const QColor NodeColor(QStringLiteral("#17324D"));
        const QColor SelectedColor(QStringLiteral("#EA580C"));
        const QColor TextColor(QStringLiteral("#1E293B"));

        /**
         * @brief 杆件线图元。取消 Qt 对选中线图元自带的虚线外框，选中态由橙色粗线表达。
         */
        class TrussLineItem : public QGraphicsLineItem
        {
        public:
            using QGraphicsLineItem::QGraphicsLineItem;

            void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override
            {
                QStyleOptionGraphicsItem plain(*option);
                plain.state &= ~QStyle::State_Selected;
                QGraphicsLineItem::paint(painter, &plain, widget);
            }
        };

        /**
         * @brief 带白色圆角底板的标签。ItemIgnoresTransformations 保证缩放时字号、底板大小不变。
         */
        class LabelTag : public QGraphicsItem
        {
        public:
            LabelTag(const QString& text, const QColor& foreground, const QFont& font,
                     QGraphicsItem* parent = nullptr)
                : QGraphicsItem(parent), m_text(text), m_font(font), m_foreground(foreground)
            {
                setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
                setAcceptedMouseButtons(Qt::NoButton);
                const QFontMetricsF metrics(m_font);
                const QRectF textRect = metrics.boundingRect(text);
                m_rect = QRectF(-textRect.width() / 2.0 - 5.0, -textRect.height() / 2.0 - 2.0,
                                textRect.width() + 10.0, textRect.height() + 4.0);
                setZValue(10.0);
            }

            QRectF boundingRect() const override { return m_rect; }
            QString text() const { return m_text; }

            void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override
            {
                painter->setRenderHint(QPainter::Antialiasing, true);
                painter->setPen(QPen(QColor(QStringLiteral("#CBD5E1")), 0.8));
                painter->setBrush(QColor(255, 255, 255, 235));
                painter->drawRoundedRect(m_rect, 4.0, 4.0);
                painter->setFont(m_font);
                painter->setPen(m_foreground);
                painter->drawText(m_rect, Qt::AlignCenter, m_text);
            }

        private:
            QString m_text;
            QFont m_font;
            QColor m_foreground;
            QRectF m_rect;
        };
    }

    TrussModelView::TrussModelView(QWidget* parent)
        : QGraphicsView(parent)
    {
        setObjectName(QStringLiteral("modelCanvas"));
        m_scene = new QGraphicsScene(this);
        setScene(m_scene);
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        setBackgroundBrush(CanvasBackground);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        setResizeAnchor(QGraphicsView::AnchorViewCenter);
        setMinimumSize(340, 300);
        setMouseTracking(true);
        connect(m_scene, &QGraphicsScene::selectionChanged,
                this, &TrussModelView::handleSceneSelectionChanged);
    }

    void TrussModelView::setModelData(const QVector<Node>& nodes, const QVector<Element>& elements)
    {
        m_updatingSelection = true;
        m_scene->clear();
        m_nodeItems.clear();
        m_elementItems.clear();
        m_labelItems.clear();
        m_needInitialFit = false;

        QHash<int, const Node*> nodeById;
        for (const Node& node : nodes)
            nodeById.insert(node.id, &node);

        double minX = 0.0;
        double maxX = 0.0;
        double minY = 0.0;
        double maxY = 0.0;
        bool hasNode = false;
        for (const Node& node : nodes)
        {
            if (!hasNode)
            {
                minX = maxX = node.x;
                minY = maxY = node.y;
                hasNode = true;
            }
            else
            {
                minX = std::min(minX, node.x);
                maxX = std::max(maxX, node.x);
                minY = std::min(minY, node.y);
                maxY = std::max(maxY, node.y);
            }
        }

        QFont labelFont(QStringLiteral("Microsoft YaHei UI"));
        labelFont.setPointSize(8);
        labelFont.setBold(true);

        for (const Element& element : elements)
        {
            const Node* first = nodeById.value(element.node1, nullptr);
            const Node* second = nodeById.value(element.node2, nullptr);
            if (first == nullptr || second == nullptr || first->id == second->id)
                continue;
            const double dx = second->x - first->x;
            const double dy = -(second->y - first->y);
            auto* line = new TrussLineItem(0.0, 0.0, dx, dy);
            line->setPos(first->x, -first->y);
            QPen pen(ElementColor);
            pen.setWidthF(2.8);
            pen.setCosmetic(true);
            pen.setCapStyle(Qt::RoundCap);
            line->setPen(pen);
            line->setData(KindRole, ElementKind);
            line->setData(IdRole, element.id);
            line->setFlag(QGraphicsItem::ItemIsSelectable, true);
            line->setAcceptedMouseButtons(Qt::LeftButton);
            line->setCursor(Qt::PointingHandCursor);
            const double length = std::hypot(dx, dy);
            line->setToolTip(QStringLiteral("杆件 %1\n节点 %2 → 节点 %3\n长度：%4（模型单位）")
                                 .arg(element.id).arg(element.node1).arg(element.node2)
                                 .arg(length, 0, 'f', 6));
            m_scene->addItem(line);
            m_elementItems.insert(element.id, line);

            auto* label = new LabelTag(QStringLiteral("杆%1").arg(element.id), ElementColor, labelFont, line);
            label->setPos(dx / 2.0, dy / 2.0);
            m_labelItems.append(label);
        }

        for (const Node& node : nodes)
        {
            auto* item = new QGraphicsEllipseItem(-5.5, -5.5, 11.0, 11.0);
            item->setPos(node.x, -node.y);
            item->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
            item->setFlag(QGraphicsItem::ItemIsSelectable, true);
            item->setAcceptedMouseButtons(Qt::LeftButton);
            item->setCursor(Qt::PointingHandCursor);
            item->setZValue(5.0);
            item->setBrush(NodeColor);
            QPen borderPen(Qt::white);
            borderPen.setWidthF(1.6);
            borderPen.setCosmetic(true);
            item->setPen(borderPen);
            item->setData(KindRole, NodeKind);
            item->setData(IdRole, node.id);
            item->setToolTip(QStringLiteral("节点 %1\n坐标：(%2, %3)")
                                 .arg(node.id).arg(node.x, 0, 'g', 12).arg(node.y, 0, 'g', 12));
            m_scene->addItem(item);
            m_nodeItems.insert(node.id, item);

            auto* label = new LabelTag(QStringLiteral("N%1").arg(node.id), TextColor, labelFont, item);
            // 父项已忽略视图缩放，因此此偏移使用屏幕像素，标签位于圆点右上方。
            label->setPos(16.0, -15.0);
            m_labelItems.append(label);
        }

        if (!nodes.isEmpty())
        {
            const double width = maxX - minX;
            const double height = maxY - minY;
            double span = std::max(width, height);
            if (!(span > 0.0) || !std::isfinite(span))
                span = 1.0;
            const double margin = span * 0.14;
            // 场景采用屏幕坐标方向：场景 y = -模型 y。
            m_fitRect = QRectF(minX - margin, -maxY - margin,
                               width + 2.0 * margin, height + 2.0 * margin);
            m_scene->setSceneRect(m_fitRect);
            m_needInitialFit = true;
            QTimer::singleShot(0, this, &TrussModelView::fitModel);
        }
        else
        {
            m_fitRect = QRectF();
            m_scene->setSceneRect(QRectF());
            resetTransform();
        }

        setLabelsVisible(m_labelsVisible);
        m_updatingSelection = false;
        viewport()->update();
    }

    void TrussModelView::clearModelData()
    {
        setModelData(QVector<Node>(), QVector<Element>());
    }

    bool TrussModelView::hasVisualModel() const
    {
        return !m_nodeItems.isEmpty() || !m_elementItems.isEmpty();
    }

    QStringList TrussModelView::modelLabelTexts() const
    {
        QStringList result;
        for (QGraphicsItem* item : m_labelItems)
        {
            auto* label = dynamic_cast<LabelTag*>(item);
            if (label != nullptr)
                result.append(label->text());
        }
        return result;
    }

    QStringList TrussModelView::visibleLabelTexts() const
    {
        QStringList result;
        for (QGraphicsItem* item : m_labelItems)
        {
            auto* label = dynamic_cast<LabelTag*>(item);
            if (label != nullptr && label->isVisible())
                result.append(label->text());
        }
        return result;
    }

    void TrussModelView::setLabelsVisible(bool visible)
    {
        m_labelsVisible = visible;
        for (QGraphicsItem* item : m_labelItems)
            item->setVisible(visible);
        viewport()->update();
    }

    void TrussModelView::fitModel()
    {
        if (!hasVisualModel() || m_fitRect.isEmpty())
            return;
        resetTransform();
        fitInView(m_fitRect, Qt::KeepAspectRatio);
        m_needInitialFit = false;
    }

    void TrussModelView::zoomBy(double factor)
    {
        if (!hasVisualModel())
            return;
        const double scaleValue = transform().m11();
        if (factor > 1.0 && scaleValue > 100000.0)
            return;
        if (factor < 1.0 && scaleValue < 1.0e-5)
            return;
        scale(factor, factor);
        viewport()->update();
    }

    void TrussModelView::zoomIn() { zoomBy(1.18); }
    void TrussModelView::zoomOut() { zoomBy(1.0 / 1.18); }

    void TrussModelView::showEvent(QShowEvent* event)
    {
        QGraphicsView::showEvent(event);
        if (m_needInitialFit)
            QTimer::singleShot(0, this, &TrussModelView::fitModel);
    }

    void TrussModelView::wheelEvent(QWheelEvent* event)
    {
        if (!hasVisualModel())
        {
            event->ignore();
            return;
        }
        const int delta = event->angleDelta().y();
        if (delta > 0)
            zoomIn();
        else if (delta < 0)
            zoomOut();
        event->accept();
    }

    void TrussModelView::updateSelectionAppearance()
    {
        for (auto it = m_elementItems.constBegin(); it != m_elementItems.constEnd(); ++it)
        {
            QGraphicsLineItem* item = it.value();
            QPen pen(item->isSelected() ? SelectedColor : ElementColor);
            pen.setWidthF(item->isSelected() ? 4.2 : 2.8);
            pen.setCosmetic(true);
            pen.setCapStyle(Qt::RoundCap);
            item->setPen(pen);
            item->setZValue(item->isSelected() ? 4.0 : 1.0);
        }
        for (auto it = m_nodeItems.constBegin(); it != m_nodeItems.constEnd(); ++it)
        {
            QGraphicsEllipseItem* item = it.value();
            item->setBrush(item->isSelected() ? SelectedColor : NodeColor);
            QPen border = item->pen();
            border.setWidthF(item->isSelected() ? 2.8 : 1.6);
            border.setCosmetic(true);
            item->setPen(border);
            item->setScale(item->isSelected() ? 1.25 : 1.0);
        }
    }

    void TrussModelView::handleSceneSelectionChanged()
    {
        if (m_updatingSelection)
            return;
        updateSelectionAppearance();
        const QList<QGraphicsItem*> selected = m_scene->selectedItems();
        for (QGraphicsItem* item : selected)
        {
            const int kind = item->data(KindRole).toInt();
            const int id = item->data(IdRole).toInt();
            if (kind == NodeKind)
            {
                emit nodeSelected(id);
                return;
            }
            if (kind == ElementKind)
            {
                emit elementSelected(id);
                return;
            }
        }
        emit selectionCleared();
    }

    void TrussModelView::selectNode(int id)
    {
        QGraphicsEllipseItem* item = m_nodeItems.value(id, nullptr);
        if (item == nullptr)
            return;
        m_updatingSelection = true;
        m_scene->clearSelection();
        item->setSelected(true);
        m_updatingSelection = false;
        handleSceneSelectionChanged();
        ensureVisible(item, 80, 80);
    }

    void TrussModelView::selectElement(int id)
    {
        QGraphicsLineItem* item = m_elementItems.value(id, nullptr);
        if (item == nullptr)
            return;
        m_updatingSelection = true;
        m_scene->clearSelection();
        item->setSelected(true);
        m_updatingSelection = false;
        handleSceneSelectionChanged();
        ensureVisible(item, 80, 80);
    }

    void TrussModelView::drawBackground(QPainter* painter, const QRectF& rect)
    {
        QGraphicsView::drawBackground(painter, rect);
        painter->save();
        painter->resetTransform();
        painter->setPen(QPen(GridDotColor, 1.0));
        const int spacing = 24;
        for (int x = spacing; x < viewport()->width(); x += spacing)
        {
            for (int y = spacing; y < viewport()->height(); y += spacing)
                painter->drawPoint(x, y);
        }
        painter->restore();
    }

    void TrussModelView::drawForeground(QPainter* painter, const QRectF& rect)
    {
        QGraphicsView::drawForeground(painter, rect);
        if (hasVisualModel())
            return;
        painter->save();
        painter->resetTransform();
        const QRect viewportRect = viewport()->rect();
        const QRect upper(viewportRect.left() + 24, viewportRect.top() + viewportRect.height() / 2 - 58,
                          viewportRect.width() - 48, 42);
        const QRect lower(viewportRect.left() + 24, upper.bottom() + 4,
                          viewportRect.width() - 48, 32);
        QFont titleFont(QStringLiteral("Microsoft YaHei UI"));
        titleFont.setPointSize(14);
        titleFont.setBold(true);
        painter->setFont(titleFont);
        painter->setPen(QColor(QStringLiteral("#334155")));
        painter->drawText(upper, Qt::AlignCenter, QStringLiteral("尚未导入或建立桁架模型"));
        QFont hintFont(QStringLiteral("Microsoft YaHei UI"));
        hintFont.setPointSize(9);
        painter->setFont(hintFont);
        painter->setPen(QColor(QStringLiteral("#64748B")));
        painter->drawText(lower, Qt::AlignCenter,
                          QStringLiteral("点击右上角“导入模型”，或手工添加节点与杆件"));
        painter->restore();
    }
}
