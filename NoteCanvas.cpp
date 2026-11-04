#include "NoteCanvas.h"
#include "UiTheme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>


#include <QTextEdit>
#include <QUuid>
#include <QApplication>

namespace {
QRectF normalized(const QRectF &r)
{
    return QRectF(QPointF(qMin(r.left(), r.right()), qMin(r.top(), r.bottom())),
                  QSizeF(qAbs(r.width()), qAbs(r.height())));
}
QRectF clampElementGeometry(const QRectF &geometry, const QSizeF &bounds)
{
    const QRectF n = normalized(geometry);
    const qreal w = qMin(n.width(), bounds.width());
    const qreal h = qMin(n.height(), bounds.height());
    qreal x = qBound(0.0, n.left(), qMax(0.0, bounds.width() - w));
    qreal y = qBound(0.0, n.top(), qMax(0.0, bounds.height() - h));
    return QRectF(x, y, w, h);
}
QFont elementFont(int pixels)
{
    QFont font = QApplication::font();
    font.setPixelSize(pixels);
    font.setWeight(QFont::DemiBold);
    return font;
}
}

class NoteInlineTextEditor : public QTextEdit
{
public:
    NoteInlineTextEditor(NoteCanvas *canvas, int elementIndex)
        : QTextEdit(canvas), m_canvas(canvas), m_elementIndex(elementIndex)
    {
        setAcceptRichText(false);
        setFrameShape(QFrame::NoFrame);
        setStyleSheet(QStringLiteral("QTextEdit { background: rgba(255,255,255,190); color: #292b36; border: 1px dashed #4a5568; border-radius: 3px; padding: 2px; }"));
    }
    void edit(const QString &text, const NoteElement &element)
    {
        m_original = element;
        setFont(elementFont(element.fontSize));
        setPlainText(text);
        setGeometry(m_canvas->mapToCanvas(element.geometry).toRect().adjusted(-2, -2, 4, 4));
        show();
        setFocus();
        selectAll();
    }
    NoteElement originalElement() const { return m_original; }
    int elementIndex() const { return m_elementIndex; }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) {
            m_canvas->finishInlineEdit(this, false);
            event->accept();
            return;
        }
        QTextEdit::keyPressEvent(event);
    }
    void focusOutEvent(QFocusEvent *event) override
    {
        m_canvas->finishInlineEdit(this, true);
        QTextEdit::focusOutEvent(event);
    }

private:
    NoteCanvas *m_canvas;
    int m_elementIndex;
    NoteElement m_original;

    friend class NoteCanvas;
};
void NoteCanvas::finishInlineEdit(NoteInlineTextEditor *editor, bool apply)
{
    if (m_updatingInline) return;
    m_updatingInline = true;
    NoteElement element = editor->originalElement();
    const int index = editor->elementIndex();
    if (index >= 0 && index < m_node.elements.size()) {
        if (apply) {
            m_node.elements[index].text = editor->toPlainText();
            if (m_node.elements[index].kind == QStringLiteral("text"))
                m_node.elements[index].fontSize = element.fontSize;
        }
    }
    editor->hide();
    editor->deleteLater();
    if (m_inlineEditor == editor) m_inlineEditor = nullptr;
    m_updatingInline = false;
    emit elementsChanged();
    update();
}

QRectF NoteCanvas::mapToCanvas(const QRectF &noteGeometry) const
{
    const QSizeF canvasSize = size();
    const qreal sx = canvasSize.width() / m_node.size.width();
    const qreal sy = canvasSize.height() / m_node.size.height();
    return QRectF(noteGeometry.left() * sx + m_previewOffset.x(), noteGeometry.top() * sy + m_previewOffset.y(),
                  noteGeometry.width() * sx, noteGeometry.height() * sy);
}

QPointF NoteCanvas::mapToNote(const QPointF &canvasPoint) const
{
    const QSizeF canvasSize = size();
    return QPointF((canvasPoint.x() - m_previewOffset.x()) * m_node.size.width() / canvasSize.width(),
                   (canvasPoint.y() - m_previewOffset.y()) * m_node.size.height() / canvasSize.height());
}

int NoteCanvas::elementHitTest(const QPointF &canvasPoint) const
{
    for (int i = m_node.elements.size() - 1; i >= 0; --i) {
        const NoteElement &element = m_node.elements.at(i);
        const QRectF r = mapToCanvas(element.geometry);
        if (element.kind == QStringLiteral("line")) {
            const QLineF line(r.topLeft(), r.bottomRight());
            const qreal distance = QLineF(canvasPoint, line.pointAt(0.5)).length();
            if (QLineF(canvasPoint, line.p1()).length() + QLineF(canvasPoint, line.p2()).length()
                    < line.length() + 10)
                return i;
        } else if (element.kind == QStringLiteral("text")) {
            if (r.adjusted(-2, -2, 6, 6).contains(canvasPoint)) return i;
        } else if (r.adjusted(-4, -4, 4, 4).contains(canvasPoint)) return i;
    }
    return -1;
}

