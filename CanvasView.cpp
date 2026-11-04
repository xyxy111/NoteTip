#include "CanvasView.h"
#include "UiTheme.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGraphicsItem>
#include <QGraphicsPathItem>
#include <QGraphicsScene>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <QScrollBar>
#include <QStyleOptionGraphicsItem>
#include <QTextLayout>
#include <QUrl>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <functional>

namespace {
QFont canvasFont(int pixels, int weight = QFont::Normal)
{
    QFont font = QApplication::font();
    font.setPixelSize(pixels);
    font.setWeight(weight);
    return font;
}

void drawTextBlock(QPainter *painter, const QRectF &rect, const QString &text,
                   const QFont &font, const QColor &color)
{
    painter->save();
    painter->setClipRect(rect);
    painter->setFont(font);
    painter->setPen(color);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    QString normalized = text;
    normalized.replace(QLatin1Char('\n'), QChar::LineSeparator);
    QTextLayout layout(normalized, font);
    layout.setTextOption(option);
    layout.beginLayout();
    qreal y = 0;
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(rect.width());
        line.setPosition(QPointF(0, y));
        if (y + line.height() > rect.height())
            break;
        y += line.height() + 4;
    }
    layout.endLayout();
    layout.draw(painter, rect.topLeft());
    painter->restore();
}

QPainterPath connectionPath(const QRectF &from, const QRectF &to)
{
    const QPointF difference = to.center() - from.center();
    QPointF start, end, control1, control2;
    if (qAbs(difference.x()) >= qAbs(difference.y()) * 0.7) {
        const qreal direction = difference.x() >= 0 ? 1 : -1;
        start = QPointF(direction > 0 ? from.right() : from.left(), from.center().y());
        end = QPointF(direction > 0 ? to.left() : to.right(), to.center().y());
        const qreal bend = qMax(55.0, qAbs(end.x() - start.x()) * 0.5);
        control1 = start + QPointF(direction * bend, 0);
        control2 = end - QPointF(direction * bend, 0);
    } else {
        const qreal direction = difference.y() >= 0 ? 1 : -1;
        start = QPointF(from.center().x(), direction > 0 ? from.bottom() : from.top());
        end = QPointF(to.center().x(), direction > 0 ? to.top() : to.bottom());
        const qreal bend = qMax(55.0, qAbs(end.y() - start.y()) * 0.5);
        control1 = start + QPointF(0, direction * bend);
        control2 = end - QPointF(0, direction * bend);
    }
    QPainterPath path(start);
    path.cubicTo(control1, control2, end);
    return path;
}
}

class CanvasNodeItem : public QGraphicsItem
{
public:
    enum { Type = UserType + 1 };
    explicit CanvasNodeItem(const BoardNode &node) : m_node(node)
    {
        setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
        setAcceptHoverEvents(true);
        setPos(node.position);
    }
    int type() const override { return Type; }
    QRectF boundingRect() const override { return QRectF(QPointF(-8, -8), m_node.size + QSizeF(16, 22)); }
    QPainterPath shape() const override
    {
        QPainterPath path;
        path.addRoundedRect(QRectF(QPointF(), m_node.size), 12, 12);
        return path;
    }
    QRectF cardRect() const { return QRectF(pos(), m_node.size); }
    QString id() const { return m_node.id; }
    const BoardNode &node() const { return m_node; }
    void setNode(const BoardNode &node)
    {
        prepareGeometryChange();
        m_node = node;
        setPos(node.position);
        setToolTip(node.title + QStringLiteral("\n双击编辑 · 拖动整理"));
        update();
    }
    std::function<void()> moved;
    bool searchMatch = false;
    bool connectionSource = false;

