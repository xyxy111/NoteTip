#ifndef CANVASVIEW_H
#define CANVASVIEW_H

#include "BoardDocument.h"

#include <QGraphicsView>
#include <QMap>
#include <QSet>

class CanvasNodeItem;
class CanvasConnectionItem;
class QGraphicsPathItem;

class CanvasView : public QGraphicsView
{
    Q_OBJECT
public:
    enum Tool { SelectTool, HandTool, ConnectTool };
    explicit CanvasView(BoardDocument *document, QWidget *parent = nullptr);
    ~CanvasView() override;

    BoardDocument *document() const;
    Tool tool() const;
    void setTool(Tool tool);
    qreal zoomFactor() const;
    QPointF viewportCenter() const;
    QRectF contentRect() const;
    QRectF visibleSceneRect() const;
    QStringList selectedNodeIds() const;
    QStringList selectedConnectionIds() const;
    QPoint viewportPositionForNode(const QString &id) const;
    void selectNodes(const QStringList &ids);
    void focusNode(const QString &id);
    void setSearchQuery(const QString &query);
    QStringList searchResults() const;
    void deleteSelection();
    void duplicateSelection();
    QImage renderBoard(QString *error = nullptr);
    void applyTheme();

public slots:
    void zoomIn();
    void zoomOut();
    void resetZoom();
    void fitContent();
    void selectAllNodes();
    void centerOnScenePoint(const QPointF &point);

signals:
    void zoomChanged(qreal zoom);
    void viewportChanged();
    void selectionInfoChanged();
    void editNodeRequested(const QString &id);
    void createNoteRequested(const QPointF &position);
    void importImagesRequested(const QStringList &paths, const QPointF &position);
    void toolChanged(CanvasView::Tool tool);
    void hintRequested(const QString &message);
    void searchResultsChanged(int count);

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void scrollContentsBy(int dx, int dy) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    void syncDocument();
    void refreshConnections();
    void setZoom(qreal zoom, const QPoint &anchor);
    void cancelConnection();
    void updateCursor();
    void updateSearch();
    CanvasNodeItem *nodeAt(const QPoint &position) const;

    BoardDocument *m_document;
    QMap<QString, CanvasNodeItem *> m_nodes;
    QMap<QString, CanvasConnectionItem *> m_connections;
    QGraphicsPathItem *m_connectionPreview = nullptr;
    Tool m_tool = SelectTool;
    bool m_panning = false;
    bool m_spacePressed = false;
    bool m_syncing = false;
    QPoint m_lastPanPosition;
    QPoint m_pressPosition;
    QMap<QString, QPointF> m_dragPositions;
    QString m_connectionSource;
    QString m_searchQuery;
    QStringList m_searchResults;
};

class CanvasMiniMap : public QWidget
{
    Q_OBJECT
public:
    explicit CanvasMiniMap(CanvasView *view, QWidget *parent = nullptr);
protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
private:
    void navigateTo(const QPoint &position);
    CanvasView *m_view;
    QRectF m_world;
    QRectF m_map;
};

#endif