int NoteCanvas::handleHitTest(const QPointF &canvasPoint, int elementIndex) const
{
    if (elementIndex < 0) return 0;
    const QRectF r = mapToCanvas(m_node.elements.at(elementIndex).geometry);
    const qreal radius = 7;
    if (QRectF(r.topLeft() - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)).contains(canvasPoint)) return 1;
    if (QRectF(r.topRight() - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)).contains(canvasPoint)) return 2;
    if (QRectF(r.bottomLeft() - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)).contains(canvasPoint)) return 3;
    if (QRectF(r.bottomRight() - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)).contains(canvasPoint)) return 4;
    return 0;
}

NoteCanvas::NoteCanvas(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    setMinimumSize(520, 420);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setToolTip(QStringLiteral("双击卡片空白处添加文字；双击图元编辑其文字。"));
}

void NoteCanvas::setNode(const BoardNode &node)
{
    m_node = node;
    m_previewOffset = QPointF();
    m_selectedId.clear();
    if (m_inlineEditor) finishInlineEdit(m_inlineEditor, true);
    update();
}

void NoteCanvas::setTool(Tool tool)
{
    if (m_tool == tool) {
        setCursor(tool == Select ? Qt::ArrowCursor : Qt::CrossCursor);
        return;
    }
    m_tool = tool;
    setCursor(tool == Select ? Qt::ArrowCursor : Qt::CrossCursor);
    if (tool != Select) clearSelectionForDraw();
    update();
    emit toolChanged(tool);
}

void NoteCanvas::clearSelectionForDraw() { m_selectedId.clear(); emit selectionChanged(QString()); }

QString NoteCanvas::selectedElementId() const { return m_selectedId; }
NoteElement *NoteCanvas::selectedElement()
{
    for (NoteElement &element : m_node.elements)
        if (element.id == m_selectedId) return &element;
    return nullptr;
}

void NoteCanvas::selectElement(const QString &id)
{
    m_selectedId = id;
    update();
    emit selectionChanged(id);
}

void NoteCanvas::addElement(const QString &kind, const QPointF &notePosition, const QImage &image)
{
    if (m_node.elements.size() >= BoardDocument::elementLimit()) {
        emit elementsChanged();
        return;
    }
    NoteElement element;
    element.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    element.kind = kind;
    element.color = m_nextColor;
    if (kind == QStringLiteral("text")) {
        element.text = QStringLiteral("双击编辑文字");
        element.fontSize = 16;
        element.geometry = QRectF(notePosition.x(), notePosition.y(), 150, 26);
    } else if (kind == QStringLiteral("image")) {
        if (image.isNull()) return;
        element.image = image;
        const qreal ratio = image.height() / qreal(image.width());
        const qreal width = 140;
        element.geometry = QRectF(notePosition.x(), notePosition.y(), width, width * ratio);
    } else {
        element.penWidth = 3;
        element.geometry = kind == QStringLiteral("line")
                ? QRectF(notePosition.x(), notePosition.y(), 90, 50)
                : QRectF(notePosition.x(), notePosition.y(), 120, 70);
    }
    element.geometry = clampElementGeometry(element.geometry, m_node.size);
    m_node.elements.append(element);
    m_selectedId = element.id;
    update();
    emit elementsChanged();
    emit selectionChanged(element.id);
}

void NoteCanvas::deleteSelection()
{
    for (int i = m_node.elements.size() - 1; i >= 0; --i)
        if (m_node.elements.at(i).id == m_selectedId) m_node.elements.removeAt(i);
    m_selectedId.clear();
    update();
    emit elementsChanged();
    emit selectionChanged(QString());
}

void NoteCanvas::bringToFront()
{
    for (int i = 0; i < m_node.elements.size(); ++i) {
        if (m_node.elements.at(i).id == m_selectedId) {
            m_node.elements.append(m_node.elements.takeAt(i));
            break;
        }
    }
    update();
    emit elementsChanged();
}

void NoteCanvas::sendToBack()
{
    for (int i = 0; i < m_node.elements.size(); ++i) {
        if (m_node.elements.at(i).id == m_selectedId) {
            m_node.elements.prepend(m_node.elements.takeAt(i));
            break;
        }
    }
    update();
    emit elementsChanged();
}

