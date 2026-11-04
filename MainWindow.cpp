#include "MainWindow.h"
#include "BoardDocument.h"
#include "CanvasView.h"
#include "UiTheme.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLockFile>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
QLabel *label(const QString &text, const char *objectName = nullptr)
{
    QLabel *widget = new QLabel(text);
    if (objectName) widget->setObjectName(QString::fromLatin1(objectName));
    return widget;
}
QFrame *separator(bool vertical = false)
{
    QFrame *line = new QFrame;
    line->setObjectName(QStringLiteral("separator"));
    line->setStyleSheet(QStringLiteral("background: %1; border: none;").arg(UiTheme::current().panelBorder.name()));
    if (vertical) line->setFixedSize(1, 23);
    else line->setFixedHeight(1);
    return line;
}
QToolButton *toolButton(const QString &iconName, const QString &tip, const QString &name = QString())
{
    QToolButton *button = new QToolButton;
    button->setIcon(UiTheme::icon(iconName));
    button->setProperty("themedIcon", iconName);
    button->setIconSize(QSize(21, 21));
    button->setFixedSize(38, 36);
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    button->setObjectName(name);
    return button;
}
}

MainWindow::MainWindow(QWidget *parent, bool restoreSession)
    : QMainWindow(parent), m_document(new BoardDocument(this)), m_sessionEnabled(restoreSession)
{
    setObjectName(QStringLiteral("mindCanvasWindow"));
    setWindowIcon(UiTheme::applicationIcon());
    setMinimumSize(1050, 700);
    resize(1440, 900);
    m_canvas = new CanvasView(m_document, this);
    createActions();
    createMenus();
    buildInterface();
    m_autoSaveTimer.setSingleShot(true);
    m_autoSaveTimer.setInterval(1500);
    m_maxAutoSaveTimer.setSingleShot(true);
    m_maxAutoSaveTimer.setInterval(10000);
    m_hintTimer.setSingleShot(true);
    m_hintTimer.setInterval(6000);
    connect(&m_hintTimer, &QTimer::timeout, this, [this] {
        m_hint->setText(QStringLiteral("双击新建便签  ·  滚轮缩放  ·  空格 + 拖动平移"));
    });
    connect(&m_autoSaveTimer, &QTimer::timeout, this, &MainWindow::autoSave);
    connect(&m_maxAutoSaveTimer, &QTimer::timeout, this, &MainWindow::autoSave);
    connect(m_document, &BoardDocument::changed, this, [this] {
        updateDocumentUi();
        if (!m_restoring && m_sessionEnabled) {
            m_hasRecovery = false;
            m_autoSaveTimer.start();
            if (!m_maxAutoSaveTimer.isActive()) m_maxAutoSaveTimer.start();
        }
    });
    connect(m_document, &BoardDocument::modifiedChanged, this, &MainWindow::updateSaveStatus);
    connect(m_document, &BoardDocument::filePathChanged, this, &MainWindow::updateSaveStatus);
    connect(m_document, &BoardDocument::boardReplaced, this, [this] {
        m_search->clear();
        m_boardTitle->setText(m_document->state().title);
        QTimer::singleShot(0, m_canvas, &CanvasView::fitContent);
    });
    connect(m_canvas, &CanvasView::createNoteRequested, this, &MainWindow::createNote);
    connect(m_canvas, &CanvasView::editNodeRequested, this, &MainWindow::editNode);
    connect(m_canvas, &CanvasView::importImagesRequested, this, &MainWindow::importImages);
    connect(m_canvas, &CanvasView::selectionInfoChanged, this, &MainWindow::updateSelectionUi);
    connect(m_canvas, &CanvasView::hintRequested, this, &MainWindow::showHint);
    connect(m_canvas, &CanvasView::zoomChanged, this, [this](qreal value) {
        m_zoomLabel->setText(QStringLiteral("%1%").arg(qRound(value * 100)));
    });
    connect(m_canvas, &CanvasView::toolChanged, this, [this](CanvasView::Tool tool) {
        m_selectTool->setChecked(tool == CanvasView::SelectTool);
        m_handTool->setChecked(tool == CanvasView::HandTool);
        m_connectTool->setChecked(tool == CanvasView::ConnectTool);
    });
    connect(m_canvas, &CanvasView::searchResultsChanged, this, [this](int count) {
        const QString query = m_search->text().trimmed();
        m_searchCount->setText(query.isEmpty() ? QString() : QStringLiteral("%1 个结果").arg(count));
        const QStringList matches = m_canvas->searchResults();
        for (int i = 0; i < m_nodeList->count(); ++i) {
            QListWidgetItem *item = m_nodeList->item(i);
            item->setHidden(!query.isEmpty() && !matches.contains(item->data(Qt::UserRole).toString()));
        }
    });
    connect(m_search, &QLineEdit::textChanged, m_canvas, &CanvasView::setSearchQuery);
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        const QStringList results = m_canvas->searchResults();
        if (results.isEmpty()) { showHint(QStringLiteral("没有匹配的卡片，试试其他关键词。")); return; }
        const QStringList selected = m_canvas->selectedNodeIds();
        const int index = selected.isEmpty() ? -1 : results.indexOf(selected.first());
        m_canvas->focusNode(results.at((index + 1) % results.size()));
    });
    connect(m_boardTitle, &QLineEdit::editingFinished, this, [this] { m_document->setTitle(m_boardTitle->text()); });
    connect(m_nodeList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!m_updatingList) m_canvas->focusNode(item->data(Qt::UserRole).toString());
    });
    connect(m_nodeList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        editNode(item->data(Qt::UserRole).toString());
    });
    m_restoring = true;
    m_document->newBoard(true);
    m_restoring = false;
    updateDocumentUi();
    if (m_sessionEnabled) QTimer::singleShot(0, this, &MainWindow::initializeSession);
    else QTimer::singleShot(0, this, [this] { m_canvas->fitContent(); m_canvas->setFocus(); });
}