    void paintElement(QPainter *painter, const NoteElement &element) const
    {
        const QRectF r = element.geometry;
        if (element.kind == QStringLiteral("text")) {
            QFont font = QApplication::font();
            font.setPixelSize(element.fontSize);
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            painter->setPen(element.color);
            painter->drawText(r, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, element.text);
        } else if (element.kind == QStringLiteral("rect")) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(element.color, element.penWidth));
            painter->drawRoundedRect(r, 4, 4);
        } else if (element.kind == QStringLiteral("ellipse")) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(element.color, element.penWidth));
            painter->drawEllipse(r);
        } else if (element.kind == QStringLiteral("line")) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(element.color, element.penWidth, Qt::SolidLine, Qt::RoundCap));
            painter->drawLine(QPointF(r.x(), r.y()), QPointF(r.x() + r.width(), r.y() + r.height()));
        } else if (element.kind == QStringLiteral("image")) {
            if (!element.image.isNull()) {
                painter->setRenderHint(QPainter::SmoothPixmapTransform);
                painter->drawImage(r, element.image);
            }
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(UiTheme::current().cardMuted, 1));
            painter->drawRect(r);
        }
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        const QRectF card(QPointF(), m_node.size);
        const bool image = m_node.kind == QStringLiteral("image");
        const QColor ink = UiTheme::current().cardInk;
        const QColor muted = UiTheme::current().cardMuted;
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0, 0, 0, 22));
        painter->drawRoundedRect(card.translated(0, 7), 13, 13);
        painter->setBrush(image ? UiTheme::current().imageCard : m_node.color);
        painter->drawRoundedRect(card, 12, 12);

        if (image) {
            const QRectF imageRect(6, 6, card.width() - 12, card.height() - 80);
            QPainterPath clip;
            clip.addRoundedRect(imageRect, 9, 9);
            painter->save();
            painter->setClipPath(clip);
            const QSizeF sourceSize = m_node.image.size();
            if (!m_node.image.isNull()) {
                const qreal scale = qMax(imageRect.width() / sourceSize.width(), imageRect.height() / sourceSize.height());
                const QSizeF scaled = sourceSize * scale;
                const QRectF target(imageRect.center() - QPointF(scaled.width() / 2, scaled.height() / 2), scaled);
                painter->setRenderHint(QPainter::SmoothPixmapTransform);
                painter->drawImage(target, m_node.image);
            }
            painter->restore();
            drawTextBlock(painter, QRectF(18, card.height() - 60, card.width() - 36, 27), m_node.title, canvasFont(16, QFont::DemiBold), ink);
        } else {
            painter->setFont(canvasFont(10, QFont::DemiBold));
            const QString tag = m_node.tag.isEmpty() ? QStringLiteral("IDEA") : m_node.tag;
            const QString displayTag = QFontMetrics(painter->font()).elidedText(tag, Qt::ElideRight, int(card.width() - 78));
            const qreal tagWidth = QFontMetricsF(painter->font()).horizontalAdvance(displayTag) + 18;
            painter->setBrush(QColor(30, 30, 40, 15));
            painter->drawRoundedRect(QRectF(20, 19, tagWidth, 23), 5, 5);
            painter->setPen(muted);
            painter->drawText(QRectF(20, 19, tagWidth, 23), Qt::AlignCenter, displayTag);
            drawTextBlock(painter, QRectF(20, 57, card.width() - 40, 52), m_node.title,
                          canvasFont(18, QFont::DemiBold), ink);
            drawTextBlock(painter, QRectF(20, 114, card.width() - 40, card.height() - 154), m_node.text,
                          canvasFont(13), muted);
            if (!m_node.elements.isEmpty()) {
                QPainterPath cardClip;
                cardClip.addRoundedRect(card.adjusted(4, 4, -4, -30), 9, 9);
                painter->save();
                painter->setClipPath(cardClip);
                painter->setOpacity(0.85);
                for (const NoteElement &element : m_node.elements)
                    paintElement(painter, element);
                painter->restore();
            }
        }
        painter->setFont(canvasFont(10));
        painter->setPen(QColor(64, 64, 72, 155));
        painter->drawText(QRectF(20, card.height() - 28, card.width() - 40, 15),
                          Qt::AlignLeft | Qt::AlignVCenter, image ? QStringLiteral("IMAGE  /  视觉参考")
                          : m_node.elements.isEmpty() ? QStringLiteral("NOTE  /  灵感便签")
                          : QStringLiteral("NOTE  /  便签 + %1 个图元").arg(m_node.elements.size()));
        painter->setBrush(QColor(55, 55, 65, 115));
        painter->setPen(Qt::NoPen);
        for (int i = 0; i < 3; ++i)
            painter->drawEllipse(QPointF(card.right() - 21 - i * 5, card.bottom() - 20), 1, 1);

        if (isSelected() || m_hovered || searchMatch || connectionSource) {
            QColor border = isSelected() ? UiTheme::current().selectionBorder : UiTheme::current().hoverBorder;
            if (searchMatch) border = UiTheme::current().searchBorder;
            if (connectionSource) border = UiTheme::current().linkBorder;
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(border, isSelected() || connectionSource ? 2.5 : 1.4));
            painter->drawRoundedRect(card.adjusted(-3, -3, 3, 3), 14, 14);
        }
        if (isSelected() || connectionSource) {
            painter->setBrush(UiTheme::current().handleFill);
            painter->setPen(QPen(UiTheme::current().handleBorder, 1.5));
            painter->drawEllipse(QPointF(card.left() - 3, card.center().y()), 4, 4);
            painter->drawEllipse(QPointF(card.right() + 3, card.center().y()), 4, 4);
        }
    }
protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
    {
        if (change == ItemPositionChange) {
            const QPointF point = value.toPointF();
            return QPointF(qBound(-48000.0, point.x(), 48000.0), qBound(-48000.0, point.y(), 48000.0));
        }
        if (change == ItemPositionHasChanged && moved) moved();
        if (change == ItemSelectedHasChanged) setZValue(value.toBool() ? 3 : 1);
        return QGraphicsItem::itemChange(change, value);
    }
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_hovered = true;
        update();
        QGraphicsItem::hoverEnterEvent(event);
    }
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override
    {
        m_hovered = false;
        update();
        QGraphicsItem::hoverLeaveEvent(event);
    }
private:
    BoardNode m_node;
    bool m_hovered = false;
};

class CanvasConnectionItem : public QGraphicsPathItem
{
public:
    enum { Type = UserType + 2 };
    explicit CanvasConnectionItem(const BoardConnection &connection) : data(connection)
    {
        setFlag(ItemIsSelectable);
        setZValue(-1);
        setToolTip(QStringLiteral("连接 · 选中后按 Delete 移除"));
        setPen(QPen(UiTheme::current().connection, 2));
    }
    int type() const override { return Type; }
    QPainterPath shape() const override
    {
        QPainterPathStroker stroker;
        stroker.setWidth(16);
        return stroker.createStroke(path());
    }
    QRectF boundingRect() const override { return path().boundingRect().adjusted(-12, -12, 12, 12); }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        const QColor color = isSelected() ? UiTheme::current().connectionSelected : UiTheme::current().connection;
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(QPen(color, isSelected() ? 3 : 1.7, Qt::SolidLine, Qt::RoundCap));
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(path());
        const QPointF end = path().pointAtPercent(1);
        const QPointF before = path().pointAtPercent(0.96);
        const qreal angle = std::atan2(end.y() - before.y(), end.x() - before.x());
        QPolygonF arrow;
        arrow << end << end - QPointF(qCos(angle - 0.45) * 11, qSin(angle - 0.45) * 11)
              << end - QPointF(qCos(angle + 0.45) * 11, qSin(angle + 0.45) * 11);
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawPolygon(arrow);
    }
    BoardConnection data;
};

CanvasView::CanvasView(BoardDocument *document, QWidget *parent)
    : QGraphicsView(parent), m_document(document)
{
    setObjectName(QStringLiteral("canvasView"));
    setScene(new QGraphicsScene(this));
    setSceneRect(-50000, -50000, 100000, 100000);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    setViewportUpdateMode(BoundingRectViewportUpdate);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    setDragMode(RubberBandDrag);
    setTransformationAnchor(NoAnchor);
    setResizeAnchor(AnchorViewCenter);
    setAcceptDrops(true);
    setMouseTracking(true);
    setBackgroundBrush(UiTheme::current().canvas);
    connect(document, &BoardDocument::changed, this, &CanvasView::syncDocument);
    connect(document, &BoardDocument::boardReplaced, this, [this] {
        cancelConnection();
        scene()->clearSelection();
        setSearchQuery(QString());
    });
    connect(scene(), &QGraphicsScene::selectionChanged, this, &CanvasView::selectionInfoChanged);
    syncDocument();
    centerOn(450, 240);
}

CanvasView::~CanvasView()
{
    m_syncing = true;
    scene()->disconnect(this);
    m_document->disconnect(this);
    for (CanvasNodeItem *item : m_nodes) item->moved = nullptr;
}

