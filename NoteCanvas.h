#ifndef NOTECANVAS_H
#define NOTECANVAS_H

#include "BoardDocument.h"

#include <QWidget>

class NoteCanvas : public QWidget
{
    Q_OBJECT
public:
    enum Tool { Select, DrawText, DrawRect, DrawEllipse, DrawLine };
    explicit NoteCanvas(QWidget *parent = nullptr);

    void setNode(const BoardNode &node);
    BoardNode node() const { return m_node; }
    void setTool(Tool tool);
    Tool tool() const { return m_tool; }
    QString selectedElementId() const;
    void selectElement(const QString &id);
    void deleteSelection();
    void bringToFront();
    void sendToBack();
    bool updateSelectedElement(const NoteElement &element);
    void addElement(const QString &kind, const QPointF &position, const QImage &image = QImage());
    int elementCount() const { return m_node.elements.size(); }
    QColor nextColor() const;
    void setNextColor(const QColor &color) { m_nextColor = color; }
    void beginEditingSelectedText();
    void addImageAt(const QPointF &position, const QImage &image);
    void clearTempSelection();
    QPointF mapFromEditorPoint(const QPointF &editorPoint) const;

signals:
    void selectionChanged(const QString &elementId);
    void elementsChanged();
    void editElementRequested(const QString &elementId);
    void toolChanged(NoteCanvas::Tool tool);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    QSize sizeHint() const override;

    NoteCanvas::Tool currentTool() const { return m_tool; }
private:
    struct ElementIndex { int index = -1; };
    int elementHitTest(const QPointF &canvasPoint) const;
    int handleHitTest(const QPointF &canvasPoint, int elementIndex) const;
    NoteElement *selectedElement();
    QRectF mapToCanvas(const QRectF &noteGeometry) const;
    QPointF mapToNote(const QPointF &canvasPoint) const;
    QRectF mapToNoteRect(const QRectF &canvasRect) const;
    QRectF canvasRectFor(const NoteElement &element) const;
    void clearSelectionForDraw();
    void openInlineEditor(int index);
    void finishInlineEdit(class NoteInlineTextEditor *editor, bool apply);

    BoardNode m_node;
    QString m_selectedId;
    Tool m_tool = Select;
    QPoint m_pressPosition;
    QRectF m_dragOriginalGeometry;
    QRectF m_createGeometry;
    QString m_createKind;
    int m_dragElement = -1;
    int m_dragHandle = 0;
    bool m_dragging = false;
    bool m_panningPreview = false;
    QPointF m_previewOffset;
    QPoint m_panPressPosition;
    QPointF m_panOriginalOffset;
    bool m_creating = false;
    bool m_updatingInline = false;
    QColor m_nextColor = QColor("#4a5568");
    class NoteInlineTextEditor *m_inlineEditor = nullptr;
    friend class NoteInlineTextEditor;
};

#endif
