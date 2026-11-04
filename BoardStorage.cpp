#include "BoardDocument.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSet>
#include <QtMath>

// AAA
namespace {
const qint64 MaxFileBytes = 50 * 1024 * 1024;
bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}
bool boundedString(const QJsonObject &object, const QString &key, int maximum)
{
    return object.value(key).isString() && object.value(key).toString().size() <= maximum;
}
}

bool BoardDocument::save(const QString &path, QString *error)
{
    if (!writeState(path, toJson(), error)) return false;
    m_filePath = QFileInfo(path).absoluteFilePath();
    m_recovered = false;
    m_undo.setClean();
    emit filePathChanged(m_filePath);
    emit modifiedChanged(false);
    return true;
}

bool BoardDocument::load(const QString &path, QString *error)
{
    BoardState loaded;
    if (!readState(path, &loaded, error)) return false;
    m_state = loaded;
    m_recovered = false;
    m_filePath = QFileInfo(path).absoluteFilePath();
    m_undo.clear();
    m_undo.setClean();
    emit changed();
    emit boardReplaced();
    emit filePathChanged(m_filePath);
    emit modifiedChanged(false);
    return true;
}

bool BoardDocument::writeRecovery(const QString &path, QString *error) const
{
    return writeState(path, toJson(), error);
}

bool BoardDocument::restoreRecovery(const QString &path, QString *error)
{
    BoardState loaded;
    if (!readState(path, &loaded, error)) return false;
    m_state = loaded;
    m_recovered = true;
    m_filePath.clear();
    m_undo.clear();
    emit changed();
    emit boardReplaced();
    emit filePathChanged(m_filePath);
    emit modifiedChanged(true);
    return true;
}

QByteArray BoardDocument::toJson() const
{
    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("mindcanvas"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("title"), m_state.title);
    QJsonArray nodes;
    qint64 totalImageBytes = 0;
    for (const BoardNode &node : m_state.nodes) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), node.id);
        object.insert(QStringLiteral("kind"), node.kind);
        object.insert(QStringLiteral("title"), node.title);
        object.insert(QStringLiteral("text"), node.text);
        object.insert(QStringLiteral("tag"), node.tag);
        object.insert(QStringLiteral("color"), node.color.name(QColor::HexArgb));
        object.insert(QStringLiteral("x"), node.position.x());
        object.insert(QStringLiteral("y"), node.position.y());
        object.insert(QStringLiteral("width"), node.size.width());
        object.insert(QStringLiteral("height"), node.size.height());
        if (node.kind == QStringLiteral("image")) {
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            if (!node.image.save(&buffer, "PNG")) return QByteArray();
            totalImageBytes += bytes.size();
            if (totalImageBytes * 4 / 3 > MaxFileBytes) return QByteArray();
            object.insert(QStringLiteral("image"), QString::fromLatin1(bytes.toBase64()));
        }
        if (!node.elements.isEmpty()) {
            QJsonArray elements;
            for (const NoteElement &element : node.elements) {
                QJsonObject e;
                e.insert(QStringLiteral("id"), element.id);
                e.insert(QStringLiteral("kind"), element.kind);
                if (element.kind == QStringLiteral("text")) {
                    e.insert(QStringLiteral("text"), element.text);
                    e.insert(QStringLiteral("fontSize"), element.fontSize);
                }
                e.insert(QStringLiteral("x"), element.geometry.x());
                e.insert(QStringLiteral("y"), element.geometry.y());
                e.insert(QStringLiteral("w"), element.geometry.width());
                e.insert(QStringLiteral("h"), element.geometry.height());
                e.insert(QStringLiteral("color"), element.color.name(QColor::HexRgb));
                e.insert(QStringLiteral("pen"), element.penWidth);
                if (element.kind == QStringLiteral("image")) {
                    QByteArray bytes;
                    QBuffer buffer(&bytes);
                    buffer.open(QIODevice::WriteOnly);
                    if (!element.image.save(&buffer, "PNG")) return QByteArray();
                    totalImageBytes += bytes.size();
                    if (totalImageBytes * 4 / 3 > MaxFileBytes) return QByteArray();
                    e.insert(QStringLiteral("image"), QString::fromLatin1(bytes.toBase64()));
                }
                elements.append(e);
            }
            object.insert(QStringLiteral("elements"), elements);
        }
        nodes.append(object);
    }
    QJsonArray connections;
    for (const BoardConnection &connection : m_state.connections) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), connection.id);
        object.insert(QStringLiteral("from"), connection.from);
        object.insert(QStringLiteral("to"), connection.to);
        connections.append(object);
    }
    root.insert(QStringLiteral("nodes"), nodes);
    root.insert(QStringLiteral("connections"), connections);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