MainWindow::~MainWindow()
{
    m_closing = true;
    m_autoSaveTimer.stop();
    m_maxAutoSaveTimer.stop();
    m_hintTimer.stop();
    m_canvas->disconnect(this);
    m_document->disconnect(this);
    if (m_sessionLock && m_sessionLock->isLocked()) m_sessionLock->unlock();
    delete m_sessionLock;
}
BoardDocument *MainWindow::document() const { return m_document; }
CanvasView *MainWindow::canvas() const { return m_canvas; }

void MainWindow::buildInterface()
{
    QWidget *root = new QWidget;
    QVBoxLayout *rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    setCentralWidget(root);

    QFrame *header = new QFrame;
    header->setObjectName(QStringLiteral("header"));
    header->setFixedHeight(84);
    QHBoxLayout *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(23, 15, 23, 15);
    headerLayout->setSpacing(12);
    QLabel *logo = new QLabel;
    logo->setPixmap(UiTheme::applicationIcon().pixmap(38, 38));
    logo->setFixedSize(38, 38);
    headerLayout->addWidget(logo);
    QVBoxLayout *brand = new QVBoxLayout;
    brand->setSpacing(0);
    brand->addWidget(label(QStringLiteral("MindCanvas"), "brand"));
    brand->addWidget(label(QStringLiteral("灵感白板  /  THINK FREELY"), "muted"));
    headerLayout->addLayout(brand);
    headerLayout->addSpacing(16);
    headerLayout->addWidget(separator(true));
    headerLayout->addSpacing(6);
    QVBoxLayout *titleBox = new QVBoxLayout;
    titleBox->setSpacing(3);
    m_boardTitle = new QLineEdit;
    m_boardTitle->setObjectName(QStringLiteral("boardTitle"));
    m_boardTitle->setMaxLength(200);
    m_boardTitle->setMinimumWidth(200);
    m_boardTitle->setToolTip(QStringLiteral("点击重命名白板"));
    titleBox->addWidget(m_boardTitle);
    titleBox->addWidget(label(QStringLiteral("个人空间    /    自由画布"), "muted"));
    headerLayout->addLayout(titleBox, 1);
    m_saveStatus = label(QStringLiteral("本地优先"), "saveStatus");
    m_saveStatus->setMinimumWidth(114);
    headerLayout->addWidget(m_saveStatus);
    QPushButton *saveButton = new QPushButton(UiTheme::icon(QStringLiteral("save"), UiTheme::current().accentText), QStringLiteral("保存白板"));
    saveButton->setObjectName(QStringLiteral("primary"));
    saveButton->setProperty("themedIcon", QStringLiteral("save"));
    saveButton->setProperty("themedIconRole", QStringLiteral("accentText"));
    saveButton->setToolTip(QStringLiteral("保存白板  Ctrl+S"));
    connect(saveButton, &QPushButton::clicked, this, [this] { saveBoard(); });
    headerLayout->addWidget(saveButton);
    QToolButton *themeButton = toolButton(QStringLiteral("palette"), QStringLiteral("切换界面主题"), QStringLiteral("themeButton"));
    themeButton->setMenu(m_themeMenu);
    themeButton->setPopupMode(QToolButton::InstantPopup);
    headerLayout->addWidget(themeButton);
    QToolButton *more = toolButton(QStringLiteral("more"), QStringLiteral("文件与更多操作"), QStringLiteral("fileMenuButton"));
    more->setMenu(m_fileMenu);
    more->setPopupMode(QToolButton::InstantPopup);
    headerLayout->addWidget(more);
    rootLayout->addWidget(header);

    QHBoxLayout *body = new QHBoxLayout;
    body->setSpacing(0);
    body->setContentsMargins(0, 0, 0, 0);
    rootLayout->addLayout(body, 1);
    QScrollArea *sideScroll = new QScrollArea;
    sideScroll->setObjectName(QStringLiteral("sidebarScroll"));
    sideScroll->setFixedWidth(232);
    sideScroll->setWidgetResizable(true);
    sideScroll->setFrameShape(QFrame::NoFrame);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QFrame *sidebar = new QFrame;
    sidebar->setObjectName(QStringLiteral("sidebar"));
    QVBoxLayout *side = new QVBoxLayout(sidebar);
    side->setSizeConstraint(QLayout::SetMinimumSize);
    side->setContentsMargins(17, 15, 16, 12);
    side->setSpacing(8);
    QHBoxLayout *spaceHeading = new QHBoxLayout;
    spaceHeading->addWidget(label(QStringLiteral("我的工作空间"), "section"));
    spaceHeading->addStretch();
    QToolButton *newButton = toolButton(QStringLiteral("plus"), QStringLiteral("新建空白板  Ctrl+N"), QStringLiteral("newBoardButton"));
    newButton->setFixedSize(25, 25);
    newButton->setIconSize(QSize(16, 16));
    newButton->setStyleSheet(QStringLiteral("QToolButton { padding: 2px; }"));
    connect(newButton, &QToolButton::clicked, this, [this] { newBoard(); });
    spaceHeading->addWidget(newButton);
    side->addLayout(spaceHeading);
    QFrame *boardTile = new QFrame;
    boardTile->setObjectName(QStringLiteral("boardTile"));
    QVBoxLayout *tile = new QVBoxLayout(boardTile);
    tile->setContentsMargins(13, 13, 13, 13);
    tile->setSpacing(7);
    QHBoxLayout *tileTop = new QHBoxLayout;
    QLabel *gridIcon = new QLabel;
    gridIcon->setPixmap(UiTheme::icon(QStringLiteral("grid"), UiTheme::current().accent).pixmap(19, 19));
    gridIcon->setObjectName(QStringLiteral("gridIcon"));
    tileTop->addWidget(gridIcon);
    tileTop->addWidget(label(QStringLiteral("当前白板"), "subheading"));
    tileTop->addStretch();
    tileTop->addWidget(label(QStringLiteral("LOCAL"), "muted"));
    tile->addLayout(tileTop);
    m_boardName = label(QString(), "muted");
    tile->addWidget(m_boardName);
    side->addWidget(boardTile);
    QPushButton *openButton = new QPushButton(UiTheme::icon(QStringLiteral("folder")), QStringLiteral("打开本地白板"));
    openButton->setProperty("themedIcon", QStringLiteral("folder"));
    openButton->setObjectName(QStringLiteral("openBoardButton"));
    openButton->setStyleSheet(QStringLiteral("text-align: left; padding-left: 10px;"));
    connect(openButton, &QPushButton::clicked, this, [this] { openBoard(); });
    side->addWidget(openButton);
    side->addSpacing(2);
    side->addWidget(separator());
    QHBoxLayout *nodeHeading = new QHBoxLayout;
    nodeHeading->addWidget(label(QStringLiteral("画布内容"), "section"));
    nodeHeading->addStretch();
    m_cardCount = label(QStringLiteral("0"), "muted");
    nodeHeading->addWidget(m_cardCount);
    side->addLayout(nodeHeading);
    m_nodeList = new QListWidget;
    m_nodeList->setObjectName(QStringLiteral("nodeList"));
    m_nodeList->setIconSize(QSize(16, 16));
    m_nodeList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nodeList->setMinimumHeight(120);
    m_nodeList->setMaximumHeight(215);
    m_nodeList->setTextElideMode(Qt::ElideRight);
    side->addWidget(m_nodeList, 1);
    side->addWidget(label(QStringLiteral("灵感调色板"), "section"));
    QHBoxLayout *palette = new QHBoxLayout;
    palette->setSpacing(9);
    QButtonGroup *colors = new QButtonGroup(this);
    int index = 0;
    for (const QColor &color : UiTheme::noteColors()) {
        QPushButton *button = new QPushButton;
        button->setFixedSize(28, 28);
        button->setCheckable(true);
        button->setChecked(index == 0);
        button->setToolTip(QStringLiteral("为选中便签更换颜色；也用于新便签"));
        button->setAccessibleName(QStringLiteral("便签颜色 %1").arg(++index));
        button->setProperty("swatchColor", color);
        button->setStyleSheet(QStringLiteral("QPushButton {background:%1; border:3px solid %2; border-radius:14px; padding:0;} QPushButton:checked {border-color:%3;} QPushButton:hover {border-color:%4;}").arg(color.name(), UiTheme::current().panel.name(), UiTheme::current().accent.name(), UiTheme::current().hoverBorder.name()));
        colors->addButton(button);
        palette->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, color] {
            m_noteColor = color;
            const QStringList selected = m_canvas->selectedNodeIds();
            QVector<BoardNode> updates;
            for (const QString &id : selected) {
                const BoardNode *node = m_document->node(id);
                if (node && node->kind == QStringLiteral("note") && node->color != color) {
                    BoardNode updated = *node;
                    updated.color = color;
                    updates.append(updated);
                }
            }
            if (!updates.isEmpty()) {
                m_document->undoStack()->beginMacro(QStringLiteral("更换便签颜色"));
                for (const BoardNode &node : updates) m_document->updateNode(node);
                m_document->undoStack()->endMacro();
            }
        });
    }
    palette->addStretch();
    side->addLayout(palette);
    side->addSpacing(4);
    side->addWidget(label(QStringLiteral("画布导航"), "section"));
    side->addWidget(new CanvasMiniMap(m_canvas));
    m_sidebarStats = label(QStringLiteral("0 张卡片 · 0 条连接"), "muted");
    side->addWidget(m_sidebarStats);
    QToolButton *help = new QToolButton;
    help->setIcon(UiTheme::icon(QStringLiteral("help")));
    help->setProperty("themedIcon", QStringLiteral("help"));
    help->setText(QStringLiteral("操作指南与快捷键"));
    help->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    help->setObjectName(QStringLiteral("helpButton"));
    connect(help, &QToolButton::clicked, this, &MainWindow::showHelp);
    side->addWidget(help, 0, Qt::AlignLeft);
    sideScroll->setWidget(sidebar);
    body->addWidget(sideScroll);

    QVBoxLayout *workspace = new QVBoxLayout;
    workspace->setContentsMargins(0, 0, 0, 0);
    workspace->setSpacing(0);
    body->addLayout(workspace, 1);
    QFrame *toolbar = new QFrame;
    toolbar->setObjectName(QStringLiteral("toolbar"));
    toolbar->setFixedHeight(59);
    QHBoxLayout *tools = new QHBoxLayout(toolbar);
    tools->setContentsMargins(16, 10, 18, 10);
    tools->setSpacing(5);
    m_selectTool = toolButton(QStringLiteral("select"), QStringLiteral("选择 / 框选   V"), QStringLiteral("selectTool"));
    m_handTool = toolButton(QStringLiteral("hand"), QStringLiteral("移动画布   H / 空格"), QStringLiteral("handTool"));
    m_connectTool = toolButton(QStringLiteral("connect"), QStringLiteral("依次点击两张卡片连接   C"), QStringLiteral("connectTool"));
    QButtonGroup *toolGroup = new QButtonGroup(this);
    toolGroup->setExclusive(true);
    for (QToolButton *button : {m_selectTool, m_handTool, m_connectTool}) { button->setCheckable(true); toolGroup->addButton(button); }
    m_selectTool->setChecked(true);
    connect(m_selectTool, &QToolButton::clicked, this, [this] { m_canvas->setTool(CanvasView::SelectTool); m_canvas->setFocus(); });
    connect(m_handTool, &QToolButton::clicked, this, [this] { m_canvas->setTool(CanvasView::HandTool); m_canvas->setFocus(); });
    connect(m_connectTool, &QToolButton::clicked, this, [this] { m_canvas->setTool(CanvasView::ConnectTool); m_canvas->setFocus(); });
    tools->addWidget(m_selectTool);
    tools->addWidget(m_handTool);
    tools->addWidget(m_connectTool);
    tools->addSpacing(6);
    tools->addWidget(separator(true));
    tools->addSpacing(6);
    QToolButton *addNote = toolButton(QStringLiteral("note"), QStringLiteral("添加便签   N"), QStringLiteral("addNoteButton"));
    addNote->setText(QStringLiteral("便签"));
    addNote->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    addNote->setFixedWidth(76);
    connect(addNote, &QToolButton::clicked, this, [this] { createNote(m_canvas->viewportCenter() - QPointF(130, 110)); });
    tools->addWidget(addNote);
    QToolButton *addImage = toolButton(QStringLiteral("image"), QStringLiteral("添加图片   Ctrl+I"), QStringLiteral("addImageButton"));
    addImage->setText(QStringLiteral("图片"));
    addImage->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    addImage->setFixedWidth(76);
    connect(addImage, &QToolButton::clicked, this, &MainWindow::chooseImages);
    tools->addWidget(addImage);
    tools->addSpacing(6);
    tools->addWidget(separator(true));
    tools->addSpacing(6);
    QToolButton *undo = toolButton(QStringLiteral("undo"), QStringLiteral("撤销   Ctrl+Z"), QStringLiteral("undoButton"));
    undo->setDefaultAction(m_undoAction);
    QToolButton *redo = toolButton(QStringLiteral("redo"), QStringLiteral("重做   Ctrl+Shift+Z"), QStringLiteral("redoButton"));
    redo->setDefaultAction(m_redoAction);
    tools->addWidget(undo);
    tools->addWidget(redo);
    tools->addStretch();
    m_searchCount = label(QString(), "muted");
    tools->addWidget(m_searchCount);
    m_search = new QLineEdit;
    m_search->setObjectName(QStringLiteral("search"));
    m_search->setPlaceholderText(QStringLiteral("搜索灵感…   Ctrl+F"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(195);
    m_search->setFixedHeight(34);
    m_search->addAction(UiTheme::icon(QStringLiteral("search")), QLineEdit::LeadingPosition)->setObjectName(QStringLiteral("searchIconAction"));
    tools->addWidget(m_search);
    workspace->addWidget(toolbar);

    QWidget *canvasArea = new QWidget;
    QGridLayout *layers = new QGridLayout(canvasArea);
    layers->setContentsMargins(0, 0, 0, 0);
    layers->addWidget(m_canvas, 0, 0);
    QWidget *overlay = new QWidget;
    overlay->setAttribute(Qt::WA_TranslucentBackground);
    QHBoxLayout *overlayLayout = new QHBoxLayout(overlay);
    overlayLayout->setContentsMargins(0, 0, 24, 22);
    QFrame *zoomPanel = new QFrame;
    zoomPanel->setObjectName(QStringLiteral("floatingPanel"));
    QHBoxLayout *zoom = new QHBoxLayout(zoomPanel);
    zoom->setContentsMargins(6, 5, 6, 5);
    zoom->setSpacing(2);
    QToolButton *minus = toolButton(QStringLiteral("minus"), QStringLiteral("缩小   Ctrl+-"), QStringLiteral("zoomOutButton"));
    QToolButton *plus = toolButton(QStringLiteral("plus"), QStringLiteral("放大   Ctrl++"), QStringLiteral("zoomInButton"));
    QToolButton *fit = toolButton(QStringLiteral("fit"), QStringLiteral("适应全部内容   F"), QStringLiteral("fitButton"));
    connect(minus, &QToolButton::clicked, m_canvas, &CanvasView::zoomOut);
    connect(plus, &QToolButton::clicked, m_canvas, &CanvasView::zoomIn);
    connect(fit, &QToolButton::clicked, m_canvas, &CanvasView::fitContent);
    m_zoomLabel = label(QStringLiteral("100%"));
    m_zoomLabel->setFixedWidth(48);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    zoom->addWidget(minus); zoom->addWidget(m_zoomLabel); zoom->addWidget(plus);
    zoom->addWidget(separator(true)); zoom->addWidget(fit);
    overlayLayout->addWidget(zoomPanel);
    layers->addWidget(overlay, 0, 0, Qt::AlignRight | Qt::AlignBottom);
    workspace->addWidget(canvasArea, 1);

    QFrame *status = new QFrame;
    status->setObjectName(QStringLiteral("statusBar"));
    status->setFixedHeight(38);
    QHBoxLayout *statusLayout = new QHBoxLayout(status);
    statusLayout->setContentsMargins(22, 4, 22, 4);
    m_hint = label(QStringLiteral("双击新建便签  ·  滚轮缩放  ·  空格 + 拖动平移"), "muted");
    statusLayout->addWidget(m_hint, 1);
    m_selection = label(QStringLiteral("自由画布"), "selectionPill");
    statusLayout->addWidget(m_selection);
    statusLayout->addSpacing(14);
    statusLayout->addWidget(label(QStringLiteral("离线可用  ·  只属于你的灵感"), "muted"));
    rootLayout->addWidget(status);
}

void MainWindow::updateDocumentUi()
{
    const BoardState &state = m_document->state();
    if (!m_boardTitle->hasFocus()) m_boardTitle->setText(state.title);
    m_boardName->setText(QFontMetrics(m_boardName->font()).elidedText(state.title, Qt::ElideRight, 161));
    m_boardName->setToolTip(state.title);
    m_cardCount->setText(QString::number(state.nodes.size()));
    m_sidebarStats->setText(QStringLiteral("%1 张卡片 · %2 条连接").arg(state.nodes.size()).arg(state.connections.size()));
    m_updatingList = true;
    const QSignalBlocker blocker(m_nodeList);
    m_nodeList->clear();
    const QString query = m_search->text().trimmed();
    for (const BoardNode &node : state.nodes) {
        QListWidgetItem *item = new QListWidgetItem(UiTheme::icon(node.kind == QStringLiteral("image") ? QStringLiteral("image") : QStringLiteral("note"), node.kind == QStringLiteral("image") ? QColor("#aecac7") : node.color), node.title, m_nodeList);
        item->setData(Qt::UserRole, node.id);
        item->setToolTip(node.title + QStringLiteral("\n单击定位 · 双击编辑"));
        const bool matches = node.title.contains(query, Qt::CaseInsensitive) || node.text.contains(query, Qt::CaseInsensitive) || node.tag.contains(query, Qt::CaseInsensitive);
        item->setHidden(!query.isEmpty() && !matches);
    }
    m_updatingList = false;
    updateSelectionUi();
    updateSaveStatus();
}

void MainWindow::updateSelectionUi()
{
    if (!m_nodeList) return;
    const QStringList ids = m_canvas->selectedNodeIds();
    const int edgeCount = m_canvas->selectedConnectionIds().size();
    m_selection->setText(ids.isEmpty() && !edgeCount ? QStringLiteral("自由画布") : QStringLiteral("已选 %1 张卡片 · %2 条连接").arg(ids.size()).arg(edgeCount));
    const QSignalBlocker blocker(m_nodeList);
    for (int i = 0; i < m_nodeList->count(); ++i) {
        QListWidgetItem *item = m_nodeList->item(i);
        item->setSelected(ids.contains(item->data(Qt::UserRole).toString()));
    }
    m_duplicateAction->setEnabled(!ids.isEmpty());
    m_deleteAction->setEnabled(!ids.isEmpty() || edgeCount > 0);
}

void MainWindow::updateSaveStatus()
{
    if (!m_saveStatus) return;
    setWindowTitle(m_document->state().title + (m_document->isModified() ? QStringLiteral(" *") : QString()) + QStringLiteral(" — MindCanvas 灵感白板"));
    if (m_autoSaveFailed) {
        m_saveStatus->setText(QStringLiteral("● 自动保存失败"));
        m_saveStatus->setStyleSheet(QStringLiteral("color: #f1b18f;"));
    } else if (m_document->isModified()) {
        m_saveStatus->setText(m_hasRecovery ? QStringLiteral("● 恢复副本已更新") : QStringLiteral("● 有未保存修改"));
        m_saveStatus->setStyleSheet(QStringLiteral("color: #d7cba4;"));
    } else {
        m_saveStatus->setText(m_document->filePath().isEmpty() ? QStringLiteral("● 本地优先 · 未命名文件") : QStringLiteral("● 已保存到本地"));
        m_saveStatus->setStyleSheet(QStringLiteral("color: #a0c9b7;"));
    }
    m_saveStatus->setToolTip(m_document->filePath().isEmpty() ? QStringLiteral("按 Ctrl+S 将白板保存为独立文件。未保存的编辑会写入本地恢复副本。") : m_document->filePath());
}

void MainWindow::showHint(const QString &message)
{
    m_hint->setText(message);
    m_hintTimer.start();
}

QString MainWindow::themeId() const { return UiTheme::current().id; }

void MainWindow::setThemeId(const QString &id) { applyTheme(id, m_sessionEnabled); }

void MainWindow::applyTheme(const QString &themeId, bool persist)
{
    UiTheme::apply(*qobject_cast<QApplication *>(QCoreApplication::instance()), themeId);
    if (persist && m_sessionEnabled) QSettings().setValue(QStringLiteral("ui/theme"), UiTheme::current().id);
    for (QAction *action : m_themeMenu->actions()) action->setChecked(action->data().toString() == UiTheme::current().id);
    refreshThemedWidgets();
    m_canvas->applyTheme();
    showHint(QStringLiteral("已切换到「%1」主题").arg(UiTheme::current().name));
}

void MainWindow::refreshThemedWidgets()
{
    const ThemePalette &theme = UiTheme::current();
    for (QAbstractButton *button : findChildren<QAbstractButton *>()) {
        const QString iconName = button->property("themedIcon").toString();
        if (!iconName.isEmpty()) {
            const QString role = button->property("themedIconRole").toString();
            button->setIcon(UiTheme::icon(iconName, role == QStringLiteral("accentText") ? theme.accentText : QColor()));
        }
        const QVariant swatch = button->property("swatchColor");
        if (swatch.isValid()) {
            const QColor color = swatch.value<QColor>();
            const bool inDialog = button->window() != this;
            button->setStyleSheet(QStringLiteral("QPushButton {background:%1; border:3px solid %2; border-radius:14px; padding:0;} QPushButton:checked {border-color:%3;} QPushButton:hover {border-color:%4;}")
                                  .arg(color.name(), inDialog ? theme.window.name() : theme.panel.name(), theme.accent.name(), theme.hoverBorder.name()));
        }
    }
    for (QAction *action : QList<QAction *>{m_undoAction, m_redoAction})
        action->setIcon(UiTheme::icon(action == m_undoAction ? QStringLiteral("undo") : QStringLiteral("redo")));
    for (QFrame *line : findChildren<QFrame *>(QStringLiteral("separator")))
        line->setStyleSheet(QStringLiteral("background: %1; border: none;").arg(theme.panelBorder.name()));
    if (QLabel *gridIcon = findChild<QLabel *>(QStringLiteral("gridIcon")))
        gridIcon->setPixmap(UiTheme::icon(QStringLiteral("grid"), theme.accent).pixmap(19, 19));
    if (QAction *searchIcon = m_search->findChild<QAction *>(QStringLiteral("searchIconAction")))
        searchIcon->setIcon(UiTheme::icon(QStringLiteral("search")));
    updateDocumentUi();
}