BoardDocument *CanvasView::document() const { return m_document; }
CanvasView::Tool CanvasView::tool() const { return m_tool; }
qreal CanvasView::zoomFactor() const { return transform().m11(); }
QPointF CanvasView::viewportCenter() const { return mapToScene(viewport()->rect().center()); }
QRectF CanvasView::visibleSceneRect() const { return mapToScene(viewport()->rect()).boundingRect(); }

void CanvasView::setTool(Tool tool)
{
    cancelConnection();
    m_tool = tool;
    setDragMode(tool == SelectTool ? RubberBandDrag : NoDrag);
    for (CanvasNodeItem *item : m_nodes) item->setFlag(QGraphicsItem::ItemIsMovable, tool == SelectTool);
    updateCursor();
    emit toolChanged(tool);
    if (tool == ConnectTool) emit hintRequested(QStringLiteral("依次点击两张卡片建立连接，Esc 退出"));
}

QRectF CanvasView::contentRect() const
{
    QRectF result;
    for (CanvasNodeItem *item : m_nodes) result = result.united(item->cardRect());
    return result;
}

QStringList CanvasView::selectedNodeIds() const
{
    QStringList ids;
    for (QGraphicsItem *item : scene()->selectedItems())
        if (item->type() == CanvasNodeItem::Type) ids << static_cast<CanvasNodeItem *>(item)->id();
    return ids;
}

QStringList CanvasView::selectedConnectionIds() const
{
    QStringList ids;
    for (QGraphicsItem *item : scene()->selectedItems())
        if (item->type() == CanvasConnectionItem::Type) ids << static_cast<CanvasConnectionItem *>(item)->data.id;
    return ids;
}

QPoint CanvasView::viewportPositionForNode(const QString &id) const
{
    CanvasNodeItem *item = m_nodes.value(id, nullptr);
    return item ? mapFromScene(item->cardRect().center()) : QPoint(-1, -1);
}

void CanvasView::selectNodes(const QStringList &ids)
{
    scene()->clearSelection();
    for (const QString &id : ids) if (m_nodes.contains(id)) m_nodes.value(id)->setSelected(true);
    viewport()->update();
}

void CanvasView::focusNode(const QString &id)
{
    if (!m_nodes.contains(id)) return;
    selectNodes(QStringList() << id);
    centerOn(m_nodes.value(id)->cardRect().center());
    emit viewportChanged();
}

void CanvasView::applyTheme()
{
    setBackgroundBrush(UiTheme::current().canvas);
    for (CanvasConnectionItem *item : m_connections) item->setPen(QPen(UiTheme::current().connection, 2));
    scene()->update();
    viewport()->update();
    emit viewportChanged();
}

void CanvasView::syncDocument()
{
    m_syncing = true;
    QSet<QString> existing;
    for (const BoardNode &node : m_document->state().nodes) existing.insert(node.id);
    for (const QString &id : m_nodes.keys()) {
        if (!existing.contains(id)) {
            CanvasNodeItem *item = m_nodes.take(id);
            item->moved = nullptr;
            delete item;
        }
    }
    for (const BoardNode &node : m_document->state().nodes) {
        CanvasNodeItem *item = m_nodes.value(node.id, nullptr);
        if (!item) {
            item = new CanvasNodeItem(node);
            scene()->addItem(item);
            m_nodes.insert(node.id, item);
            item->moved = [this] { if (!m_syncing) { refreshConnections(); emit viewportChanged(); } };
        }
        item->setNode(node);
        item->setFlag(QGraphicsItem::ItemIsMovable, m_tool == SelectTool);
    }
    existing.clear();
    for (const BoardConnection &connection : m_document->state().connections) existing.insert(connection.id);
    for (const QString &id : m_connections.keys())
        if (!existing.contains(id)) delete m_connections.take(id);
    for (const BoardConnection &connection : m_document->state().connections) {
        if (!m_connections.contains(connection.id)) {
            CanvasConnectionItem *item = new CanvasConnectionItem(connection);
            scene()->addItem(item);
            m_connections.insert(connection.id, item);
        } else m_connections.value(connection.id)->data = connection;
    }
    if (!m_connectionSource.isEmpty() && !m_nodes.contains(m_connectionSource)) cancelConnection();
    refreshConnections();
    updateSearch();
    m_syncing = false;
    viewport()->update();
    emit selectionInfoChanged();
    emit viewportChanged();
}

