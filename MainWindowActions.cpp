#include "MainWindow.h"
#include "BoardDocument.h"
#include "CanvasView.h"
#include "NodeEditor.h"
#include "NoteStudio.h"
#include "UiTheme.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTextEdit>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

namespace {
QString boardFilter() { return QStringLiteral("MindCanvas 白板 (*.mindcanvas);;JSON 白板 (*.json)"); }
QString defaultDirectory()
{
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return documents.isEmpty() ? QDir::homePath() : documents;
}
bool textInputFocused()
{
    QWidget *focus = QApplication::focusWidget();
    return qobject_cast<QLineEdit *>(focus) || qobject_cast<QTextEdit *>(focus);
}
QString chooseSavePath(QWidget *parent, const QString &title, const QString &initial,
                       const QString &filter, const QString &suffix)
{
    QFileDialog dialog(parent, title, QFileInfo(initial).absolutePath(), filter);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setDefaultSuffix(suffix);
    dialog.selectFile(QFileInfo(initial).fileName());
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return QString();
    return dialog.selectedFiles().first();
}
}

void MainWindow::createActions()
{
    const auto action = [this](const QString &text, const QString &icon, const QKeySequence &shortcut) {
        QAction *result = new QAction(UiTheme::icon(icon), text, this);
        result->setShortcut(shortcut);
        addAction(result);
        return result;
    };
    m_newAction = action(QStringLiteral("新建空白板"), QStringLiteral("plus"), QKeySequence::New);
    m_openAction = action(QStringLiteral("打开白板…"), QStringLiteral("folder"), QKeySequence::Open);
    m_saveAction = action(QStringLiteral("保存白板"), QStringLiteral("save"), QKeySequence::Save);
    m_saveAsAction = action(QStringLiteral("另存为…"), QStringLiteral("save"), QKeySequence::SaveAs);
    m_exportAction = action(QStringLiteral("导出 PNG 图片…"), QStringLiteral("export"), QKeySequence(QStringLiteral("Ctrl+E")));
    connect(m_newAction, &QAction::triggered, this, [this] { newBoard(); });
    connect(m_openAction, &QAction::triggered, this, [this] { openBoard(); });
    connect(m_saveAction, &QAction::triggered, this, [this] { saveBoard(); });
    connect(m_saveAsAction, &QAction::triggered, this, [this] { saveBoard(true); });
    connect(m_exportAction, &QAction::triggered, this, &MainWindow::exportPng);

    m_undoAction = action(QStringLiteral("撤销"), QStringLiteral("undo"), QKeySequence::Undo);
    m_redoAction = action(QStringLiteral("重做"), QStringLiteral("redo"), QKeySequence());
    m_redoAction->setShortcuts({QKeySequence(QStringLiteral("Ctrl+Shift+Z")), QKeySequence(QStringLiteral("Ctrl+Y"))});
    m_undoAction->setEnabled(false);
    m_redoAction->setEnabled(false);
    connect(m_document->undoStack(), &QUndoStack::canUndoChanged, m_undoAction, &QAction::setEnabled);
    connect(m_document->undoStack(), &QUndoStack::canRedoChanged, m_redoAction, &QAction::setEnabled);
    connect(m_undoAction, &QAction::triggered, this, [this] {
        if (QLineEdit *edit = qobject_cast<QLineEdit *>(QApplication::focusWidget())) edit->undo();
        else m_document->undoStack()->undo();
    });
    connect(m_redoAction, &QAction::triggered, this, [this] {
        if (QLineEdit *edit = qobject_cast<QLineEdit *>(QApplication::focusWidget())) edit->redo();
        else m_document->undoStack()->redo();
    });
    m_duplicateAction = action(QStringLiteral("复制选中卡片"), QStringLiteral("note"), QKeySequence(QStringLiteral("Ctrl+D")));
    m_deleteAction = action(QStringLiteral("删除选中内容"), QStringLiteral("trash"), QKeySequence());
    connect(m_duplicateAction, &QAction::triggered, this, [this] { if (!textInputFocused()) m_canvas->duplicateSelection(); });
    connect(m_deleteAction, &QAction::triggered, m_canvas, &CanvasView::deleteSelection);
    m_pasteAction = action(QStringLiteral("粘贴文字或图片"), QStringLiteral("note"), QKeySequence::Paste);
    connect(m_pasteAction, &QAction::triggered, this, &MainWindow::pasteFromClipboard);
    QAction *find = action(QStringLiteral("搜索卡片"), QStringLiteral("search"), QKeySequence::Find);
    connect(find, &QAction::triggered, this, [this] { m_search->setFocus(); m_search->selectAll(); });
    QAction *image = action(QStringLiteral("添加图片"), QStringLiteral("image"), QKeySequence(QStringLiteral("Ctrl+I")));
    connect(image, &QAction::triggered, this, &MainWindow::chooseImages);
    QAction *zoomIn = action(QStringLiteral("放大"), QStringLiteral("plus"), QKeySequence(QStringLiteral("Ctrl+=")));
    zoomIn->setShortcuts({QKeySequence(QStringLiteral("Ctrl+=")), QKeySequence(QStringLiteral("Ctrl++"))});
    connect(zoomIn, &QAction::triggered, m_canvas, &CanvasView::zoomIn);
    QAction *zoomOut = action(QStringLiteral("缩小"), QStringLiteral("minus"), QKeySequence(QStringLiteral("Ctrl+-")));
    connect(zoomOut, &QAction::triggered, m_canvas, &CanvasView::zoomOut);
    QAction *resetZoom = action(QStringLiteral("100% 显示"), QStringLiteral("fit"), QKeySequence(QStringLiteral("Ctrl+0")));
    connect(resetZoom, &QAction::triggered, m_canvas, &CanvasView::resetZoom);
    QAction *help = action(QStringLiteral("操作指南"), QStringLiteral("help"), QKeySequence::HelpContents);
    connect(help, &QAction::triggered, this, &MainWindow::showHelp);
}

