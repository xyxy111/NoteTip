#include "BoardDocument.h"
#include "CanvasView.h"
#include "MainWindow.h"
#include "NodeEditor.h"
#include "UiTheme.h"
#include "NoteStudio.h"
#include "NoteCanvas.h"

#include <QtTest>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGraphicsScene>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QAction>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QToolButton>
#include <QWheelEvent>
#include <limits>

class BoardTests : public QObject
{
    Q_OBJECT
private:
    QMap<QString, QByteArray> m_originalClipboard;
    static QJsonObject objectFor(const BoardDocument &document)
    {
        return QJsonDocument::fromJson(document.toJson()).object();
    }
    static bool writeJson(const QString &path, const QJsonObject &object)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) return false;
        const QByteArray bytes = QJsonDocument(object).toJson();
        return file.write(bytes) == bytes.size();
    }
    static void prepareView(CanvasView &view)
    {
        view.resize(900, 650);
        view.show();
        view.fitContent();
        view.setFocus();
        QApplication::processEvents();
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("MindCanvasTests"));
        const QMimeData *clipboard = QApplication::clipboard()->mimeData();
        if (clipboard)
            for (const QString &format : clipboard->formats()) m_originalClipboard.insert(format, clipboard->data(format));
        QCoreApplication::setApplicationName(QStringLiteral("MindCanvasTests"));
        UiTheme::apply(*qobject_cast<QApplication *>(QCoreApplication::instance()));
    }

    void cleanupTestCase()
    {
        QMimeData *clipboard = new QMimeData;
        for (auto it = m_originalClipboard.constBegin(); it != m_originalClipboard.constEnd(); ++it)
            clipboard->setData(it.key(), it.value());
        QApplication::clipboard()->setMimeData(clipboard);
    }

    void noteEditMoveUndoRedo()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF(20, 30));
        QVERIFY(!id.isEmpty());
        QCOMPARE(doc.state().nodes.size(), 1);
        QVERIFY(doc.isModified());
        BoardNode note = *doc.node(id);
        note.title = QStringLiteral("中文灵感");
        note.text = QStringLiteral("第一行\n第二行");
        note.tag = QStringLiteral("MOOD");
        doc.updateNode(note);
        QMap<QString, QPointF> positions;
        positions.insert(id, QPointF(190, 220));
        doc.moveNodes(positions);
        QCOMPARE(doc.node(id)->position, QPointF(190, 220));
        doc.undoStack()->undo();
        QCOMPARE(doc.node(id)->position, QPointF(20, 30));
        doc.undoStack()->undo();
        QCOMPARE(doc.node(id)->title, QStringLiteral("新的想法"));
        doc.undoStack()->undo();
        QVERIFY(doc.state().nodes.isEmpty());
        QVERIFY(!doc.isModified());
        doc.undoStack()->redo();
        doc.undoStack()->redo();
        doc.undoStack()->redo();
        QCOMPARE(doc.node(id)->title, note.title);
        QCOMPARE(doc.node(id)->position, QPointF(190, 220));
    }

    void noOpDoesNotChangeUndoHistory()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF(10, 20));
        const int count = doc.undoStack()->count();
        doc.updateNode(*doc.node(id));
        doc.moveNodes({{id, QPointF(10, 20)}});
        doc.moveNodes({{QStringLiteral("missing"), QPointF(1, 2)}});
        doc.removeItems({QStringLiteral("missing")}, {});
        doc.setTitle(doc.state().title);
        QCOMPARE(doc.undoStack()->count(), count);
    }

    void invalidPositionsAndSizesAreRejected()
    {
        BoardDocument doc;
        QVERIFY(doc.addNote(QPointF(std::numeric_limits<double>::quiet_NaN(), 0)).isEmpty());
        QVERIFY(doc.addNote(QPointF(999999, 0)).isEmpty());
        const QString id = doc.addNote(QPointF(20, 20));
        BoardNode changed = *doc.node(id);
        changed.size = QSizeF(1, 1);
        doc.updateNode(changed);
        QCOMPARE(doc.node(id)->size, QSizeF(260, 220));
        doc.moveNodes({{id, QPointF(999999, 0)}});
        QCOMPARE(doc.node(id)->position, QPointF(20, 20));
    }

    void connectionsRejectInvalidAndDuplicatePairs()
    {
        BoardDocument doc;
        const QString a = doc.addNote(QPointF(0, 0));
        const QString b = doc.addNote(QPointF(400, 0));
        QVERIFY(!doc.connectNodes(a, a));
        QVERIFY(!doc.connectNodes(a, QStringLiteral("missing")));
        QVERIFY(doc.connectNodes(a, b));
        QVERIFY(!doc.connectNodes(a, b));
        QVERIFY(!doc.connectNodes(b, a));
        QCOMPARE(doc.state().connections.size(), 1);
        doc.undoStack()->undo();
        QVERIFY(doc.state().connections.isEmpty());
        doc.undoStack()->redo();
        QCOMPARE(doc.state().connections.size(), 1);
    }

    void deletingNodeRemovesEdgesAndUndoRestores()
    {
        BoardDocument doc;
        const QString a = doc.addNote(QPointF(0, 0));
        const QString b = doc.addNote(QPointF(400, 0));
        doc.connectNodes(a, b);
        doc.removeItems({a}, {});
        QCOMPARE(doc.state().nodes.size(), 1);
        QVERIFY(doc.state().connections.isEmpty());
        doc.undoStack()->undo();
        QCOMPARE(doc.state().nodes.size(), 2);
        QCOMPARE(doc.state().connections.size(), 1);
        const QString edge = doc.state().connections.first().id;
        doc.removeItems({}, {edge});
        QCOMPARE(doc.state().nodes.size(), 2);
        QVERIFY(doc.state().connections.isEmpty());
    }

    void duplicateSelectionCopiesInternalConnections()
    {
        BoardDocument doc;
        const QString a = doc.addNote(QPointF(0, 0));
        const QString b = doc.addNote(QPointF(400, 0));
        const QString c = doc.addNote(QPointF(800, 0));
        doc.connectNodes(a, b);
        doc.connectNodes(b, c);
        const QStringList copies = doc.duplicateNodes({a, b, a});
        QCOMPARE(copies.size(), 2);
        QVERIFY(copies.first() != a);
        QCOMPARE(doc.node(copies.first())->position, QPointF(32, 32));
        QCOMPARE(doc.state().nodes.size(), 5);
        QCOMPARE(doc.state().connections.size(), 3);
        doc.undoStack()->undo();
        QCOMPARE(doc.state().nodes.size(), 3);
        QCOMPARE(doc.state().connections.size(), 2);
    }

    void renameIsUndoableAndNormalizesEmptyTitle()
    {
        BoardDocument doc;
        doc.setTitle(QStringLiteral("  我的小宇宙  "));
        QCOMPARE(doc.state().title, QStringLiteral("我的小宇宙"));
        doc.setTitle(QStringLiteral("   "));
        QCOMPARE(doc.state().title, QStringLiteral("未命名白板"));
        doc.undoStack()->undo();
        QCOMPARE(doc.state().title, QStringLiteral("我的小宇宙"));
    }

    void exampleHasFourNotesAndEmbeddedImage()
    {
        BoardDocument doc;
        QSignalSpy replaced(&doc, &BoardDocument::boardReplaced);
        doc.newBoard(true);
        QCOMPARE(replaced.count(), 1);
        QCOMPARE(doc.state().nodes.size(), 5);
        QCOMPARE(doc.state().connections.size(), 2);
        int notes = 0, images = 0;
        for (const BoardNode &node : doc.state().nodes) {
            if (node.kind == QStringLiteral("image")) { ++images; QVERIFY(!node.image.isNull()); }
            else ++notes;
        }
        QCOMPARE(notes, 4);
        QCOMPARE(images, 1);
        QVERIFY(!doc.isModified());
    }

    void imageIsResizedForPortableStorage()
    {
        BoardDocument doc;
        QImage image(2400, 1800, QImage::Format_RGB32);
        image.fill(QColor("#3a687f"));
        const QString id = doc.addImage(QPointF(0, 0), image, QStringLiteral("参考图"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(doc.node(id)->image.size(), QSize(1600, 1200));
        QVERIFY(doc.addImage(QPointF(), QImage(), QString()).isEmpty());
        BoardState loaded;
        QString error;
        QVERIFY2(BoardDocument::parseJson(doc.toJson(), &loaded, &error), qPrintable(error));
        QCOMPARE(loaded.nodes.first().image, doc.node(id)->image);
    }

    void jsonRoundTripPreservesUnicodeAndImages()
    {
        BoardDocument doc;
        doc.newBoard(true);
        BoardState restored;
        QString error;
        QVERIFY2(BoardDocument::parseJson(doc.toJson(), &restored, &error), qPrintable(error));
        QCOMPARE(restored.title, doc.state().title);
        QCOMPARE(restored.nodes.size(), doc.state().nodes.size());
        QCOMPARE(restored.connections.size(), doc.state().connections.size());
        for (int i = 0; i < restored.nodes.size(); ++i) {
            const BoardNode &a = restored.nodes.at(i), &b = doc.state().nodes.at(i);
            QCOMPARE(a.id, b.id); QCOMPARE(a.title, b.title); QCOMPARE(a.text, b.text);
            QCOMPARE(a.position, b.position); QCOMPARE(a.size, b.size); QCOMPARE(a.color, b.color);
            if (a.image.isNull() || b.image.isNull()) QCOMPARE(a.image.isNull(), b.image.isNull());
            else QCOMPARE(a.image.convertToFormat(QImage::Format_ARGB32), b.image.convertToFormat(QImage::Format_ARGB32));
        }
    }

    void saveAndLoadSetCorrectCleanState()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString path = temp.filePath(QStringLiteral("中文白板.mindcanvas"));
        BoardDocument doc;
        const QString id = doc.addNote(QPointF(1, 2));
        QString error;
        QVERIFY2(doc.save(path, &error), qPrintable(error));
        QVERIFY(!doc.isModified());
        QCOMPARE(doc.filePath(), QFileInfo(path).absoluteFilePath());
        BoardNode edited = *doc.node(id);
        edited.text = QStringLiteral("修改后");
        doc.updateNode(edited);
        QVERIFY(doc.isModified());
        doc.undoStack()->undo();
        QVERIFY(!doc.isModified());
        BoardDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        QCOMPARE(loaded.node(id)->position, QPointF(1, 2));
        QVERIFY(!loaded.undoStack()->canUndo());
        QVERIFY(!loaded.isModified());
    }

    void failedSaveDoesNotChangePathOrCleanState()
    {
        QTemporaryDir temp;
        BoardDocument doc;
        doc.addNote(QPointF());
        const QString path = temp.filePath(QStringLiteral("saved.mindcanvas"));
        QString error;
        QVERIFY(doc.save(path, &error));
        doc.addNote(QPointF(400, 0));
        const QByteArray before = doc.toJson();
        QVERIFY(!doc.save(temp.filePath(QStringLiteral("missing/sub/board.mindcanvas")), &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.filePath(), QFileInfo(path).absoluteFilePath());
        QVERIFY(doc.isModified());
        QCOMPARE(doc.toJson(), before);
    }

    void malformedFileDoesNotReplaceCurrentState()
    {
        QTemporaryDir temp;
        BoardDocument doc;
        doc.addNote(QPointF(30, 50));
        const QByteArray before = doc.toJson();
        const int undoCount = doc.undoStack()->count();
        QFile file(temp.filePath(QStringLiteral("broken.mindcanvas")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{broken}"); file.close();
        QString error;
        QVERIFY(!doc.load(file.fileName(), &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.toJson(), before);
        QCOMPARE(doc.undoStack()->count(), undoCount);
        QVERIFY(doc.isModified());
    }

    void invalidSchema_data()
    {
        QTest::addColumn<QString>("mutation");
        QTest::newRow("future-version") << QStringLiteral("version");
        QTest::newRow("duplicate-node-id") << QStringLiteral("duplicate");
        QTest::newRow("dangling-connection") << QStringLiteral("dangling");
        QTest::newRow("invalid-image-base64") << QStringLiteral("image");
        QTest::newRow("string-coordinate") << QStringLiteral("coordinate");
        QTest::newRow("negative-size") << QStringLiteral("size");
        QTest::newRow("invalid-color") << QStringLiteral("color");
        QTest::newRow("empty-node-id") << QStringLiteral("id");
        QTest::newRow("oversize-text") << QStringLiteral("text");
        QTest::newRow("duplicate-connection") << QStringLiteral("edge");
        QTest::newRow("self-connection") << QStringLiteral("self");
    }

    void invalidSchema()
    {
        QFETCH(QString, mutation);
        BoardDocument doc;
        doc.newBoard(true);
        QJsonObject object = objectFor(doc);
        QJsonArray nodes = object.value(QStringLiteral("nodes")).toArray();
        QJsonArray edges = object.value(QStringLiteral("connections")).toArray();
        if (mutation == QStringLiteral("version")) object.insert(QStringLiteral("version"), 2);
        else if (mutation == QStringLiteral("duplicate")) nodes.append(nodes.first());
        else if (mutation == QStringLiteral("dangling") || mutation == QStringLiteral("self")) {
            QJsonObject edge = edges.first().toObject();
            edge.insert(QStringLiteral("to"), mutation == QStringLiteral("self") ? edge.value(QStringLiteral("from")) : QJsonValue(QStringLiteral("missing")));
            edges.replace(0, edge);
        } else if (mutation == QStringLiteral("edge")) {
            QJsonObject edge = edges.first().toObject(); edge.insert(QStringLiteral("id"), QStringLiteral("new-edge-id")); edges.append(edge);
        } else if (mutation == QStringLiteral("image")) {
            QJsonObject node = nodes.last().toObject(); node.insert(QStringLiteral("image"), QStringLiteral("not base64!")); nodes.replace(nodes.size() - 1, node);
        } else {
            QJsonObject node = nodes.first().toObject();
            if (mutation == QStringLiteral("coordinate")) node.insert(QStringLiteral("x"), QStringLiteral("100"));
            if (mutation == QStringLiteral("size")) node.insert(QStringLiteral("height"), -2);
            if (mutation == QStringLiteral("color")) node.insert(QStringLiteral("color"), QStringLiteral("invalid"));
            if (mutation == QStringLiteral("id")) node.insert(QStringLiteral("id"), QString());
            if (mutation == QStringLiteral("text")) node.insert(QStringLiteral("text"), QString(20001, QLatin1Char('a')));
            nodes.replace(0, node);
        }
        object.insert(QStringLiteral("nodes"), nodes);
        object.insert(QStringLiteral("connections"), edges);
        BoardState sentinel; sentinel.title = QStringLiteral("保留我的内容");
        QString error;
        QVERIFY(!BoardDocument::parseJson(QJsonDocument(object).toJson(), &sentinel, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(sentinel.title, QStringLiteral("保留我的内容"));
    }

    void invalidLoadPreservesUndoHistoryAndPath()
    {
        QTemporaryDir temp;
        BoardDocument doc;
        doc.addNote(QPointF());
        QString error;
        const QString valid = temp.filePath(QStringLiteral("valid.mindcanvas"));
        QVERIFY(doc.save(valid, &error));
        doc.addNote(QPointF(500, 0));
        const QByteArray before = doc.toJson();
        QJsonObject invalid = objectFor(doc);
        invalid.insert(QStringLiteral("version"), 77);
        const QString broken = temp.filePath(QStringLiteral("invalid.mindcanvas"));
        QVERIFY(writeJson(broken, invalid));
        QVERIFY(!doc.load(broken, &error));
        QCOMPARE(doc.toJson(), before);
        QCOMPARE(doc.filePath(), QFileInfo(valid).absoluteFilePath());
        doc.undoStack()->undo();
        QCOMPARE(doc.state().nodes.size(), 1);
        QVERIFY(!doc.isModified());
    }

    void recoveryIsUnsavedAndDoesNotClaimOriginalFile()
    {
        QTemporaryDir temp;
        BoardDocument doc;
        const QString id = doc.addNote(QPointF(90, 80));
        QString error;
        const QString original = temp.filePath(QStringLiteral("original.mindcanvas"));
        QVERIFY(doc.save(original, &error));
        BoardNode edited = *doc.node(id); edited.text = QStringLiteral("需要找回的文字"); doc.updateNode(edited);
        const QString recovery = temp.filePath(QStringLiteral("recovery.mindcanvas"));
        QVERIFY(doc.writeRecovery(recovery, &error));
        QVERIFY(doc.isModified());
        QCOMPARE(doc.filePath(), QFileInfo(original).absoluteFilePath());
        BoardDocument restored;
        QVERIFY(restored.restoreRecovery(recovery, &error));
        QVERIFY(restored.isModified());
        QVERIFY(restored.filePath().isEmpty());
        QCOMPARE(restored.node(id)->text, edited.text);
        QVERIFY(restored.save(temp.filePath(QStringLiteral("restored.mindcanvas")), &error));
        QVERIFY(!restored.isModified());
        BoardDocument unchanged;
        QVERIFY(unchanged.load(original, &error));
        QVERIFY(unchanged.node(id)->text.isEmpty());
    }

    void newBoardClearsPreviousFileAndHistory()
    {
        QTemporaryDir temp;
        BoardDocument doc;
        doc.addNote(QPointF());
        QVERIFY(doc.save(temp.filePath(QStringLiteral("board.mindcanvas"))));
        doc.newBoard();
        QVERIFY(doc.filePath().isEmpty());
        QVERIFY(doc.state().nodes.isEmpty());
        QVERIFY(!doc.undoStack()->canUndo());
        QVERIFY(!doc.isModified());
    }

    void searchMatchesTitleBodyAndTag()
    {
        BoardDocument doc;
        const QString a = doc.addNote(QPointF());
        BoardNode node = *doc.node(a);
        node.title = QStringLiteral("Mountain灵感"); node.text = QStringLiteral("雾青配色"); node.tag = QStringLiteral("MOOD");
        doc.updateNode(node);
        doc.addNote(QPointF(400, 0));
        CanvasView view(&doc);
        view.setSearchQuery(QStringLiteral("mountain")); QCOMPARE(view.searchResults(), QStringList() << a);
        view.setSearchQuery(QStringLiteral("雾青")); QCOMPARE(view.searchResults(), QStringList() << a);
        view.setSearchQuery(QStringLiteral("mood")); QCOMPARE(view.searchResults(), QStringList() << a);
        view.setSearchQuery(QStringLiteral("not present")); QVERIFY(view.searchResults().isEmpty());
        view.setSearchQuery(QString()); QVERIFY(view.searchResults().isEmpty());
    }

    void zoomIsBoundedAndFitContainsCards()
    {
        BoardDocument doc;
        doc.newBoard(true);
        CanvasView view(&doc); prepareView(view);
        QVERIFY(view.visibleSceneRect().contains(view.contentRect()));
        for (int i = 0; i < 60; ++i) view.zoomIn();
        QVERIFY(qAbs(view.zoomFactor() - 2.5) < 0.0001);
        for (int i = 0; i < 80; ++i) view.zoomOut();
        QVERIFY(qAbs(view.zoomFactor() - 0.2) < 0.0001);
        view.resetZoom(); QCOMPARE(view.zoomFactor(), qreal(1));
    }

    void exportRestoresSelectionAndSearch()
    {
        BoardDocument doc; doc.newBoard(true);
        CanvasView view(&doc); prepareView(view);
        const QString id = doc.state().nodes.first().id;
        view.selectNodes({id}); view.setSearchQuery(QStringLiteral("START"));
        QString error;
        const QImage image = view.renderBoard(&error);
        QVERIFY2(!image.isNull(), qPrintable(error));
        QVERIFY(image.width() <= 4096 && image.height() <= 4096);
        QCOMPARE(view.selectedNodeIds(), QStringList() << id);
        QCOMPARE(view.searchResults(), QStringList() << id);
        QVERIFY(image.pixelColor(0, 0) == QColor("#15181f"));
    }

    void exportOfLargeCanvasRemainsBounded()
    {
        BoardDocument doc;
        doc.addNote(QPointF(-45000, -45000)); doc.addNote(QPointF(45000, 45000));
        CanvasView view(&doc);
        const QImage image = view.renderBoard();
        QVERIFY(!image.isNull());
        QVERIFY(image.width() <= 4096 && image.height() <= 4096);
        BoardDocument empty;
        CanvasView emptyView(&empty);
        QString error;
        QVERIFY(emptyView.renderBoard(&error).isNull()); QVERIFY(!error.isEmpty());
    }

    void canvasMouseSelectionDeleteUndo()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF());
        CanvasView view(&doc); prepareView(view);
        QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.viewportPositionForNode(id));
        QCOMPARE(view.selectedNodeIds(), QStringList() << id);
        QTest::keyClick(&view, Qt::Key_Delete);
        QVERIFY(doc.state().nodes.isEmpty());
        doc.undoStack()->undo();
        QCOMPARE(doc.state().nodes.size(), 1);
    }

    void canvasDoubleClickRequestsCreationAndEditing()
    {
        BoardDocument doc;
        CanvasView view(&doc); prepareView(view);
        QSignalSpy create(&view, &CanvasView::createNoteRequested);
        QSignalSpy edit(&view, &CanvasView::editNodeRequested);
        QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(220, 200));
        QCOMPARE(create.count(), 1);
        const QString id = doc.addNote(view.viewportCenter() - QPointF(130, 110));
        QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.viewportPositionForNode(id));
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().first().toString(), id);
    }

    void connectToolCreatesEdgeAndEscapeReturnsToSelect()
    {
        BoardDocument doc;
        const QString a = doc.addNote(QPointF(0, 0));
        const QString b = doc.addNote(QPointF(400, 0));
        CanvasView view(&doc); prepareView(view);
        view.setTool(CanvasView::ConnectTool);
        QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.viewportPositionForNode(a));
        QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, view.viewportPositionForNode(b));
        QCOMPARE(doc.state().connections.size(), 1);
        QTest::keyClick(&view, Qt::Key_Escape);
        QCOMPARE(view.tool(), CanvasView::SelectTool);
    }

    void draggingCardCreatesOneUndoStep()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF());
        CanvasView view(&doc); prepareView(view); view.resetZoom();
        const QPoint start = view.viewportPositionForNode(id);
        const QPoint end = start + QPoint(72, 48);
        const int before = doc.undoStack()->count();
        QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, start);
        QMouseEvent move(QEvent::MouseMove, end, view.viewport()->mapToGlobal(end), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(view.viewport(), &move);
        QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, end);
        QCOMPARE(doc.node(id)->position, QPointF(72, 48));
        QCOMPARE(doc.undoStack()->count(), before + 1);
        doc.undoStack()->undo();
        QCOMPARE(doc.node(id)->position, QPointF());
    }

    void editorPreservesAndSavesMultilineText()
    {
        BoardNode node; node.id = QStringLiteral("test"); node.title = QStringLiteral("原始标题"); node.text = QStringLiteral("原始内容");
        NodeEditor editor(node);
        editor.show();
        QLineEdit *title = editor.findChild<QLineEdit *>(QStringLiteral("noteTitle"));
        QTextEdit *text = editor.findChild<QTextEdit *>(QStringLiteral("noteText"));
        QPushButton *save = editor.findChild<QPushButton *>(QStringLiteral("saveNoteButton"));
        QVERIFY(title && text && save);
        title->setText(QStringLiteral("新的标题"));
        text->setPlainText(QStringLiteral("第一行\n第二行"));
        QSignalSpy accepted(&editor, &QDialog::accepted);
        QTest::mouseClick(save, Qt::LeftButton);
        QCOMPARE(accepted.count(), 1);
        QCOMPARE(editor.editedNode().title, QStringLiteral("新的标题"));
        QCOMPARE(editor.editedNode().text, QStringLiteral("第一行\n第二行"));
    }

    void studioAddsDragsAndLayersElements()
    {
        BoardNode node; node.id = QStringLiteral("n1"); node.kind = QStringLiteral("note");
        NoteStudio studio(node);
        studio.show();
        QApplication::processEvents();
        NoteCanvas *canvas = studio.findChild<NoteCanvas *>();
        QVERIFY(canvas);
        canvas->setNode(node);
        canvas->setTool(NoteCanvas::DrawRect);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(120, 90));
        QTest::mouseMove(canvas, QPoint(220, 160));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(220, 160));
        QCOMPARE(canvas->elementCount(), 1);
        QCOMPARE(canvas->node().elements.first().kind, QStringLiteral("rect"));

        canvas->setTool(NoteCanvas::DrawText);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(60, 40));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(60, 40));
        QCOMPARE(canvas->elementCount(), 2);
        QCOMPARE(canvas->node().elements.last().kind, QStringLiteral("text"));

        canvas->setTool(NoteCanvas::DrawEllipse);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(200, 200));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(260, 260));
        QCOMPARE(canvas->elementCount(), 3);

        const QString firstId = canvas->node().elements.first().id;
        const QString lastId = canvas->node().elements.last().id;
        canvas->selectElement(lastId);
        canvas->bringToFront();
        QCOMPARE(canvas->node().elements.last().id, lastId);
        canvas->selectElement(firstId);
        canvas->sendToBack();
        QCOMPARE(canvas->node().elements.first().id, firstId);

        // 拖动第一个元素
        canvas->setTool(NoteCanvas::Select);
        const NoteElement before = canvas->node().elements.first();
        canvas->selectElement(before.id);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(140, 110));
        QTest::mouseMove(canvas, QPoint(190, 140));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(190, 140));
        QVERIFY(canvas->node().elements.first().geometry != before.geometry);

        QTest::keyClick(canvas, Qt::Key_Delete);
        QCOMPARE(canvas->elementCount(), 2);
    }

    void studioInlineTextEditingWorks()
    {
        BoardNode node; node.id = QStringLiteral("n1"); node.kind = QStringLiteral("note");
        NoteStudio studio(node);
        studio.show();
        QApplication::processEvents();
        NoteCanvas *canvas = studio.findChild<NoteCanvas *>();
        canvas->setNode(node);
        canvas->setTool(NoteCanvas::DrawText);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(60, 40));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(60, 40));
        // 双击进入行内编辑
        QTest::mouseDClick(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(70, 50));
        QTextEdit *inlineEditor = canvas->findChild<QTextEdit *>();
        QVERIFY(inlineEditor);
        QVERIFY(inlineEditor->isVisible());
        inlineEditor->setPlainText(QStringLiteral("行内中文编辑"));
        inlineEditor->clearFocus();
        QApplication::processEvents();
        bool found = false;
        for (const NoteElement &element : canvas->node().elements)
            if (element.text == QStringLiteral("行内中文编辑")) found = true;
        QVERIFY(found);
    }

    void nestedElementsRoundTripAndLimits()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF(0, 0));
        BoardNode node = *doc.node(id);
        NoteElement rect; rect.id = QStringLiteral("e1"); rect.kind = QStringLiteral("rect");
        rect.geometry = QRectF(10, 10, 100, 60); rect.color = QColor("#5c7d6a"); rect.penWidth = 3;
        NoteElement text; text.id = QStringLiteral("e2"); text.kind = QStringLiteral("text");
        text.text = QStringLiteral("嵌套文字"); text.geometry = QRectF(20, 80, 120, 30);
        text.color = QColor("#4a5568"); text.fontSize = 18;
        QImage image(120, 80, QImage::Format_RGB32); image.fill(QColor("#7ba05b"));
        NoteElement picture; picture.id = QStringLiteral("e3"); picture.kind = QStringLiteral("image");
        picture.geometry = QRectF(150, 20, 120, 80); picture.image = image;
        node.elements = {rect, text, picture};
        doc.updateNode(node);
        QCOMPARE(doc.node(id)->elements.size(), 3);

        BoardState restored;
        QString error;
        QVERIFY2(BoardDocument::parseJson(doc.toJson(), &restored, &error), qPrintable(error));
        QCOMPARE(restored.nodes.first().elements.size(), 3);
        QCOMPARE(restored.nodes.first().elements.at(1).text, QStringLiteral("嵌套文字"));
        QCOMPARE(restored.nodes.first().elements.at(1).fontSize, 18);
        QCOMPARE(restored.nodes.first().elements.at(0).penWidth, 3);
        QCOMPARE(restored.nodes.first().elements.at(2).image.convertToFormat(QImage::Format_ARGB32),
                 image.convertToFormat(QImage::Format_ARGB32));

        // 无效图元被拒绝且不改变文档
        const QByteArray before = doc.toJson();
        BoardNode bad = node;
        NoteElement invalid; invalid.id = QStringLiteral("e9");
        invalid.kind = QStringLiteral("line"); invalid.geometry = QRectF(10, 10, 100000, 50);
        bad.elements.append(invalid);
        doc.updateNode(bad);
        QCOMPARE(doc.node(id)->elements.size(), 3);
        BoardNode duplicate = node;
        duplicate.elements.append(rect);
        doc.updateNode(duplicate);
        QCOMPARE(doc.node(id)->elements.size(), 3);
        BoardNode tooMany = node;
        tooMany.elements.clear();
        for (int i = 0; i < BoardDocument::elementLimit() + 1; ++i) {
            NoteElement filler; filler.id = QStringLiteral("f%1").arg(i);
            filler.kind = QStringLiteral("rect"); filler.geometry = QRectF(10, 10, 50, 50);
            filler.color = QColor("#4a5568"); filler.penWidth = 2;
            tooMany.elements.append(filler);
        }
        doc.updateNode(tooMany);
        QCOMPARE(doc.node(id)->elements.size(), 3);
    }

    void exampleShowsNestedElementsOnCard()
    {
        BoardDocument doc;
        doc.newBoard(true);
        int elementCount = 0;
        for (const BoardNode &node : doc.state().nodes)
            elementCount += node.elements.size();
        QCOMPARE(elementCount, 6);
        const BoardNode *creative = nullptr;
        for (const BoardNode &node : doc.state().nodes)
            if (!node.elements.isEmpty()) { creative = &node; break; }
        QVERIFY(creative);
        int images = 0;
        for (const NoteElement &element : creative->elements)
            if (element.kind == QStringLiteral("image")) ++images;
        QCOMPARE(images, 2);
    }

    void studioSavesIntoDocumentUndoably()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF(0, 0));
        const BoardNode original = *doc.node(id);
        BoardNode edited = original;
        NoteElement remark; remark.id = QStringLiteral("e1"); remark.kind = QStringLiteral("text");
        remark.text = QStringLiteral("嵌套的内容"); remark.geometry = QRectF(20, 20, 120, 30);
        remark.color = QColor("#4a5568"); remark.fontSize = 15;
        edited.elements = {remark};
        edited.title = QStringLiteral("新的标题");
        doc.updateNode(edited);
        QCOMPARE(doc.node(id)->elements.size(), 1);
        QCOMPARE(doc.node(id)->title, QStringLiteral("新的标题"));
        doc.undoStack()->undo();
        QCOMPARE(doc.node(id)->title, original.title);
        QVERIFY(doc.node(id)->elements.isEmpty());
        doc.undoStack()->redo();
        QCOMPARE(doc.node(id)->elements.size(), 1);
    }

    void themeSwitchingRebuildsUiAndIcons()
    {
        MainWindow window(nullptr, false);
        window.show();
        QApplication::processEvents();
        QCOMPARE(UiTheme::themeIds().size(), 4);
        QCOMPARE(UiTheme::current().id, QStringLiteral("midnight"));
        QCOMPARE(UiTheme::palette(QStringLiteral("bogus")).id, QStringLiteral("midnight"));
        const QString midnight = UiTheme::current().canvas.name();
        for (const QString &id : UiTheme::themeIds()) {
            window.setThemeId(id);
            QApplication::processEvents();
            QCOMPARE(window.themeId(), id);
            QCOMPARE(UiTheme::current().canvas.name(), UiTheme::palette(id).canvas.name());
        }
        window.setThemeId(QStringLiteral("daylight"));
        QVERIFY(!UiTheme::current().dark);
        QVERIFY(UiTheme::current().canvas.name() != midnight);
        QCOMPARE(window.canvas()->backgroundBrush().color(), UiTheme::current().canvas);
        const QImage light = window.canvas()->renderBoard();
        QVERIFY(!light.isNull());
        QCOMPARE(light.pixelColor(0, 0), UiTheme::current().canvas);
        QToolButton *themeButton = window.findChild<QToolButton *>(QStringLiteral("themeButton"));
        QVERIFY(themeButton);
        QCOMPARE(themeButton->menu()->actions().size(), 4);
        for (QAction *action : themeButton->menu()->actions())
            QCOMPARE(action->isChecked(), action->data().toString() == QStringLiteral("daylight"));
        QLineEdit *title = window.findChild<QLineEdit *>(QStringLiteral("boardTitle"));
        QVERIFY(title);
        QCOMPARE(title->palette().color(QPalette::Text), UiTheme::current().text);
        QVERIFY(!qobject_cast<QApplication *>(QCoreApplication::instance())->styleSheet().isEmpty());
        window.setThemeId(QStringLiteral("midnight"));
        QCOMPARE(UiTheme::current().canvas.name(), midnight);
    }


    void fullWindowSearchAndToolbarWork()
    {
        MainWindow window(nullptr, false);
        window.show();
        QApplication::processEvents();
        QCOMPARE(window.document()->state().nodes.size(), 5);
        QListWidget *list = window.findChild<QListWidget *>(QStringLiteral("nodeList"));
        QLineEdit *search = window.findChild<QLineEdit *>(QStringLiteral("search"));
        QToolButton *connectTool = window.findChild<QToolButton *>(QStringLiteral("connectTool"));
        QToolButton *selectTool = window.findChild<QToolButton *>(QStringLiteral("selectTool"));
        QVERIFY(list && search && connectTool && selectTool);
        QCOMPARE(list->count(), 5);
        search->setText(QStringLiteral("START HERE"));
        QCOMPARE(window.canvas()->searchResults().size(), 1);
        int visible = 0;
        for (int i = 0; i < list->count(); ++i) if (!list->item(i)->isHidden()) ++visible;
        QCOMPARE(visible, 1);
        QTest::keyClick(search, Qt::Key_Return);
        QCOMPARE(window.canvas()->selectedNodeIds().size(), 1);
        search->clear();
        QTest::mouseClick(connectTool, Qt::LeftButton);
        QCOMPARE(window.canvas()->tool(), CanvasView::ConnectTool);
        QTest::mouseClick(selectTool, Qt::LeftButton);
        QCOMPARE(window.canvas()->tool(), CanvasView::SelectTool);
        QVERIFY(window.grab().width() >= 1050);
    }

    void oversizeTextRejectedBeforeItCanBecomeUnsavable()
    {
        BoardDocument doc;
        const QString id = doc.addNote(QPointF());
        BoardNode node = *doc.node(id);
        node.text = QString(20001, QLatin1Char('a'));
        doc.updateNode(node);
        QVERIFY(doc.node(id)->text.isEmpty());
        const QString title = doc.state().title;
        doc.setTitle(QString(201, QLatin1Char('a')));
        QCOMPARE(doc.state().title, title);
    }

    void imageBudgetRejectsAtomicDuplicateWithoutBreakingSave()
    {
        BoardDocument doc;
        QImage image(1600, 1600, QImage::Format_RGB32); image.fill(Qt::blue);
        const QString id = doc.addImage(QPointF(), image, QStringLiteral("大图"));
        QVERIFY(!id.isEmpty());
        for (int i = 0; i < 17; ++i) QVERIFY(!doc.duplicateNodes({id}).isEmpty());
        QCOMPARE(doc.state().nodes.size(), 18);
        const int count = doc.undoStack()->count();
        QVERIFY(doc.duplicateNodes({id}).isEmpty());
        QCOMPARE(doc.state().nodes.size(), 18);
        QCOMPARE(doc.undoStack()->count(), count);
        QVERIFY(doc.addImage(QPointF(), image, QStringLiteral("超出预算")).isEmpty());
    }

    void paletteWithoutSelectionDoesNotDirtyDocument()
    {
        MainWindow window(nullptr, false); window.show(); QApplication::processEvents();
        QVERIFY(!window.document()->isModified());
        QPushButton *colorButton = nullptr;
        for (QPushButton *button : window.findChildren<QPushButton *>())
            if (button->accessibleName() == QStringLiteral("便签颜色 2")) colorButton = button;
        QVERIFY(colorButton);
        QTest::mouseClick(colorButton, Qt::LeftButton);
        QVERIFY(!window.document()->isModified());
        QCOMPARE(window.document()->undoStack()->count(), 0);
    }

    void autoSaveUnnamedWritesRecoveryWithoutClaimingFile()
    {
        QTemporaryDir temp;
        MainWindow window(nullptr, false);
        window.document()->newBoard();
        window.m_recoveryPath = temp.filePath(QStringLiteral("recovery.mindcanvas"));
        window.m_sessionEnabled = true;
        const QString id = window.document()->addNote(QPointF(40, 50));
        window.autoSave();
        QVERIFY(QFileInfo::exists(window.m_recoveryPath));
        QVERIFY(window.m_hasRecovery);
        QVERIFY(window.document()->isModified());
        QVERIFY(window.document()->filePath().isEmpty());
        BoardDocument recovered;
        QVERIFY(recovered.restoreRecovery(window.m_recoveryPath));
        QVERIFY(recovered.node(id));
        window.m_sessionEnabled = false;
    }

    void autoSaveNamedFilePersistsAndClearsRecovery()
    {
        QTemporaryDir temp;
        MainWindow window(nullptr, false);
        window.document()->newBoard();
        const QString id = window.document()->addNote(QPointF());
        const QString path = temp.filePath(QStringLiteral("saved.mindcanvas"));
        QVERIFY(window.document()->save(path));
        window.m_lastSavedModification = QFileInfo(path).lastModified();
        window.m_recoveryPath = temp.filePath(QStringLiteral("recovery.mindcanvas"));
        window.m_sessionEnabled = true;
        BoardNode node = *window.document()->node(id); node.text = QStringLiteral("自动保存的文字");
        window.document()->updateNode(node);
        window.autoSave();
        QVERIFY(!window.document()->isModified());
        QVERIFY(!QFileInfo::exists(window.m_recoveryPath));
        BoardDocument loaded;
        QVERIFY(loaded.load(path));
        QCOMPARE(loaded.node(id)->text, node.text);
        window.m_sessionEnabled = false;
    }

    void externalFileChangeKeepsOriginalAndWritesRecovery()
    {
        QTemporaryDir temp;
        MainWindow window(nullptr, false);
        window.document()->newBoard();
        const QString id = window.document()->addNote(QPointF());
        const QString path = temp.filePath(QStringLiteral("saved.mindcanvas"));
        QVERIFY(window.document()->save(path));
        window.m_lastSavedModification = QFileInfo(path).lastModified().addSecs(-60);
        const QByteArray original = window.document()->toJson();
        window.m_recoveryPath = temp.filePath(QStringLiteral("recovery.mindcanvas"));
        window.m_sessionEnabled = true;
        BoardNode node = *window.document()->node(id); node.text = QStringLiteral("不覆盖外部文件");
        window.document()->updateNode(node);
        window.autoSave();
        QVERIFY(window.document()->isModified());
        QVERIFY(QFileInfo::exists(window.m_recoveryPath));
        QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), original);
        window.m_sessionEnabled = false;
    }

    void autoSaveFailureIsVisibleAndLeavesDocumentDirty()
    {
        QTemporaryDir temp;
        MainWindow window(nullptr, false);
        window.document()->newBoard();
        window.m_sessionEnabled = true;
        window.m_recoveryPath = temp.filePath(QStringLiteral("missing/recovery.mindcanvas"));
        window.document()->addNote(QPointF());
        window.autoSave();
        QVERIFY(window.m_autoSaveFailed);
        QVERIFY(window.document()->isModified());
        QVERIFY(window.m_saveStatus->text().contains(QStringLiteral("失败")));
        window.m_sessionEnabled = false;
    }

    void closeCancelPreservesWork()
    {
        MainWindow window(nullptr, false); window.show(); QApplication::processEvents();
        window.document()->addNote(QPointF());
        QTimer::singleShot(25, &window, [] {
            if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                box->done(QMessageBox::Cancel);
        });
        QVERIFY(!window.close());
        QVERIFY(window.isVisible());
        QVERIFY(window.document()->isModified());
    }

    void imageImportAndClipboardUseActualUiActions()
    {
        QTemporaryDir temp;
        MainWindow window(nullptr, false); window.show(); QApplication::processEvents();
        window.document()->newBoard();
        QImage image(120, 90, QImage::Format_RGB32); image.fill(QColor("#a9c9b4"));
        const QString path = temp.filePath(QStringLiteral("my-image.png"));
        QVERIFY(image.save(path));
        window.importImages({path}, QPointF(20, 30));
        QCOMPARE(window.document()->state().nodes.size(), 1);
        QCOMPARE(window.document()->state().nodes.first().kind, QStringLiteral("image"));
        window.canvas()->setFocus();
        QApplication::clipboard()->setText(QStringLiteral("剪贴板标题\n完整内容"));
        window.pasteFromClipboard();
        QCOMPARE(window.document()->state().nodes.size(), 2);
        QCOMPARE(window.document()->state().nodes.last().text, QStringLiteral("剪贴板标题\n完整内容"));
        window.document()->undoStack()->undo();
        QCOMPARE(window.document()->state().nodes.size(), 1);
        QLineEdit *search = window.findChild<QLineEdit *>(QStringLiteral("search"));
        QVERIFY(search); search->setFocus(); search->clear();
        QApplication::clipboard()->setText(QStringLiteral("只粘贴到搜索"));
        window.pasteFromClipboard();
        QCOMPARE(search->text(), QStringLiteral("只粘贴到搜索"));
        QCOMPARE(window.document()->state().nodes.size(), 1);
    }

    void emptyAndEditorScreenshotsAreGenerated()
    {
        const QString directory = qEnvironmentVariable("MINDCANVAS_TEST_ARTIFACTS");
        if (directory.isEmpty()) return;
        QVERIFY(QDir().mkpath(directory));
        MainWindow window(nullptr, false); window.resize(1100, 720); window.show(); QApplication::processEvents();
        window.document()->newBoard(); window.canvas()->fitContent(); QApplication::processEvents();
        QVERIFY(window.grab().save(directory + QStringLiteral("/empty-window.png")));
        BoardNode node; node.title = QStringLiteral("一个值得记录的想法"); node.text = QStringLiteral("把文字写在这里，\n下一次灵感会接着生长。");
        NodeEditor editor(node, &window); editor.show(); QApplication::processEvents();
        QVERIFY(editor.grab().save(directory + QStringLiteral("/note-editor.png")));
    }

    void boardRenameUndoUpdatesHeader()
    {
        MainWindow window(nullptr, false); window.show(); QApplication::processEvents();
        QLineEdit *title = window.findChild<QLineEdit *>(QStringLiteral("boardTitle"));
        QVERIFY(title);
        const QString original = window.document()->state().title;
        title->setText(QStringLiteral("测试白板"));
        QTest::keyClick(title, Qt::Key_Return);
        QCOMPARE(window.document()->state().title, QStringLiteral("测试白板"));
        window.canvas()->setFocus();
        window.document()->undoStack()->undo();
        QCOMPARE(window.document()->state().title, original);
        QCOMPARE(title->text(), original);
    }
};

QTEST_MAIN(BoardTests)
#include "tst_board.moc"