void CanvasView::refreshConnections()
{
    for (CanvasConnectionItem *item : m_connections) {
        if (m_nodes.contains(item->data.from) && m_nodes.contains(item->data.to))
            item->setPath(connectionPath(m_nodes.value(item->data.from)->cardRect(), m_nodes.value(item->data.to)->cardRect()));
    }
}

void CanvasView::setSearchQuery(const QString &query)
{
    m_searchQuery = query.trimmed();
    updateSearch();
}

QStringList CanvasView::searchResults() const { return m_searchResults; }

void CanvasView::updateSearch()
{
    m_searchResults.clear();
    for (const BoardNode &node : m_document->state().nodes) {
        CanvasNodeItem *item = m_nodes.value(node.id, nullptr);
        if (!item) continue;
        const bool match = !m_searchQuery.isEmpty() &&
                (node.title.contains(m_searchQuery, Qt::CaseInsensitive) ||
                 node.text.contains(m_searchQuery, Qt::CaseInsensitive) ||
                 node.tag.contains(m_searchQuery, Qt::CaseInsensitive));
        item->searchMatch = match;
        item->setOpacity(m_searchQuery.isEmpty() || match ? 1 : 0.25);
        item->update();
        if (match) m_searchResults << node.id;
    }
    for (CanvasConnectionItem *item : m_connections) item->setOpacity(m_searchQuery.isEmpty() ? 1 : 0.22);
    emit searchResultsChanged(m_searchResults.size());
}

void CanvasView::deleteSelection()
{
    m_document->removeItems(selectedNodeIds(), selectedConnectionIds());
}

void CanvasView::duplicateSelection()
{
    const QStringList copied = m_document->duplicateNodes(selectedNodeIds());
    selectNodes(copied);
}

void CanvasView::drawBackground(QPainter *painter, const QRectF &rect)
{
    painter->fillRect(rect, UiTheme::current().canvas);
    qreal spacing = 24;
    if (zoomFactor() < 0.45) spacing = 72;
    else if (zoomFactor() < 0.75) spacing = 48;
    QPen pen(UiTheme::current().canvasDot);
    pen.setWidthF(1.5);
    pen.setCosmetic(true);
    painter->setPen(pen);
    const qreal startX = qFloor(rect.left() / spacing) * spacing;
    const qreal startY = qFloor(rect.top() / spacing) * spacing;
    QVector<QPointF> dots;
    for (qreal x = startX; x < rect.right(); x += spacing)
        for (qreal y = startY; y < rect.bottom(); y += spacing) dots.append(QPointF(x, y));
    if (!dots.isEmpty()) painter->drawPoints(dots.constData(), dots.size());
}

void CanvasView::drawForeground(QPainter *painter, const QRectF &)
{
    if (!m_nodes.isEmpty()) return;
    painter->save();
    painter->resetTransform();
    const QRect area = viewport()->rect();
    painter->setFont(canvasFont(23, QFont::DemiBold));
    painter->setPen(UiTheme::current().emptyTitle);
    painter->drawText(area.adjusted(20, -46, -20, -46), Qt::AlignCenter, QStringLiteral("每个好想法，都从这里开始"));
    painter->setFont(canvasFont(13));
    painter->setPen(UiTheme::current().emptySubtitle);
    painter->drawText(area.adjusted(20, 25, -20, 25), Qt::AlignCenter, QStringLiteral("双击添加第一张便签，或把图片拖进来"));
    painter->restore();
}

void CanvasView::setZoom(qreal zoom, const QPoint &anchor)
{
    zoom = qBound(0.20, zoom, 2.50);
    const QPointF oldPoint = mapToScene(anchor);
    QTransform transformation;
    transformation.scale(zoom, zoom);
    setTransform(transformation);
    const QPointF newPoint = mapToScene(anchor);
    centerOn(viewportCenter() + oldPoint - newPoint);
    emit zoomChanged(zoomFactor());
    emit viewportChanged();
}

void CanvasView::zoomIn() { setZoom(zoomFactor() * 1.2, viewport()->rect().center()); }
void CanvasView::zoomOut() { setZoom(zoomFactor() / 1.2, viewport()->rect().center()); }
void CanvasView::resetZoom() { setZoom(1, viewport()->rect().center()); }