void MainWindow::createMenus()
{
    m_themeMenu = new QMenu(QStringLiteral("界面主题"), this);
    QActionGroup *themeGroup = new QActionGroup(this);
    themeGroup->setExclusive(true);
    for (const QString &id : UiTheme::themeIds()) {
        const ThemePalette theme = UiTheme::palette(id);
        QAction *action = m_themeMenu->addAction(theme.name);
        action->setCheckable(true);
        action->setData(id);
        action->setChecked(id == UiTheme::current().id);
        QPixmap swatch(28, 28);
        swatch.fill(Qt::transparent);
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(theme.panelBorder, 1.5));
        painter.setBrush(theme.canvas);
        painter.drawRoundedRect(QRectF(2, 2, 24, 24), 6, 6);
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme.accent);
        painter.drawEllipse(QPointF(14, 14), 5, 5);
        painter.end();
        action->setIcon(QIcon(swatch));
        themeGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, id] { applyTheme(id, true); });
    }

    m_fileMenu = new QMenu(this);
    m_fileMenu->addAction(m_newAction);
    m_fileMenu->addAction(m_openAction);
    m_recentMenu = m_fileMenu->addMenu(QStringLiteral("最近打开"));
    connect(m_recentMenu, &QMenu::aboutToShow, this, &MainWindow::updateRecentMenu);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_saveAction);
    m_fileMenu->addAction(m_saveAsAction);
    m_fileMenu->addAction(m_exportAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_duplicateAction);
    m_fileMenu->addAction(m_deleteAction);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(QStringLiteral("打开灵感示例"), this, [this] { newBoard(true); });
    m_fileMenu->addMenu(m_themeMenu);
    m_fileMenu->addAction(QStringLiteral("操作指南与快捷键"), this, &MainWindow::showHelp);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(QStringLiteral("退出 MindCanvas"), this, &QWidget::close);
}

