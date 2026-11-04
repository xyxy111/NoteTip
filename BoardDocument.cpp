#include "BoardDocument.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QStringList>
#include <QUndoCommand>
#include <QUuid>
#include <QtMath>

namespace {
const int MaxNodes = 1000;
const int MaxConnections = 3000;
QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QString normalizedTitle(const QString &title)
{
    return title.trimmed().isEmpty() ? QStringLiteral("未命名白板") : title.trimmed();
}
bool validPosition(const QPointF &p)
{
    return qIsFinite(p.x()) && qIsFinite(p.y()) && qAbs(p.x()) <= 48000 && qAbs(p.y()) <= 48000;
}
bool validSize(const QSizeF &s)
{
    return qIsFinite(s.width()) && qIsFinite(s.height()) && s.width() >= 180 && s.height() >= 180
        && s.width() <= 1600 && s.height() <= 1600;
}
bool validImage(const QImage &image)
{
    return !image.isNull() && image.width() <= 8192 && image.height() <= 8192
        && qint64(image.width()) * image.height() <= 32000000;
}
bool validText(const BoardNode &node)
{
    return node.title.size() <= 200 && node.text.size() <= 20000 && node.tag.size() <= 40;
}
bool fitsImageBudget(const BoardState &state)
{
    qint64 pixels = 0;
    for (const BoardNode &node : state.nodes) {
        pixels += qint64(node.image.width()) * node.image.height();
        if (pixels > 48000000) return false;
    }
    return true;
}
QImage archivalImage(const QImage &image)
{
    return image.width() > 1600 || image.height() > 1600
        ? image.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation) : image;
}
bool sameNode(const BoardNode &a, const BoardNode &b)
{
    return a.id == b.id && a.kind == b.kind && a.title == b.title && a.text == b.text
        && a.tag == b.tag && a.color == b.color && a.position == b.position && a.size == b.size
        && (a.image.cacheKey() == b.image.cacheKey() || a.image == b.image);
}
bool sameState(const BoardState &a, const BoardState &b)
{
    if (a.title != b.title || a.nodes.size() != b.nodes.size()
        || a.connections.size() != b.connections.size()) return false;
    for (int i = 0; i < a.nodes.size(); ++i)
        if (!sameNode(a.nodes.at(i), b.nodes.at(i))) return false;
    for (int i = 0; i < a.connections.size(); ++i) {
        const BoardConnection &x = a.connections.at(i), &y = b.connections.at(i);
        if (x.id != y.id || x.from != y.from || x.to != y.to) return false;
    }
    return true;
}
void cleanConnections(BoardState &state)
{
    QSet<QString> nodes, ids;
    QMap<QString, QSet<QString> > pairs;
    for (const BoardNode &n : state.nodes) nodes.insert(n.id);
    QVector<BoardConnection> kept;
    for (const BoardConnection &c : state.connections) {
        if (c.id.isEmpty() || ids.contains(c.id) || c.from == c.to
            || !nodes.contains(c.from) || !nodes.contains(c.to)) continue;
        const QString a = c.from < c.to ? c.from : c.to;
        const QString b = c.from < c.to ? c.to : c.from;
        if (pairs.value(a).contains(b)) continue;
        ids.insert(c.id); pairs[a].insert(b); kept.append(c);
    }
    state.connections = kept;
}
} // namespace

// Snapshots retain QImage's implicit sharing; no pixel copies are made here.
class BoardStateCommand : public QUndoCommand
{
public:
    BoardStateCommand(BoardDocument *document, const BoardState &before,
                      const BoardState &after, const QString &description)
        : QUndoCommand(description), m_document(document), m_before(before), m_after(after) {}
    void undo() override { m_document->applyState(m_before); }
    void redo() override { m_document->applyState(m_after); }
private:
    BoardDocument *m_document;
    BoardState m_before, m_after;
};