bool NoteCanvas::updateSelectedElement(const NoteElement &element)
{
    for (NoteElement &candidate : m_node.elements) {
        if (candidate.id == m_selectedId) { candidate = element; update(); emit elementsChanged(); return true; }
    }
    return false;
}

void NoteCanvas::beginEditingSelectedText()
{
    for (int i = 0; i < m_node.elements.size(); ++i) {
        if (m_node.elements.at(i).id == m_selectedId) { openInlineEditor(i); return; }
    }
}

void NoteCanvas::openInlineEditor(int index)
{
    if (index < 0 || index >= m_node.elements.size()) return;
    if (m_node.elements.at(index).kind != QStringLiteral("text")) return;
    if (m_inlineEditor) finishInlineEdit(m_inlineEditor, true);
    m_selectedId = m_node.elements.at(index).id;
    NoteInlineTextEditor *editor = new NoteInlineTextEditor(this, index);
    editor->edit(m_node.elements.at(index).text, m_node.elements.at(index));
    m_inlineEditor = editor;
}

void NoteCanvas::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    const ThemePalette &theme = UiTheme::current();
    painter.setPen(QPen(theme.panelBorder, 1));
    painter.setBrush(m_node.color);
    painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 10, 10);
    if (m_node.kind == QStringLiteral("image") && !m_node.image.isNull()) {
        QPainterPath clip;
        clip.addRoundedRect(rect().adjusted(1, 1, -1, -1), 10, 10);
        painter.setClipPath(clip);
        const qreal scale = qMax(width() / qreal(m_node.image.width()), height() / qreal(m_node.image.height()));
        const QSizeF scaled(m_node.image.width() * scale, m_node.image.height() * scale);
        painter.drawImage(QRectF(QPointF((width() - scaled.width()) / 2, (height() - scaled.height()) / 2), scaled), m_node.image);
        painter.setClipping(false);
    }

    for (int i = 0; i < m_node.elements.size(); ++i) {
        const NoteElement &element = m_node.elements.at(i);
        const QRectF r = mapToCanvas(element.geometry);
        if (element.kind == QStringLiteral("text")) {
            painter.setFont(elementFont(element.fontSize));
            painter.setPen(element.color);
            painter.drawText(r, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, element.text);
        } else if (element.kind == QStringLiteral("rect")) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(element.color, element.penWidth));
            painter.drawRoundedRect(r, 4, 4);
        } else if (element.kind == QStringLiteral("ellipse")) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(element.color, element.penWidth));
            painter.drawEllipse(r);
        } else if (element.kind == QStringLiteral("line")) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(element.color, element.penWidth, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(r.topLeft(), r.bottomRight());
        } else if (element.kind == QStringLiteral("image")) {
            if (!element.image.isNull()) painter.drawImage(r, element.image);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(theme.cardMuted, 1, Qt::DashLine));
            painter.drawRect(r);
        }
        if (element.id == m_selectedId && !m_inlineEditor) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(theme.selectionBorder, 1.6, Qt::DashLine));
            painter.drawRect(r.adjusted(-4, -4, 4, 4));
            painter.setPen(QPen(theme.selectionBorder, 1.6));
            painter.setBrush(theme.handleFill);
            for (const QPointF &corner : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()})
                painter.drawEllipse(corner, 4, 4);
        }
    }
    if (m_creating) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(theme.linkBorder, 1.5, Qt::DashLine));
        painter.drawRect(normalized(m_createGeometry));
    }
}

void NoteCanvas::mousePressEvent(QMouseEvent *event)
{
    setFocus();
    const QPointF canvasPoint = event->pos();
    const int hit = elementHitTest(canvasPoint);
    if (event->button() == Qt::LeftButton && m_tool != Select) {
        m_creating = true;
        m_createGeometry = QRectF(canvasPoint, QSizeF(0, 0));
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        m_pressPosition = event->pos();
        if (hit >= 0) {
            selectElement(m_node.elements.at(hit).id);
            m_dragElement = hit;
            m_dragOriginalGeometry = m_node.elements.at(hit).geometry;
            m_dragHandle = handleHitTest(canvasPoint, hit);
            m_dragging = true;
        } else {
            selectElement(QString());
            m_dragElement = -1;
            m_dragging = false;
            m_panningPreview = true;
            m_panPressPosition = event->pos();
            m_panOriginalOffset = m_previewOffset;
            setCursor(Qt::ClosedHandCursor);
        }
        event->accept();
    }
}

void NoteCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panningPreview) {
        const QPointF delta = event->pos() - m_panPressPosition;
        const qreal maxX = width() * 0.45;
        const qreal maxY = height() * 0.45;
        m_previewOffset = QPointF(qBound(-maxX, m_panOriginalOffset.x() + delta.x(), maxX),
                                  qBound(-maxY, m_panOriginalOffset.y() + delta.y(), maxY));
        update();
        event->accept();
        return;
    }
    if (m_creating) {
        m_createGeometry.setBottomRight(event->pos());
        update();
        event->accept();
        return;
    }
    if (m_dragging && m_dragElement >= 0) {
        const QPointF deltaNote = mapToNote(event->pos()) - mapToNote(m_pressPosition);
        NoteElement &element = m_node.elements[m_dragElement];
        QRectF geometry = m_dragOriginalGeometry;
        if (m_dragHandle == 0) {
            geometry.translate(deltaNote);
        } else {
            if (m_dragHandle == 1) geometry.setTopLeft(m_dragOriginalGeometry.topLeft() + deltaNote);
            if (m_dragHandle == 2) geometry.setTopRight(m_dragOriginalGeometry.topRight() + deltaNote);
            if (m_dragHandle == 3) geometry.setBottomLeft(m_dragOriginalGeometry.bottomLeft() + deltaNote);
            if (m_dragHandle == 4) geometry.setBottomRight(m_dragOriginalGeometry.bottomRight() + deltaNote);
            if (element.kind != QStringLiteral("line")) geometry = geometry.normalized();
        }
        element.geometry = clampElementGeometry(geometry, m_node.size);
        update();
        event->accept();
        return;
    }
    const int hit = elementHitTest(event->pos());
    if (hit >= 0) {
        const int handle = handleHitTest(event->pos(), hit);
        setCursor(handle ? (handle % 2 ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor)
                         : (m_node.elements.at(hit).kind == QStringLiteral("text") ? Qt::IBeamCursor : Qt::SizeAllCursor));
    } else setCursor(Qt::ArrowCursor);
}

void NoteCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_panningPreview) {
        m_panningPreview = false;
        setCursor(Qt::ArrowCursor);
        event->accept();
        return;
    }
    if (m_creating) {
        m_creating = false;
        QRectF creation = normalized(m_createGeometry);
        const QPointF notePos = mapToNote(creation.topLeft());
        QString kind;
        switch (m_tool) {
        case DrawText: kind = QStringLiteral("text"); break;
        case DrawRect: kind = QStringLiteral("rect"); break;
        case DrawEllipse: kind = QStringLiteral("ellipse"); break;
        case DrawLine: kind = QStringLiteral("line"); break;
        default: break;
        }
        if (kind == QStringLiteral("text") || creation.width() > 6 || creation.height() > 6) {
            addElement(kind, notePos);
            setTool(Select);
        }
        update();
        event->accept();
        return;
    }
    if (m_dragging && m_dragElement >= 0) {
        m_dragging = false;
        emit elementsChanged();
    }
    event->accept();
}

void NoteCanvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    const int hit = elementHitTest(event->pos());
    if (hit >= 0 && m_node.elements.at(hit).kind == QStringLiteral("text")) {
        openInlineEditor(hit);
        event->accept();
        return;
    }
    if (m_tool == Select && hit < 0) {
        addElement(QStringLiteral("text"), mapToNote(event->pos()));
        for (int i = m_node.elements.size() - 1; i >= 0; --i)
            if (m_node.elements.at(i).id == m_selectedId) { openInlineEditor(i); break; }
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void NoteCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        if (m_inlineEditor) { QWidget::keyPressEvent(event); return; }
        deleteSelection();
        event->accept();
        return;
    }
    if (!m_inlineEditor && (event->modifiers() & Qt::ControlModifier)) {
        const qreal step = event->modifiers() & Qt::ShiftModifier ? 10 : 1;
        if (NoteElement *element = selectedElement()) {
            QRectF geometry = element->geometry;
            if (event->key() == Qt::Key_Left) geometry.translate(-step, 0);
            if (event->key() == Qt::Key_Right) geometry.translate(step, 0);
            if (event->key() == Qt::Key_Up) geometry.translate(0, -step);
            if (event->key() == Qt::Key_Down) geometry.translate(0, step);
            if (geometry != element->geometry) {
                element->geometry = clampElementGeometry(geometry, m_node.size);
                update();
                emit elementsChanged();
                event->accept();
                return;
            }
        }
    }
    QWidget::keyPressEvent(event);
}

QSize NoteCanvas::sizeHint() const { return QSize(560, 420); }

QPointF NoteCanvas::mapFromEditorPoint(const QPointF &editorPoint) const { return mapToNote(editorPoint); }