void MainWindow::initializeSession()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (directory.isEmpty() || !QDir().mkpath(directory)) {
        m_sessionEnabled = false;
        showHint(QStringLiteral("无法创建恢复目录，请使用 Ctrl+S 手动保存。"));
        m_canvas->fitContent();
        return;
    }
    m_sessionLock = new QLockFile(directory + QStringLiteral("/session.lock"));
    if (!m_sessionLock->tryLock(0)) {
        m_sessionEnabled = false;
        showHint(QStringLiteral("另一个窗口正在管理恢复副本。本窗口请使用 Ctrl+S 保存。"));
        m_canvas->fitContent();
        return;
    }
    m_recoveryPath = directory + QStringLiteral("/recovery.mindcanvas");
    QSettings settings;
    const QString savedTheme = settings.value(QStringLiteral("ui/theme")).toString();
    if (!savedTheme.isEmpty() && savedTheme != UiTheme::current().id)
        applyTheme(savedTheme, false);
    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) restoreGeometry(geometry);
    m_restoring = true;
    bool recovered = false;
    if (m_skipSessionRestore && QFileInfo::exists(m_recoveryPath)) {
        const QString backup = directory + QStringLiteral("/recovery-preserved-") + QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".mindcanvas");
        if (QFile::copy(m_recoveryPath, backup)) {
            clearRecovery();
            showHint(QStringLiteral("上次未保存的副本已保留在恢复目录，未被当前文件覆盖。"));
        } else {
            m_sessionEnabled = false;
            showHint(QStringLiteral("为保留上次恢复副本，本窗口请使用 Ctrl+S 手动保存。"));
        }
    }
    if (!m_skipSessionRestore && QFileInfo::exists(m_recoveryPath)) {
        QMessageBox question(QMessageBox::Question, QStringLiteral("找回上次的灵感"),
                             QStringLiteral("发现尚未保存的本地恢复副本，是否恢复？\n恢复后请按 Ctrl+S 保存为白板文件。"),
                             QMessageBox::Yes | QMessageBox::No, this);
        question.setButtonText(QMessageBox::Yes, QStringLiteral("恢复白板"));
        question.setButtonText(QMessageBox::No, QStringLiteral("丢弃副本"));
        question.setDefaultButton(QMessageBox::Yes);
        if (question.exec() == QMessageBox::Yes) {
            QString error;
            recovered = m_document->restoreRecovery(m_recoveryPath, &error);
            m_hasRecovery = recovered;
            if (!recovered) {
                const QString backup = directory + QStringLiteral("/recovery-unreadable-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss")) + QStringLiteral(".mindcanvas");
                if (QFile::copy(m_recoveryPath, backup)) clearRecovery();
                else m_sessionEnabled = false;
                showError(QStringLiteral("无法读取恢复副本"), error + QStringLiteral("\n原副本已保留，未覆盖任何白板文件。"));
            }
        } else clearRecovery();
    }
    if (!recovered && !m_skipSessionRestore) {
        const QString last = settings.value(QStringLiteral("files/last")).toString();
        if (!last.isEmpty() && QFileInfo::exists(last)) {
            QString error;
            if (m_document->load(last, &error)) m_lastSavedModification = QFileInfo(last).lastModified();
            else showHint(QStringLiteral("上次的白板未能打开，已显示示例。"));
        }
    }
    m_restoring = false;
    updateDocumentUi();
    m_canvas->fitContent();
    if (recovered) showHint(QStringLiteral("已找回未保存的灵感。按 Ctrl+S 将它保存为文件。"));
    m_canvas->setFocus();
}

bool MainWindow::loadInitialFile(const QString &path)
{
    m_skipSessionRestore = true;
    m_restoring = true;
    QString error;
    const bool loaded = m_document->load(path, &error);
    m_restoring = false;
    if (!loaded) { showError(QStringLiteral("打开失败"), error); return false; }
    m_lastSavedModification = QFileInfo(path).lastModified();
    recordRecentFile(path);
    return true;
}