BoardDocument::BoardDocument(QObject *parent) : QObject(parent), m_undo(this)
{
    m_undo.setUndoLimit(120);
    QObject::connect(&m_undo, &QUndoStack::cleanChanged, this,
                     [this](bool) { emit modifiedChanged(isModified()); });
}
const BoardState &BoardDocument::state() const { return m_state; }
const BoardNode *BoardDocument::node(const QString &id) const
{
    for (const BoardNode &n : m_state.nodes) if (n.id == id) return &n;
    return nullptr;
}
QUndoStack *BoardDocument::undoStack() { return &m_undo; }
bool BoardDocument::isModified() const { return m_recovered || !m_undo.isClean(); }
QString BoardDocument::filePath() const { return m_filePath; }
void BoardDocument::applyState(const BoardState &state)
{
    m_state = state;
    emit changed();
}
void BoardDocument::pushState(const BoardState &state, const QString &description)
{
    BoardState next = state;
    next.title = normalizedTitle(next.title);
    cleanConnections(next);
    if (!sameState(m_state, next))
        m_undo.push(new BoardStateCommand(this, m_state, next, description));
}
QString BoardDocument::addNote(const QPointF &position, const QColor &color)
{
    if (!validPosition(position) || !color.isValid() || m_state.nodes.size() >= MaxNodes) return QString();
    BoardNode n;
    n.id = newId(); n.position = position; n.color = color;
    n.title = QStringLiteral("新的想法"); n.tag = QStringLiteral("IDEA");
    BoardState next = m_state; next.nodes.append(n);
    pushState(next, QStringLiteral("添加便签"));
    return n.id;
}
QString BoardDocument::addImage(const QPointF &position, const QImage &image, const QString &title)
{
    if (!validPosition(position) || !validImage(image) || m_state.nodes.size() >= MaxNodes) return QString();
    BoardNode n;
    n.id = newId(); n.kind = QStringLiteral("image"); n.position = position;
    n.title = title.trimmed().isEmpty() ? QStringLiteral("视觉参考") : title.trimmed();
    n.tag = QStringLiteral("REFERENCE"); n.color = QColor(QStringLiteral("#edf0e7"));
    n.size = QSizeF(280, 270); n.image = archivalImage(image);
    if (n.image.isNull()) return QString();
    if (!validText(n)) return QString();
    BoardState next = m_state; next.nodes.append(n);
    if (!fitsImageBudget(next)) return QString();
    pushState(next, QStringLiteral("添加图片"));
    return n.id;
}
void BoardDocument::updateNode(const BoardNode &value)
{
    if (!node(value.id) || !validPosition(value.position) || !validSize(value.size) || !validText(value)
        || !value.color.isValid() || (value.kind != QStringLiteral("note")
        && value.kind != QStringLiteral("image"))) return;
    BoardNode replacement = value;
    if (replacement.elements.size() > elementLimit()) return;
    {
        QSet<QString> elementIds;
        for (const NoteElement &element : replacement.elements) {
            const bool shape = element.kind == QStringLiteral("rect") || element.kind == QStringLiteral("ellipse");
            if (element.kind != QStringLiteral("text") && element.kind != QStringLiteral("line") && !shape
                    && element.kind != QStringLiteral("image"))
                return;
            if (!validElement(element, replacement.size)) return;
            if (elementIds.contains(element.id)) return;
            elementIds.insert(element.id);
        }
    }
    for (NoteElement &element : replacement.elements) {
        if (element.kind == QStringLiteral("image")) {
            if (!validImage(element.image)) return;
            element.image = archivalImage(element.image);
            if (element.image.isNull()) return;
        } else element.image = QImage();
        if (element.kind != QStringLiteral("text")) element.text = QString();
    }
    if (replacement.kind == QStringLiteral("image")) {
        if (!validImage(replacement.image)) return;
        replacement.image = archivalImage(replacement.image);
        if (replacement.image.isNull()) return;
    } else replacement.image = QImage();
    BoardState next = m_state;
    for (BoardNode &n : next.nodes) if (n.id == value.id) { n = replacement; break; }
    if (!fitsImageBudget(next)) return;
    pushState(next, QStringLiteral("编辑卡片"));
}

bool BoardDocument::validElement(const NoteElement &element, const QSizeF &noteSize)
{
    if (element.id.trimmed().isEmpty() || element.text.size() > 2000 || !element.color.isValid()
            || element.penWidth < 1 || element.penWidth > 12 || element.fontSize < 9 || element.fontSize > 72)
        return false;
    const QRectF &r = element.geometry;
    if (!qIsFinite(r.x()) || !qIsFinite(r.y()) || !qIsFinite(r.width()) || !qIsFinite(r.height()))
        return false;
    if (element.kind == QStringLiteral("line"))
        return qAbs(r.x()) <= 2400 && qAbs(r.y()) <= 2400 && qAbs(r.width()) <= 2400 && qAbs(r.height()) <= 2400;
    return r.x() >= -2400 && r.x() <= 2400 && r.y() >= -2400 && r.y() <= 2400
            && r.width() >= 4 && r.width() <= qMax(2400.0, noteSize.width() * 2)
            && r.height() >= 4 && r.height() <= qMax(2400.0, noteSize.height() * 2);
}

