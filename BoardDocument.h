#ifndef BOARDDOCUMENT_H
#define BOARDDOCUMENT_H

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QMap>
#include <QObject>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QUndoStack>
#include <QVector>

struct NoteElement
{
    QString id;
    QString kind = QStringLiteral("text");  // text | rect | ellipse | line | image
    QString text;
    QRectF geometry = QRectF(20, 20, 120, 40);
    QColor color = QColor("#4a5568");
    qreal penWidth = 2.0;
    int fontSize = 16;
    QImage image;
};

struct BoardNode
{
    QString id;
    QString kind = QStringLiteral("note");
    QString title;
    QString text;
    QString tag;
    QColor color = QColor(QStringLiteral("#f5df9b"));
    QPointF position;
    QSizeF size = QSizeF(260, 220);
    QImage image;
    QVector<NoteElement> elements;
};

struct BoardConnection
{
    QString id;
    QString from;
    QString to;
};

struct BoardState
{
    QString title = QStringLiteral("未命名白板");
    QVector<BoardNode> nodes;
    QVector<BoardConnection> connections;
};

class BoardDocument : public QObject
{
    Q_OBJECT
public:
    explicit BoardDocument(QObject *parent = nullptr);

    const BoardState &state() const;
    const BoardNode *node(const QString &id) const;
    QUndoStack *undoStack();
    bool isModified() const;
    QString filePath() const;

    QString addNote(const QPointF &position, const QColor &color = QColor("#f5df9b"));
    QString addImage(const QPointF &position, const QImage &image, const QString &title);
    void updateNode(const BoardNode &node);
    static bool validElement(const NoteElement &element, const QSizeF &noteSize);
    static int elementLimit();
    void moveNodes(const QMap<QString, QPointF> &positions);
    void removeItems(const QStringList &nodeIds, const QStringList &connectionIds);
    QStringList duplicateNodes(const QStringList &ids);
    bool connectNodes(const QString &from, const QString &to);
    void setTitle(const QString &title);

    void newBoard(bool withExample = false);
    bool save(const QString &path, QString *error = nullptr);
    bool load(const QString &path, QString *error = nullptr);
    bool writeRecovery(const QString &path, QString *error = nullptr) const;
    bool restoreRecovery(const QString &path, QString *error = nullptr);
    QByteArray toJson() const;
    static bool parseJson(const QByteArray &json, BoardState *state, QString *error = nullptr);
    static BoardState exampleState();

signals:
    void changed();
    void modifiedChanged(bool modified);
    void filePathChanged(const QString &path);
    void boardReplaced();

private:
    friend class BoardStateCommand;
    void applyState(const BoardState &state);
    void pushState(const BoardState &state, const QString &description);
    static bool readState(const QString &path, BoardState *state, QString *error);
    static bool writeState(const QString &path, const QByteArray &json, QString *error);

    BoardState m_state;
    QUndoStack m_undo;
    QString m_filePath;
    bool m_recovered = false;
};

#endif