void CanvasView::fitContent()
{
    const QRectF bounds = contentRect().adjusted(-85, -65, 85, 140);
    if (m_nodes.isEmpty()) { resetZoom(); centerOn(0, 0); return; }
    const qreal scale = qMin(viewport()->width() / bounds.width(), viewport()->height() / bounds.height());
    setZoom(qMin(scale, 1.15), viewport()->rect().center());
    centerOn(bounds.center());
    emit viewportChanged();
}

void CanvasView::selectAllNodes()
{
    for (CanvasNodeItem *item : m_nodes) item->setSelected(true);
}

void CanvasView::centerOnScenePoint(const QPointF &point)
{
    centerOn(point);
    emit viewportChanged();
}

void CanvasView::wheelEvent(QWheelEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QPoint anchor = event->position().toPoint();
#else
    const QPoint anchor = event->pos();
#endif
    setZoom(zoomFactor() * qPow(1.0015, event->angleDelta().y()), anchor);
    event->accept();
}

CanvasNodeItem *CanvasView::nodeAt(const QPoint &position) const
{
    QGraphicsItem *item = itemAt(position);
    return item && item->type() == CanvasNodeItem::Type ? static_cast<CanvasNodeItem *>(item) : nullptr;
}

void CanvasView::mousePressEvent(QMouseEvent *event)
{
    setFocus();
    if (event->button() == Qt::MiddleButton ||
            (event->button() == Qt::LeftButton && (m_spacePressed || m_tool == HandTool))) {
        m_panning = true;
        m_lastPanPosition = event->pos();
        updateCursor();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && m_tool == ConnectTool) {
        CanvasNodeItem *item = nodeAt(event->pos());
        if (!item) { cancelConnection(); event->accept(); return; }
        if (m_connectionSource.isEmpty()) {
            m_connectionSource = item->id();
            item->connectionSource = true;
            item->update();
            m_connectionPreview = scene()->addPath(QPainterPath(), QPen(UiTheme::current().linkBorder, 2, Qt::DashLine));
            m_connectionPreview->setZValue(-0.5);
        } else {
            const bool connected = m_document->connectNodes(m_connectionSource, item->id());
            cancelConnection();
            emit hintRequested(connected ? QStringLiteral("已建立连接 · 可以继续连接其他卡片") : QStringLiteral("请选择两张不同且尚未连接的卡片"));
        }
        event->accept();
        return;
    }
    m_pressPosition = event->pos();
    QGraphicsView::mousePressEvent(event);
    m_dragPositions.clear();
    if (event->button() == Qt::LeftButton && nodeAt(event->pos()))
        for (const QString &id : selectedNodeIds()) m_dragPositions.insert(id, m_nodes.value(id)->pos());
}

void CanvasView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        const QPoint delta = event->pos() - m_lastPanPosition;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        m_lastPanPosition = event->pos();
        event->accept();
        return;
    }
    if (m_connectionPreview && m_nodes.contains(m_connectionSource)) {
        const QPointF target = mapToScene(event->pos());
        m_connectionPreview->setPath(connectionPath(m_nodes.value(m_connectionSource)->cardRect(), QRectF(target, QSizeF(1, 1))));
    }
    QGraphicsView::mouseMoveEvent(event);
}

void CanvasView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_panning && (event->button() == Qt::LeftButton || event->button() == Qt::MiddleButton)) {
        m_panning = false;
        updateCursor();
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton && !m_dragPositions.isEmpty()) {
        QMap<QString, QPointF> changes;
        for (auto it = m_dragPositions.constBegin(); it != m_dragPositions.constEnd(); ++it)
            if (m_nodes.contains(it.key()) && m_nodes.value(it.key())->pos() != it.value())
                changes.insert(it.key(), m_nodes.value(it.key())->pos());
        m_dragPositions.clear();
        if (!changes.isEmpty()) m_document->moveNodes(changes);
    }
}

void CanvasView::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_tool == SelectTool && !m_spacePressed) {
        CanvasNodeItem *item = nodeAt(event->pos());
        if (item) emit editNodeRequested(item->id());
        else emit createNoteRequested(mapToScene(event->pos()));
        event->accept();
        return;
    }
    QGraphicsView::mouseDoubleClickEvent(event);
}