int BoardDocument::elementLimit() { return 120; }
void BoardDocument::moveNodes(const QMap<QString, QPointF> &positions)
{
    BoardState next = m_state;
    bool moved = false;
    for (BoardNode &n : next.nodes) {
        const auto it = positions.constFind(n.id);
        if (it != positions.constEnd() && validPosition(it.value()) && n.position != it.value()) {
            n.position = it.value(); moved = true;
        }
    }
    if (moved) pushState(next, QStringLiteral("移动卡片"));
}
void BoardDocument::removeItems(const QStringList &nodeIds, const QStringList &connectionIds)
{
    QSet<QString> nodes, edges;
    for (const QString &id : nodeIds) nodes.insert(id);
    for (const QString &id : connectionIds) edges.insert(id);
    BoardState next = m_state;
    for (int i = next.nodes.size() - 1; i >= 0; --i)
        if (nodes.contains(next.nodes.at(i).id)) next.nodes.removeAt(i);
    for (int i = next.connections.size() - 1; i >= 0; --i)
        if (edges.contains(next.connections.at(i).id)) next.connections.removeAt(i);
    pushState(next, QStringLiteral("删除所选内容"));
}
QStringList BoardDocument::duplicateNodes(const QStringList &ids)
{
    BoardState next = m_state;
    QMap<QString, QString> copies;
    QStringList result;
    for (const QString &id : ids) {
        const BoardNode *original = node(id);
        if (!original || copies.contains(id)) continue;
        if (next.nodes.size() >= MaxNodes) return QStringList();
        BoardNode copy = *original;
        copy.id = newId(); copy.position += QPointF(32, 32);
        if (!validPosition(copy.position)) return QStringList();
        copies.insert(id, copy.id); result.append(copy.id); next.nodes.append(copy);
    }
    if (result.isEmpty()) return result;
    for (const BoardConnection &original : m_state.connections) {
        if (!copies.contains(original.from) || !copies.contains(original.to)) continue;
        if (next.connections.size() >= MaxConnections) return QStringList();
        BoardConnection copy;
        copy.id = newId(); copy.from = copies.value(original.from); copy.to = copies.value(original.to);
        next.connections.append(copy);
    }
    if (!fitsImageBudget(next)) return QStringList();
    pushState(next, QStringLiteral("复制卡片"));
    return result;
}
bool BoardDocument::connectNodes(const QString &from, const QString &to)
{
    if (from == to || !node(from) || !node(to) || m_state.connections.size() >= MaxConnections) return false;
    for (const BoardConnection &c : m_state.connections)
        if ((c.from == from && c.to == to) || (c.from == to && c.to == from)) return false;
    BoardConnection c; c.id = newId(); c.from = from; c.to = to;
    BoardState next = m_state; next.connections.append(c);
    pushState(next, QStringLiteral("连接卡片"));
    return true;
}
void BoardDocument::setTitle(const QString &title)
{
    if (title.size() > 200) return;
    BoardState next = m_state; next.title = normalizedTitle(title);
    pushState(next, QStringLiteral("重命名白板"));
}
void BoardDocument::newBoard(bool withExample)
{
    const bool notifyRecovered = m_recovered && m_undo.isClean();
    const bool hadPath = !m_filePath.isEmpty();
    m_state = withExample ? exampleState() : BoardState();
    m_recovered = false; m_filePath.clear(); m_undo.clear(); m_undo.setClean();
    if (notifyRecovered) emit modifiedChanged(false);
    if (hadPath) emit filePathChanged(m_filePath);
    emit changed();
    emit boardReplaced();
}
BoardState BoardDocument::exampleState()
{
    BoardState board;
    board.title = QStringLiteral("给灵感，一个自由生长的地方");
    const auto note = [&board](const QPointF &p, const char *color, const QString &title,
                               const QString &text, const QString &tag) {
        BoardNode n; n.id = newId(); n.position = p; n.color = QColor(QString::fromLatin1(color));
        n.title = title; n.text = text; n.tag = tag; board.nodes.append(n);
    };
    note(QPointF(24, 24), "#f5df9b", QStringLiteral("先放下一个小小的念头"),
         QStringLiteral("不急着找到答案。\n把今天最想探索的事，写在这里。"), QStringLiteral("START HERE"));
    note(QPointF(24, 314), "#d9e6d2", QStringLiteral("让不同的想法相遇"),
         QStringLiteral("一段文字、一抹颜色、一张照片。\n意外的连接，往往是新的起点。"), QStringLiteral("IDEA"));
    note(QPointF(716, 24), "#e8d9eb", QStringLiteral("收集让你心动的细节"),
         QStringLiteral("山峦的轮廓，傍晚的光。\n给作品留一点呼吸的空间。"), QStringLiteral("MOOD"));
    note(QPointF(716, 314), "#dbe6f2", QStringLiteral("下一步，只做一件小事"),
         QStringLiteral("挑一个最有感觉的方向。\n画个草图，让灵感开始生长。"), QStringLiteral("NEXT"));

    QImage landscape(840, 440, QImage::Format_ARGB32_Premultiplied);
    if (!landscape.isNull()) {
        landscape.fill(QColor(QStringLiteral("#eee9dc")));
        QPainter painter(&landscape); painter.setRenderHint(QPainter::Antialiasing);
        QLinearGradient sky(0, 0, 0, 440);
        sky.setColorAt(0, QColor("#cbdad8")); sky.setColorAt(1, QColor("#f4e5ca"));
        painter.fillRect(landscape.rect(), sky); painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#fff1cf")); painter.drawEllipse(QPointF(620, 94), 37, 37);
        const auto ridge = [&painter](const QColor &color, const QVector<QPointF> &points) {
            QPainterPath path; path.moveTo(0, 440);
            for (const QPointF &point : points) path.lineTo(point);
            path.lineTo(840, 440); path.closeSubpath(); painter.fillPath(path, color);
        };
        ridge(QColor("#a5b9b4"), {QPointF(0, 255), QPointF(132, 118), QPointF(252, 235),
              QPointF(425, 87), QPointF(555, 232), QPointF(720, 142), QPointF(840, 236)});
        ridge(QColor("#738f88"), {QPointF(0, 315), QPointF(158, 225), QPointF(293, 298),
              QPointF(463, 169), QPointF(620, 299), QPointF(775, 223), QPointF(840, 267)});
        ridge(QColor("#426b62"), {QPointF(0, 348), QPointF(171, 303), QPointF(319, 366),
              QPointF(492, 275), QPointF(662, 341), QPointF(840, 309)});
        QPainterPath water; water.moveTo(430, 344); water.cubicTo(385, 377, 537, 390, 360, 440);
        water.lineTo(547, 440); water.cubicTo(591, 392, 433, 373, 451, 344); water.closeSubpath();
        painter.fillPath(water, QColor("#b9d2c6")); painter.end();
    }

    // 便签内直接嵌套多种图元：多张图片 + 形状 + 文字，展示嵌套画布能力。
    {
        BoardNode &creative = board.nodes[1];
        NoteElement remark;
        remark.id = newId(); remark.kind = QStringLiteral("text");
        remark.text = QStringLiteral("草图区 ↓");
        remark.geometry = QRectF(18, 158, 96, 24);
        remark.color = QColor(QStringLiteral("#3f4a5f")); remark.fontSize = 13;
        creative.elements.append(remark);
        NoteElement hint;
        hint.id = newId(); hint.kind = QStringLiteral("ellipse");
        hint.geometry = QRectF(34, 96, 74, 34);
        hint.color = QColor(QStringLiteral("#a8654f")); hint.penWidth = 2;
        creative.elements.append(hint);
        NoteElement box;
        box.id = newId(); box.kind = QStringLiteral("rect");
        box.geometry = QRectF(22, 186, 216, 118);
        box.color = QColor(QStringLiteral("#5c7d6a")); box.penWidth = 2;
        creative.elements.append(box);
        if (!landscape.isNull()) {
            NoteElement smallA;
            smallA.id = newId(); smallA.kind = QStringLiteral("image");
            smallA.geometry = QRectF(34, 198, 92, 64);
            smallA.image = landscape.scaled(92, 64, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            creative.elements.append(smallA);
            NoteElement smallB;
            smallB.id = newId(); smallB.kind = QStringLiteral("image");
            smallB.geometry = QRectF(132, 198, 92, 64);
            smallB.image = landscape.mirrored(true, false).scaled(92, 64, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            creative.elements.append(smallB);
            NoteElement underline;
            underline.id = newId(); underline.kind = QStringLiteral("line");
            underline.geometry = QRectF(112, 264, 110, 26);
            underline.color = QColor(QStringLiteral("#8d6b3f")); underline.penWidth = 3;
            creative.elements.append(underline);
        }
    }

    BoardNode reference;
    reference.id = newId(); reference.kind = QStringLiteral("image"); reference.image = landscape;
    reference.position = QPointF(358, 143); reference.size = QSizeF(280, 270);
    reference.color = QColor(QStringLiteral("#edf0e7")); reference.title = QStringLiteral("山野之间，留一点空白");
    reference.text = QStringLiteral("雾青 · 松绿 · 温暖的光"); reference.tag = QStringLiteral("REFERENCE");
    if (!landscape.isNull()) {
        board.nodes.append(reference);
        BoardConnection first; first.id = newId(); first.from = board.nodes.at(0).id; first.to = reference.id;
        BoardConnection second; second.id = newId(); second.from = reference.id; second.to = board.nodes.at(3).id;
        board.connections.append(first); board.connections.append(second);
    }
    return board;
}