bool BoardDocument::parseJson(const QByteArray &json, BoardState *state, QString *error)
{
    if (error) error->clear();
    if (!state) return fail(error, QStringLiteral("缺少用于读取的白板对象。"));
    if (json.isEmpty() || json.size() > MaxFileBytes)
        return fail(error, QStringLiteral("白板文件为空或超过 50 MB。"));
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return fail(error, QStringLiteral("白板文件不是有效的 JSON：%1").arg(parseError.errorString()));
    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("mindcanvas") ||
            !root.value(QStringLiteral("version")).isDouble() || root.value(QStringLiteral("version")).toDouble() != 1)
        return fail(error, QStringLiteral("这不是支持的 MindCanvas 白板文件（版本 1）。"));
    if (!boundedString(root, QStringLiteral("title"), 200) ||
            !root.value(QStringLiteral("nodes")).isArray() || !root.value(QStringLiteral("connections")).isArray())
        return fail(error, QStringLiteral("白板标题或内容结构不完整。"));
    const QJsonArray nodeArray = root.value(QStringLiteral("nodes")).toArray();
    const QJsonArray connectionArray = root.value(QStringLiteral("connections")).toArray();
    if (nodeArray.size() > 1000 || connectionArray.size() > 3000)
        return fail(error, QStringLiteral("白板超过 1000 张卡片或 3000 条连接的限制。"));
    BoardState loaded;
    loaded.title = root.value(QStringLiteral("title")).toString().trimmed();
    if (loaded.title.isEmpty()) loaded.title = QStringLiteral("未命名白板");
    QSet<QString> ids;
    qint64 totalPixels = 0;
    for (const QJsonValue &value : nodeArray) {
        if (!value.isObject()) return fail(error, QStringLiteral("卡片格式不正确。"));
        const QJsonObject object = value.toObject();
        if (!boundedString(object, QStringLiteral("id"), 100) ||
                !boundedString(object, QStringLiteral("title"), 200) ||
                !boundedString(object, QStringLiteral("text"), 20000) ||
                !boundedString(object, QStringLiteral("tag"), 40) ||
                !boundedString(object, QStringLiteral("color"), 9))
            return fail(error, QStringLiteral("卡片字段缺失或文字过长。"));
        BoardNode node;
        node.id = object.value(QStringLiteral("id")).toString();
        node.kind = object.value(QStringLiteral("kind")).toString();
        node.title = object.value(QStringLiteral("title")).toString();
        node.text = object.value(QStringLiteral("text")).toString();
        node.tag = object.value(QStringLiteral("tag")).toString();
        node.color = QColor(object.value(QStringLiteral("color")).toString());
        if (node.id.trimmed().isEmpty() || ids.contains(node.id) || !node.color.isValid() ||
                (node.kind != QStringLiteral("note") && node.kind != QStringLiteral("image")))
            return fail(error, QStringLiteral("卡片标识、类型或颜色无效。"));
        const QStringList numberKeys = {QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("width"), QStringLiteral("height")};
        for (const QString &key : numberKeys)
            if (!object.value(key).isDouble()) return fail(error, QStringLiteral("卡片位置或尺寸不是数值。"));
        node.position = QPointF(object.value(QStringLiteral("x")).toDouble(), object.value(QStringLiteral("y")).toDouble());
        node.size = QSizeF(object.value(QStringLiteral("width")).toDouble(), object.value(QStringLiteral("height")).toDouble());
        if (!qIsFinite(node.position.x()) || !qIsFinite(node.position.y()) || qAbs(node.position.x()) > 48000 ||
                qAbs(node.position.y()) > 48000 || node.size.width() < 180 || node.size.height() < 180 ||
                node.size.width() > 1600 || node.size.height() > 1600)
            return fail(error, QStringLiteral("卡片位置或尺寸超出有效范围。"));
        if (node.kind == QStringLiteral("image")) {
            if (!object.value(QStringLiteral("image")).isString()) return fail(error, QStringLiteral("图片卡片缺少图片数据。"));
            const QByteArray encoded = object.value(QStringLiteral("image")).toString().toLatin1();
            if (encoded.isEmpty() || encoded.size() > 16 * 1024 * 1024)
                return fail(error, QStringLiteral("图片数据为空或图片过大。"));
            const QByteArray bytes = QByteArray::fromBase64(encoded);
            if (bytes.toBase64() != encoded) return fail(error, QStringLiteral("图片编码无效。"));
            QBuffer buffer;
            buffer.setData(bytes);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer);
            const QByteArray format = reader.format().toLower();
            const QSize imageSize = reader.size();
            if ((format != "png" && format != "jpeg" && format != "jpg") || !imageSize.isValid() ||
                    imageSize.width() > 8192 || imageSize.height() > 8192 || qint64(imageSize.width()) * imageSize.height() > 32000000)
                return fail(error, QStringLiteral("嵌入的图片格式或分辨率不受支持。"));
            if (imageSize.width() > 1600 || imageSize.height() > 1600)
                reader.setScaledSize(imageSize.scaled(1600, 1600, Qt::KeepAspectRatio));
            node.image = reader.read();
            if (node.image.isNull()) return fail(error, QStringLiteral("图片数据损坏：%1").arg(reader.errorString()));
            totalPixels += qint64(node.image.width()) * node.image.height();
            if (totalPixels > 48000000) return fail(error, QStringLiteral("白板中的图片总像素过多，请拆分白板。"));
        }
        if (object.contains(QStringLiteral("elements"))) {
            if (!object.value(QStringLiteral("elements")).isArray())
                return fail(error, QStringLiteral("卡片内图元格式不正确。"));
            const QJsonArray elementArray = object.value(QStringLiteral("elements")).toArray();
            if (elementArray.size() > BoardDocument::elementLimit())
                return fail(error, QStringLiteral("一张便签最多包含 %1 个图元。").arg(BoardDocument::elementLimit()));
            QSet<QString> elementIds;
            for (const QJsonValue &elementValue : elementArray) {
                if (!elementValue.isObject()) return fail(error, QStringLiteral("卡片内图元格式不正确。"));
                const QJsonObject e = elementValue.toObject();
                if (!boundedString(e, QStringLiteral("id"), 100) || !boundedString(e, QStringLiteral("kind"), 10) ||
                        (e.contains(QStringLiteral("text")) && !boundedString(e, QStringLiteral("text"), 2000)))
                    return fail(error, QStringLiteral("卡片内图元字段缺失或文字过长。"));
                NoteElement element;
                element.id = e.value(QStringLiteral("id")).toString();
                element.kind = e.value(QStringLiteral("kind")).toString();
                element.text = e.value(QStringLiteral("text")).toString();
                element.color = QColor(e.value(QStringLiteral("color")).toString());
                if (element.id.trimmed().isEmpty() || elementIds.contains(element.id) || !element.color.isValid())
                    return fail(error, QStringLiteral("卡片内图元标识或颜色无效。"));
                const QStringList elementNumbers = {QStringLiteral("x"), QStringLiteral("y"),
                                                    QStringLiteral("w"), QStringLiteral("h")};
                for (const QString &key : elementNumbers)
                    if (!e.value(key).isDouble()) return fail(error, QStringLiteral("卡片内图元位置或尺寸不是数值。"));
                element.geometry = QRectF(e.value(QStringLiteral("x")).toDouble(), e.value(QStringLiteral("y")).toDouble(),
                                          e.value(QStringLiteral("w")).toDouble(), e.value(QStringLiteral("h")).toDouble());
                element.penWidth = e.contains(QStringLiteral("pen")) ? e.value(QStringLiteral("pen")).toDouble() : 2.0;
                element.fontSize = e.contains(QStringLiteral("fontSize")) ? e.value(QStringLiteral("fontSize")).toInt() : 16;
                const bool shape = element.kind == QStringLiteral("rect") || element.kind == QStringLiteral("ellipse");
                if (element.kind != QStringLiteral("text") && element.kind != QStringLiteral("line") && !shape
                        && element.kind != QStringLiteral("image"))
                    return fail(error, QStringLiteral("卡片内图元类型不受支持。"));
                if (!BoardDocument::validElement(element, node.size))
                    return fail(error, QStringLiteral("卡片内图元位置、尺寸或样式超出有效范围。"));
                if (element.kind == QStringLiteral("image")) {
                    if (!e.value(QStringLiteral("image")).isString()) return fail(error, QStringLiteral("图元缺少图片数据。"));
                    const QByteArray encoded = e.value(QStringLiteral("image")).toString().toLatin1();
                    if (encoded.isEmpty() || encoded.size() > 16 * 1024 * 1024)
                        return fail(error, QStringLiteral("图元图片数据为空或过大。"));
                    const QByteArray bytes = QByteArray::fromBase64(encoded);
                    if (bytes.toBase64() != encoded) return fail(error, QStringLiteral("图元图片编码无效。"));
                    QBuffer buffer;
                    buffer.setData(bytes);
                    buffer.open(QIODevice::ReadOnly);
                    QImageReader reader(&buffer);
                    const QByteArray format = reader.format().toLower();
                    const QSize imageSize = reader.size();
                    if ((format != "png" && format != "jpeg" && format != "jpg") || !imageSize.isValid() ||
                            imageSize.width() > 8192 || imageSize.height() > 8192
                            || qint64(imageSize.width()) * imageSize.height() > 32000000)
                        return fail(error, QStringLiteral("图元图片格式或分辨率不受支持。"));
                    if (imageSize.width() > 1600 || imageSize.height() > 1600)
                        reader.setScaledSize(imageSize.scaled(1600, 1600, Qt::KeepAspectRatio));
                    element.image = reader.read();
                    if (element.image.isNull()) return fail(error, QStringLiteral("图元图片数据损坏：%1").arg(reader.errorString()));
                    totalPixels += qint64(element.image.width()) * element.image.height();
                    if (totalPixels > 48000000) return fail(error, QStringLiteral("白板中的图片总像素过多，请拆分白板。"));
                }
                elementIds.insert(element.id);
                node.elements.append(element);
            }
        }
        ids.insert(node.id);
        loaded.nodes.append(node);
    }
    const QSet<QString> nodeIds = ids;
    QMap<QString, QSet<QString> > pairs;
    for (const QJsonValue &value : connectionArray) {
        if (!value.isObject()) return fail(error, QStringLiteral("连接格式不正确。"));
        const QJsonObject object = value.toObject();
        if (!boundedString(object, QStringLiteral("id"), 100) || !boundedString(object, QStringLiteral("from"), 100) ||
                !boundedString(object, QStringLiteral("to"), 100)) return fail(error, QStringLiteral("连接字段不完整。"));
        BoardConnection connection;
        connection.id = object.value(QStringLiteral("id")).toString();
        connection.from = object.value(QStringLiteral("from")).toString();
        connection.to = object.value(QStringLiteral("to")).toString();
        if (connection.id.trimmed().isEmpty() || ids.contains(connection.id) || connection.from == connection.to ||
                !nodeIds.contains(connection.from) || !nodeIds.contains(connection.to))
            return fail(error, QStringLiteral("连接引用了不存在的卡片，或连接标识重复。"));
        const QString first = qMin(connection.from, connection.to);
        const QString second = qMax(connection.from, connection.to);
        if (pairs.value(first).contains(second)) return fail(error, QStringLiteral("白板中存在重复连接。"));
        pairs[first].insert(second);
        ids.insert(connection.id);
        loaded.connections.append(connection);
    }
    *state = loaded;
    return true;
}

bool BoardDocument::readState(const QString &path, BoardState *state, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return fail(error, QStringLiteral("无法打开白板：%1").arg(file.errorString()));
    if (file.size() > MaxFileBytes) return fail(error, QStringLiteral("白板文件超过 50 MB。"));
    const QByteArray bytes = file.read(MaxFileBytes + 1);
    if (file.error() != QFile::NoError) return fail(error, QStringLiteral("读取白板失败：%1").arg(file.errorString()));
    return parseJson(bytes, state, error);
}

bool BoardDocument::writeState(const QString &path, const QByteArray &json, QString *error)
{
    if (error) error->clear();
    if (json.isEmpty() || json.size() > MaxFileBytes)
        return fail(error, QStringLiteral("白板无法序列化，或已超过 50 MB 保存限制。"));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return fail(error, QStringLiteral("无法保存白板：%1").arg(file.errorString()));
    if (file.write(json) != json.size()) return fail(error, QStringLiteral("白板写入失败：%1").arg(file.errorString()));
    if (!file.commit()) return fail(error, QStringLiteral("无法完成原子保存：%1").arg(file.errorString()));
    return true;
}