void CanvasView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spacePressed = true;
        updateCursor();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        cancelConnection();
        setTool(SelectTool);
        scene()->clearSelection();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        deleteSelection();
        event->accept();
        return;
    }
    if (event->matches(QKeySequence::SelectAll)) { selectAllNodes(); event->accept(); return; }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        const QStringList selected = selectedNodeIds();
        if (selected.size() == 1) emit editNodeRequested(selected.first());
        event->accept();
        return;
    }
    if (!(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        if (event->key() == Qt::Key_V) { setTool(SelectTool); return; }
        if (event->key() == Qt::Key_H) { setTool(HandTool); return; }
        if (event->key() == Qt::Key_C) { setTool(ConnectTool); return; }
        if (event->key() == Qt::Key_N) { emit createNoteRequested(viewportCenter()); return; }
        if (event->key() == Qt::Key_F) { fitContent(); return; }
    }
    QGraphicsView::keyPressEvent(event);
}

void CanvasView::keyReleaseEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spacePressed = false;
        updateCursor();
        event->accept();
        return;
    }
    QGraphicsView::keyReleaseEvent(event);
}

void CanvasView::focusOutEvent(QFocusEvent *event)
{
    m_spacePressed = false;
    m_panning = false;
    updateCursor();
    QGraphicsView::focusOutEvent(event);
}

void CanvasView::cancelConnection()
{
    if (m_nodes.contains(m_connectionSource)) {
        m_nodes.value(m_connectionSource)->connectionSource = false;
        m_nodes.value(m_connectionSource)->update();
    }
    m_connectionSource.clear();
    delete m_connectionPreview;
    m_connectionPreview = nullptr;
}

void CanvasView::updateCursor()
{
    viewport()->setCursor(m_panning ? Qt::ClosedHandCursor :
                          (m_spacePressed || m_tool == HandTool) ? Qt::OpenHandCursor :
                          m_tool == ConnectTool ? Qt::CrossCursor : Qt::ArrowCursor);
}

void CanvasView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    emit viewportChanged();
}

void CanvasView::scrollContentsBy(int dx, int dy)
{
    QGraphicsView::scrollContentsBy(dx, dy);
    emit viewportChanged();
}

void CanvasView::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls() || event->mimeData()->hasImage()) event->acceptProposedAction();
}

void CanvasView::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasUrls() || event->mimeData()->hasImage()) event->acceptProposedAction();
}

void CanvasView::dropEvent(QDropEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint position = event->position().toPoint();
#else
    const QPoint position = event->pos();
#endif
    if (event->mimeData()->hasUrls()) {
        QStringList paths;
        for (const QUrl &url : event->mimeData()->urls()) if (url.isLocalFile()) paths << url.toLocalFile();
        if (!paths.isEmpty()) emit importImagesRequested(paths, mapToScene(position));
        event->acceptProposedAction();
    } else if (event->mimeData()->hasImage()) {
        const QImage image = qvariant_cast<QImage>(event->mimeData()->imageData());
        const QString id = m_document->addImage(mapToScene(position), image, QStringLiteral("粘贴的图片"));
        if (!id.isEmpty()) selectNodes(QStringList() << id);
        event->acceptProposedAction();
    }
}

void CanvasView::contextMenuEvent(QContextMenuEvent *event)
{
    CanvasNodeItem *item = nodeAt(event->pos());
    if (item && !item->isSelected()) selectNodes(QStringList() << item->id());
    QMenu menu(this);
    if (item) {
        QAction *edit = menu.addAction(QStringLiteral("编辑卡片"));
        connect(edit, &QAction::triggered, this, [this, item] { emit editNodeRequested(item->id()); });
        menu.addAction(QStringLiteral("复制卡片    Ctrl+D"), this, &CanvasView::duplicateSelection);
        menu.addAction(QStringLiteral("从这里连接"), this, [this, item] {
            setTool(ConnectTool);
            m_connectionSource = item->id();
            item->connectionSource = true;
            item->update();
            m_connectionPreview = scene()->addPath(QPainterPath(), QPen(UiTheme::current().linkBorder, 2, Qt::DashLine));
            m_connectionPreview->setZValue(-0.5);
        });
        menu.addSeparator();
        menu.addAction(QStringLiteral("删除选中项    Delete"), this, &CanvasView::deleteSelection);
    } else {
        const QPointF position = mapToScene(event->pos());
        menu.addAction(QStringLiteral("在这里添加便签"), this, [this, position] { emit createNoteRequested(position); });
        menu.addAction(QStringLiteral("适应全部内容    F"), this, &CanvasView::fitContent);
        menu.addAction(QStringLiteral("回到 100%"), this, &CanvasView::resetZoom);
    }
    menu.exec(event->globalPos());
}