bool MainWindow::confirmReplace()
{
    if (!m_document->isModified()) return true;
    QMessageBox question(QMessageBox::Question, QStringLiteral("保存这份灵感？"),
                         QStringLiteral("当前白板还有未保存的修改。"),
                         QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    question.setButtonText(QMessageBox::Save, QStringLiteral("保存"));
    question.setButtonText(QMessageBox::Discard, QStringLiteral("不保存"));
    question.setButtonText(QMessageBox::Cancel, QStringLiteral("取消"));
    question.setDefaultButton(QMessageBox::Save);
    const int answer = question.exec();
    if (answer == QMessageBox::Save) return saveBoard();
    return answer == QMessageBox::Discard;
}

void MainWindow::newBoard(bool withExample)
{
    if (!confirmReplace()) return;
    m_autoSaveTimer.stop();
    m_maxAutoSaveTimer.stop();
    clearRecovery();
    m_restoring = true;
    m_document->newBoard(withExample);
    m_restoring = false;
    m_lastSavedModification = QDateTime();
    m_autoSaveFailed = false;
    if (m_sessionEnabled) QSettings().remove(QStringLiteral("files/last"));
    m_canvas->setTool(CanvasView::SelectTool);
    m_canvas->setFocus();
    showHint(withExample ? QStringLiteral("这是你的灵感练习场，所有卡片都可以自由编辑。") : QStringLiteral("新的空白，新的可能。双击画布开始吧。"));
}

void MainWindow::openBoard(const QString &requestedPath)
{
    QString path = requestedPath;
    if (path.isEmpty()) path = QFileDialog::getOpenFileName(this, QStringLiteral("打开灵感白板"), defaultDirectory(), boardFilter());
    if (path.isEmpty() || !confirmReplace()) return;
    QString error;
    m_restoring = true;
    const bool loaded = m_document->load(path, &error);
    m_restoring = false;
    if (!loaded) { showError(QStringLiteral("打开失败"), error); return; }
    m_autoSaveTimer.stop();
    m_maxAutoSaveTimer.stop();
    clearRecovery();
    m_lastSavedModification = QFileInfo(path).lastModified();
    m_autoSaveFailed = false;
    recordRecentFile(path);
    updateSaveStatus();
    m_canvas->setFocus();
    showHint(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
}

bool MainWindow::saveBoard(bool saveAs)
{
    m_document->setTitle(m_boardTitle->text());
    QString path = m_document->filePath();
    if (!saveAs && !path.isEmpty() && m_lastSavedModification.isValid()) {
        const QFileInfo file(path);
        if (!file.exists() || file.lastModified() != m_lastSavedModification) {
            QMessageBox question(QMessageBox::Warning, QStringLiteral("文件在外部发生了变化"),
                                 QStringLiteral("此白板文件已被其他程序修改或移走。为保护原文件，建议另存为一份新文件。"),
                                 QMessageBox::Save | QMessageBox::Yes | QMessageBox::Cancel, this);
            question.setButtonText(QMessageBox::Save, QStringLiteral("另存为"));
            question.setButtonText(QMessageBox::Yes, QStringLiteral("仍然覆盖"));
            question.setButtonText(QMessageBox::Cancel, QStringLiteral("取消"));
            question.setDefaultButton(QMessageBox::Save);
            const int result = question.exec();
            if (result == QMessageBox::Cancel) return false;
            saveAs = result == QMessageBox::Save;
        }
    }
    if (saveAs || path.isEmpty()) {
        const QString initial = path.isEmpty() ? defaultDirectory() + QStringLiteral("/我的灵感.mindcanvas") : path;
        path = chooseSavePath(this, QStringLiteral("保存灵感白板"), initial, boardFilter(), QStringLiteral("mindcanvas"));
        if (path.isEmpty()) return false;
    }
    QString error;
    if (!m_document->save(path, &error)) { showError(QStringLiteral("保存失败"), error); return false; }
    m_lastSavedModification = QFileInfo(path).lastModified();
    m_autoSaveTimer.stop();
    m_maxAutoSaveTimer.stop();
    m_autoSaveFailed = false;
    clearRecovery();
    recordRecentFile(path);
    updateSaveStatus();
    showHint(QStringLiteral("已保存到 %1").arg(QDir::toNativeSeparators(path)));
    return true;
}

void MainWindow::autoSave()
{
    if (m_closing) return;
    m_autoSaveTimer.stop();
    m_maxAutoSaveTimer.stop();
    if (!m_sessionEnabled || m_recoveryPath.isEmpty() || m_restoring) return;
    if (QApplication::activeModalWidget()) {
        m_autoSaveTimer.start();
        return;
    }
    if (!m_document->isModified()) { clearRecovery(); updateSaveStatus(); return; }
    QString error;
    if (!m_document->writeRecovery(m_recoveryPath, &error)) {
        m_autoSaveFailed = true;
        showHint(QStringLiteral("自动恢复副本写入失败，请按 Ctrl+S：%1").arg(error));
        updateSaveStatus();
        return;
    }
    m_hasRecovery = true;
    m_autoSaveFailed = false;
    const QString path = m_document->filePath();
    if (!path.isEmpty()) {
        const QFileInfo file(path);
        if (file.exists() && m_lastSavedModification.isValid() && file.lastModified() == m_lastSavedModification) {
            if (m_document->save(path, &error)) {
                m_lastSavedModification = QFileInfo(path).lastModified();
                clearRecovery();
            } else {
                m_autoSaveFailed = true;
                showHint(QStringLiteral("原文件暂时无法保存，恢复副本已保留。请按 Ctrl+Shift+S 另存。"));
            }
        } else {
            showHint(QStringLiteral("原文件在外部发生变化。恢复副本已保留，按 Ctrl+S 选择处理方式。"));
        }
    }
    updateSaveStatus();
}

void MainWindow::clearRecovery()
{
    if (m_sessionEnabled && !m_recoveryPath.isEmpty() && QFileInfo::exists(m_recoveryPath)) QFile::remove(m_recoveryPath);
    m_hasRecovery = false;
}

void MainWindow::recordRecentFile(const QString &path)
{
    if (!m_sessionEnabled) return;
    QSettings settings;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    QStringList files = settings.value(QStringLiteral("files/recent")).toStringList();
    files.removeAll(absolute);
    files.prepend(absolute);
    while (files.size() > 8) files.removeLast();
    settings.setValue(QStringLiteral("files/recent"), files);
    settings.setValue(QStringLiteral("files/last"), absolute);
}

void MainWindow::updateRecentMenu()
{
    m_recentMenu->clear();
    const QStringList files = m_sessionEnabled ? QSettings().value(QStringLiteral("files/recent")).toStringList() : QStringList();
    for (const QString &path : files) {
        QAction *action = m_recentMenu->addAction(QFileInfo(path).fileName());
        action->setToolTip(path);
        action->setEnabled(QFileInfo::exists(path));
        connect(action, &QAction::triggered, this, [this, path] { openBoard(path); });
    }
    if (files.isEmpty()) m_recentMenu->addAction(QStringLiteral("还没有最近打开的白板"))->setEnabled(false);
}

void MainWindow::createNote(const QPointF &position)
{
    m_canvas->setTool(CanvasView::SelectTool);
    const QPointF clamped(qBound(-47800.0, position.x(), 47800.0), qBound(-47800.0, position.y(), 47800.0));
    const QString id = m_document->addNote(clamped, m_noteColor);
    if (id.isEmpty()) { showHint(QStringLiteral("无法添加便签，当前白板最多支持 1000 张卡片。")); return; }
    m_canvas->selectNodes(QStringList() << id);
    editNode(id);
}

void MainWindow::editNode(const QString &id)
{
    const BoardNode *node = m_document->node(id);
    if (!node) return;
    // 便签使用嵌套画布编辑器；独立图片卡继续使用简单元数据编辑。
    if (node->kind == QStringLiteral("note")) {
        NoteStudio studio(*node, this);
        if (studio.exec() == QDialog::Accepted) {
            BoardNode updated = studio.editedNode();
            updated.text = node->text;
            m_document->updateNode(updated);
        }
    } else {
        NodeEditor editor(*node, this);
        if (editor.exec() == QDialog::Accepted) m_document->updateNode(editor.editedNode());
    }
    m_canvas->setFocus();
}

void MainWindow::chooseImages()
{
    const QStringList paths = QFileDialog::getOpenFileNames(this, QStringLiteral("收集视觉灵感"), defaultDirectory(),
                                                           QStringLiteral("图片 (*.png *.jpg *.jpeg *.webp *.bmp);;所有文件 (*)"));
    importImages(paths, m_canvas->viewportCenter() - QPointF(140, 135));
}

void MainWindow::importImages(const QStringList &paths, const QPointF &position)
{
    if (paths.isEmpty()) return;
    QStringList added, failures;
    QPointF point = position;
    for (const QString &path : paths) {
        if (added.size() >= 20) { failures << QStringLiteral("一次最多导入 20 张图片"); break; }
        const QFileInfo info(path);
        if (!info.isFile() || info.size() > 20 * 1024 * 1024) { failures << info.fileName() + QStringLiteral("：文件无效或超过 20 MB"); continue; }
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (!size.isValid() || size.width() > 8192 || size.height() > 8192 || qint64(size.width()) * size.height() > 32000000) {
            failures << info.fileName() + QStringLiteral("：图片分辨率无效或过大"); continue;
        }
        if (size.width() > 1600 || size.height() > 1600) reader.setScaledSize(size.scaled(1600, 1600, Qt::KeepAspectRatio));
        const QImage image = reader.read();
        if (image.isNull()) { failures << info.fileName() + QStringLiteral("：") + reader.errorString(); continue; }
        point.setX(qBound(-47800.0, point.x(), 47800.0));
        point.setY(qBound(-47800.0, point.y(), 47800.0));
        const QString id = m_document->addImage(point, image, info.completeBaseName().left(100));
        if (id.isEmpty()) { failures << info.fileName() + QStringLiteral("：已达到白板图片或卡片容量上限"); continue; }
        added << id;
        point += QPointF(38, 38);
    }
    if (!added.isEmpty()) {
        m_canvas->selectNodes(added);
        m_canvas->setFocus();
        showHint(QStringLiteral("已添加 %1 张图片，图片会随白板一起保存。" ).arg(added.size()));
    }
    if (!failures.isEmpty()) showError(QStringLiteral("部分图片未能导入"), failures.join(QLatin1Char('\n')));
}

void MainWindow::pasteFromClipboard()
{
    if (QLineEdit *line = qobject_cast<QLineEdit *>(QApplication::focusWidget())) { line->paste(); return; }
    if (QTextEdit *text = qobject_cast<QTextEdit *>(QApplication::focusWidget())) { text->paste(); return; }
    const QMimeData *mime = QApplication::clipboard()->mimeData();
    if (!mime) return;
    const QPointF point = m_canvas->viewportCenter() - QPointF(130, 110);
    if (mime->hasUrls()) {
        QStringList paths;
        for (const QUrl &url : mime->urls()) if (url.isLocalFile()) paths << url.toLocalFile();
        if (!paths.isEmpty()) { importImages(paths, point); return; }
    }
    if (mime->hasImage()) {
        const QImage image = QApplication::clipboard()->image();
        const QString id = m_document->addImage(point, image, QStringLiteral("剪贴板中的灵感"));
        if (!id.isEmpty()) m_canvas->selectNodes(QStringList() << id);
        else showHint(QStringLiteral("图片无效或超过白板容量限制。"));
    } else if (mime->hasText() && !mime->text().trimmed().isEmpty()) {
        const QString text = mime->text();
        if (text.size() > 20000) { showError(QStringLiteral("文字过长"), QStringLiteral("一张便签最多支持 20000 字，请分段粘贴。")); return; }
        m_document->undoStack()->beginMacro(QStringLiteral("粘贴文字"));
        const QString id = m_document->addNote(point, m_noteColor);
        if (!id.isEmpty()) {
            BoardNode node = *m_document->node(id);
            node.title = text.section(QLatin1Char('\n'), 0, 0).left(40);
            node.text = text;
            m_document->updateNode(node);
        }
        m_document->undoStack()->endMacro();
        if (!id.isEmpty()) m_canvas->selectNodes(QStringList() << id);
    }
    m_canvas->setFocus();
}

void MainWindow::exportPng()
{
    QString error;
    const QImage image = m_canvas->renderBoard(&error);
    if (image.isNull()) { showError(QStringLiteral("无法导出"), error); return; }
    const QString path = chooseSavePath(this, QStringLiteral("导出整个白板"), defaultDirectory() + QStringLiteral("/我的灵感.png"),
                                        QStringLiteral("PNG 图片 (*.png)"), QStringLiteral("png"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) {
        showError(QStringLiteral("导出失败"), file.errorString()); return;
    }
    showHint(QStringLiteral("已导出 %1 × %2 像素的完整白板。" ).arg(image.width()).arg(image.height()));
}

void MainWindow::showHelp()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("MindCanvas · 操作指南"));
    dialog.resize(570, 650);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 22, 24, 22);
    QTextBrowser *text = new QTextBrowser;
    text->setOpenExternalLinks(false);
    text->setStyleSheet(QStringLiteral("QTextBrowser { border: none; background: transparent; }"));
    text->setHtml(QStringLiteral(
        "<h1 style='color:#c1ceff;'>给灵感，一个自由生长的地方。</h1>"
        "<p style='color:#9aa8bf;'>把文字、视觉和它们之间的联系放到同一张画布上。</p>"
        "<h3>开始创作</h3><p>双击空白处添加便签；双击卡片编辑。拖动卡片整理布局，按住 Ctrl 点击多选，拖动空白框选。"
        "按 C 或点击连接工具，再依次点击两张卡片即可连接。选中卡片后点击左侧调色板更换颜色。</p>"
        "<h3>图片与搜索</h3><p>将图片文件拖入画布，或使用 Ctrl+I 导入。Ctrl+V 可粘贴图片或文字。"
        "搜索会匹配标题、内容和标签，按 Enter 依次定位结果。长便签的完整内容请双击查看。</p>"
        "<h3>常用快捷键</h3>"
        "<table cellspacing='9'><tr><td>V / H / C</td><td>选择 / 平移 / 连接</td></tr>"
        "<tr><td>N / Enter</td><td>新便签 / 编辑选中卡片</td></tr>"
        "<tr><td>空格 + 拖动 / 鼠标中键</td><td>临时平移画布</td></tr>"
        "<tr><td>滚轮 / Ctrl + 加减号</td><td>缩放画布</td></tr>"
        "<tr><td>F / Ctrl+0</td><td>适应全部内容 / 100%</td></tr>"
        "<tr><td>Ctrl+Z / Ctrl+Shift+Z</td><td>撤销 / 重做（也支持 Ctrl+Y）</td></tr>"
        "<tr><td>Ctrl+A / Ctrl+D / Delete</td><td>全选 / 复制卡片 / 删除</td></tr>"
        "<tr><td>Ctrl+F / Esc</td><td>搜索 / 退出连接并取消选择</td></tr>"
        "<tr><td>Ctrl+N / Ctrl+O</td><td>新白板 / 打开文件</td></tr>"
        "<tr><td>Ctrl+S / Ctrl+Shift+S</td><td>保存 / 另存为</td></tr>"
        "<tr><td>Ctrl+E / F1</td><td>导出 PNG / 打开本指南</td></tr></table>"
        "<h3>你的数据只留在本地</h3><p>白板以 .mindcanvas 文件保存，图片嵌入其中。图片长边会缩至 1600 像素。"
        "编辑停顿 1.5 秒后自动保存；连续操作时至多每 10 秒保存一次。未命名白板只写恢复副本，首次请按 Ctrl+S 选择文件。"
        "外部文件变化时不会自动覆盖。关闭、新建或打开其他白板前会询问未保存内容。</p>"
        "<p style='color:#99a8bf;'>离线可用 · 不需要账号 · 不上传内容</p>"));
    layout->addWidget(text, 1);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("开始创作"));
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::showError(const QString &title, const QString &error)
{
    QMessageBox box(QMessageBox::Warning, title, error, QMessageBox::Ok, this);
    box.setTextFormat(Qt::PlainText);
    box.setButtonText(QMessageBox::Ok, QStringLiteral("知道了"));
    box.exec();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_closing) { event->accept(); return; }
    if (!confirmReplace()) { event->ignore(); return; }
    m_closing = true;
    m_autoSaveTimer.stop();
    m_maxAutoSaveTimer.stop();
    if (m_sessionEnabled) {
        QSettings settings;
        settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
        if (m_document->filePath().isEmpty()) settings.remove(QStringLiteral("files/last"));
        clearRecovery();
    }
    event->accept();
}