QImage CanvasView::renderBoard(QString *error)
{
    QRectF bounds = contentRect().adjusted(-60, -60, 60, 60);
    if (m_nodes.isEmpty()) {
        if (error) *error = QStringLiteral("白板还是空的，先添加一些内容再导出吧。");
        return QImage();
    }
    // Bound export memory independently of the virtual canvas extent.
    const qreal scale = qMin(2.0, qMin(4096.0 / bounds.width(), 4096.0 / bounds.height()));
    const QSize size(qMax(1, qCeil(bounds.width() * scale)), qMax(1, qCeil(bounds.height() * scale)));
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) { if (error) *error = QStringLiteral("无法为导出图像分配内存。"); return image; }
    image.fill(UiTheme::current().canvas);
    const QStringList selection = selectedNodeIds();
    const QStringList selectedConnections = selectedConnectionIds();
    const QString query = m_searchQuery;
    setSearchQuery(QString());
    scene()->clearSelection();
    cancelConnection();
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    scene()->render(&painter, QRectF(QPointF(), size), bounds, Qt::KeepAspectRatio);
    painter.end();
    selectNodes(selection);
    for (const QString &id : selectedConnections) if (m_connections.contains(id)) m_connections.value(id)->setSelected(true);
    setSearchQuery(query);
    return image;
}

CanvasMiniMap::CanvasMiniMap(CanvasView *view, QWidget *parent) : QWidget(parent), m_view(view)
{
    setObjectName(QStringLiteral("miniMap"));
    setMinimumHeight(115);
    setMaximumHeight(145);
    setCursor(Qt::PointingHandCursor);
    setToolTip(QStringLiteral("点击缩略图快速移动画布"));
    connect(view, &CanvasView::viewportChanged, this, QOverload<>::of(&QWidget::update));
}

void CanvasMiniMap::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(UiTheme::current().canvas);
    painter.setPen(UiTheme::current().miniMapFrame);
    painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 8, 8);
    m_world = m_view->contentRect().united(m_view->visibleSceneRect()).adjusted(-45, -45, 45, 45);
    if (m_world.isEmpty()) return;
    const qreal scale = qMin((width() - 20) / m_world.width(), (height() - 20) / m_world.height());
    const QSizeF mapSize(m_world.width() * scale, m_world.height() * scale);
    m_map = QRectF(QPointF((width() - mapSize.width()) / 2, (height() - mapSize.height()) / 2), mapSize);
    painter.save();
    painter.setClipRect(rect().adjusted(3, 3, -3, -3));
    const auto mapped = [this, scale](const QRectF &rectangle) {
        return QRectF(m_map.topLeft() + (rectangle.topLeft() - m_world.topLeft()) * scale, rectangle.size() * scale);
    };
    painter.setPen(Qt::NoPen);
    for (const BoardNode &node : m_view->document()->state().nodes) {
        painter.setBrush(node.kind == QStringLiteral("image") ? UiTheme::current().imageCard.darker(115) : node.color);
        painter.drawRoundedRect(mapped(QRectF(node.position, node.size)), 2, 2);
    }
    painter.setBrush(QColor(153, 173, 247, 16));
    painter.setPen(QPen(UiTheme::current().miniMapViewport, 1));
    painter.drawRoundedRect(mapped(m_view->visibleSceneRect()), 3, 3);
    painter.restore();
}

void CanvasMiniMap::navigateTo(const QPoint &position)
{
    if (m_map.isEmpty()) return;
    const QPointF normalized((position.x() - m_map.left()) / m_map.width(), (position.y() - m_map.top()) / m_map.height());
    m_view->centerOnScenePoint(m_world.topLeft() + QPointF(normalized.x() * m_world.width(), normalized.y() * m_world.height()));
}

void CanvasMiniMap::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) navigateTo(event->pos());
}
void CanvasMiniMap::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) navigateTo(event->pos());
}
