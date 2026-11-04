#include "NoteStudio.h"
#include "NoteCanvas.h"
#include "UiTheme.h"

#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

NoteStudio::NoteStudio(const BoardNode &node, QWidget *parent) : QDialog(parent), m_node(node)
{
    setWindowTitle(QStringLiteral("编辑灵感便签 · %1").arg(node.title));
    setObjectName(QStringLiteral("noteStudio"));
    setModal(true);
    setMinimumSize(900, 620);
    resize(980, 680);
    buildUi();
}

void NoteStudio::buildUi()
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 14);
    layout->setSpacing(10);

    QHBoxLayout *heading = new QHBoxLayout;
    QLabel *title = new QLabel(QStringLiteral("便签画室"));
    title->setStyleSheet(QStringLiteral("font-size: 19px; font-weight: 600;"));
    heading->addWidget(title);
    heading->addStretch();
    m_elementCount = new QLabel;
    m_elementCount->setObjectName(QStringLiteral("muted"));
    heading->addWidget(m_elementCount);
    layout->addLayout(heading);

    QHBoxLayout *fields = new QHBoxLayout;
    fields->setSpacing(10);
    
    m_title = new QLineEdit(m_node.title);
    m_title->setMaxLength(200);
    m_title->setPlaceholderText(QStringLiteral("便签标题"));
    fields->addWidget(m_title, 2);
    m_tag = new QLineEdit(m_node.tag);
    m_tag->setMaxLength(40);
    m_tag->setPlaceholderText(QStringLiteral("标签"));
    fields->addWidget(m_tag, 1);
    layout->addLayout(fields);

    QFrame *canvasFrame = new QFrame;
    canvasFrame->setObjectName(QStringLiteral("editorToolbar"));
    QVBoxLayout *canvasLayout = new QVBoxLayout(canvasFrame);
    canvasLayout->setContentsMargins(8, 8, 8, 8);
    m_canvas = new NoteCanvas;
    m_canvas->setNode(m_node);
    canvasLayout->addWidget(m_canvas);
    layout->addWidget(canvasFrame, 1);

    QHBoxLayout *tools = new QHBoxLayout;
    createTools();
    tools->addWidget(m_selectTool);
    tools->addWidget(m_textTool);
    tools->addWidget(m_rectTool);
    tools->addWidget(m_ellipseTool);
    tools->addWidget(m_lineTool);
    QPushButton *imageButton = new QPushButton(UiTheme::icon(QStringLiteral("image")), QStringLiteral("图片"));
    imageButton->setToolTip(QStringLiteral("在便签中插入图片，可以插入多张"));
    connect(imageButton, &QPushButton::clicked, this, &NoteStudio::importImages);
    tools->addWidget(imageButton);
    tools->addSpacing(6);
    tools->addWidget(m_frontTool);
    tools->addWidget(m_backTool);
    QPushButton *deleteButton = new QPushButton(UiTheme::icon(QStringLiteral("trash")), QString());
    deleteButton->setToolTip(QStringLiteral("删除选中图元  Delete"));
    connect(deleteButton, &QPushButton::clicked, this, &NoteStudio::deleteSelection);
    tools->addWidget(deleteButton);
    tools->addStretch();
    tools->addWidget(new QLabel(QStringLiteral("颜色")));
    for (const QColor &color : {QColor("#4a5568"), QColor("#a8654f"), QColor("#5c7d6a"), QColor("#4f66c9"), QColor("#8d6b3f")}) {
        QPushButton *swatch = new QPushButton;
        swatch->setFixedSize(24, 24);
        swatch->setToolTip(QStringLiteral("选中图元或新图元使用此颜色"));
        swatch->setProperty("swatchColor", color);
        swatch->setStyleSheet(QStringLiteral("QPushButton {background:%1; border:2px solid #888; border-radius:12px; padding:0;}").arg(color.name()));
        connect(swatch, &QPushButton::clicked, this, [this, color] { applyElementColor(color); });
        tools->addWidget(swatch);
    }
    layout->addLayout(tools);

    QHBoxLayout *properties = new QHBoxLayout;
    properties->addWidget(new QLabel(QStringLiteral("线条")));
    m_penWidth = new QSpinBox;
    m_penWidth->setRange(1, 12);
    m_penWidth->setValue(3);
    m_penWidth->setFixedWidth(56);
    connect(m_penWidth, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, &NoteStudio::applyPenWidth);
    properties->addWidget(m_penWidth);
    properties->addSpacing(8);
    properties->addWidget(new QLabel(QStringLiteral("字号")));
    m_fontSize = new QSpinBox;
    m_fontSize->setRange(9, 72);
    m_fontSize->setValue(16);
    m_fontSize->setFixedWidth(56);
    connect(m_fontSize, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, &NoteStudio::applyFontSize);
    properties->addWidget(m_fontSize);
    properties->addStretch();
    m_selectionInfo = new QLabel(QStringLiteral("未选中图元"));
    m_selectionInfo->setObjectName(QStringLiteral("muted"));
    properties->addWidget(m_selectionInfo);
    layout->addLayout(properties);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    QPushButton *save = buttons->button(QDialogButtonBox::Save);
    save->setText(QStringLiteral("保存便签"));
    save->setObjectName(QStringLiteral("primary"));
    save->setShortcut(QKeySequence::Save);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &NoteStudio::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(m_canvas, &NoteCanvas::elementsChanged, this, [this] {
        m_elementCount->setText(QStringLiteral("%1 个图元 / 上限 %2").arg(m_canvas->elementCount()).arg(BoardDocument::elementLimit()));
    });
    connect(m_canvas, &NoteCanvas::selectionChanged, this, [this](const QString &) { updateSelectionUi(); });
    connect(m_canvas, &NoteCanvas::toolChanged, this, [this](NoteCanvas::Tool tool) {
        const int selected = static_cast<int>(tool);
        const QList<QToolButton *> buttons = {m_selectTool, m_textTool, m_rectTool, m_ellipseTool, m_lineTool};
        for (int i = 0; i < buttons.size(); ++i)
            if (buttons.at(i)) buttons.at(i)->setChecked(i == selected);
        m_tool = static_cast<Tool>(selected);
    });
    m_elementCount->setText(QStringLiteral("%1 个图元 / 上限 %2").arg(m_canvas->elementCount()).arg(BoardDocument::elementLimit()));
    m_title->setFocus();
    m_title->selectAll();
}

void NoteStudio::createTools()
{
    const auto makeTool = [this](const QString &icon, const QString &tip, Tool tool) {
        QToolButton *button = new QToolButton;
        button->setIcon(UiTheme::icon(icon));
        button->setIconSize(QSize(20, 20));
        button->setFixedSize(40, 34);
        button->setToolTip(tip);
        button->setCheckable(true);
        button->setChecked(tool == SelectTool);
        connect(button, &QToolButton::clicked, this, [this, button, tool] {
            m_tool = tool;
            m_canvas->setTool(static_cast<NoteCanvas::Tool>(tool));
            for (QToolButton *other : {m_selectTool, m_textTool, m_rectTool, m_ellipseTool, m_lineTool})
                if (other) other->setChecked(other == button);
            m_canvas->setFocus();
        });
        return button;
    };
    m_selectTool = makeTool(QStringLiteral("select"), QStringLiteral("选择 / 移动 / 缩放图元"), SelectTool);
    m_textTool = makeTool(QStringLiteral("text"), QStringLiteral("添加文字（也可双击空白处）"), TextTool);
    m_rectTool = makeTool(QStringLiteral("rect"), QStringLiteral("添加矩形"), RectTool);
    m_ellipseTool = makeTool(QStringLiteral("ellipse"), QStringLiteral("添加圆形"), EllipseTool);
    m_lineTool = makeTool(QStringLiteral("line"), QStringLiteral("添加线条"), LineTool);
    m_frontTool = new QToolButton;
    m_frontTool->setIcon(UiTheme::icon(QStringLiteral("front")));
    m_frontTool->setIconSize(QSize(20, 20));
    m_frontTool->setFixedSize(40, 34);
    m_frontTool->setToolTip(QStringLiteral("选中图元移到最上层"));
    connect(m_frontTool, &QToolButton::clicked, m_canvas, &NoteCanvas::bringToFront);
    m_backTool = new QToolButton;
    m_backTool->setIcon(UiTheme::icon(QStringLiteral("back")));
    m_backTool->setIconSize(QSize(20, 20));
    m_backTool->setFixedSize(40, 34);
    m_backTool->setToolTip(QStringLiteral("选中图元移到最下层"));
    connect(m_backTool, &QToolButton::clicked, m_canvas, &NoteCanvas::sendToBack);
}

void NoteStudio::deleteSelection() { m_canvas->deleteSelection(); }

void NoteStudio::updateSelectionUi()
{
    const QString id = m_canvas->selectedElementId();
    m_selectionInfo->setText(id.isEmpty() ? QStringLiteral("未选中图元 · 双击空白处添加文字")
                                          : QStringLiteral("已选中图元 · 拖动四角调整大小，Delete 删除"));
}

void NoteStudio::applyElementColor(const QColor &color)
{
    m_canvas->setNextColor(color);
    if (!m_canvas->selectedElementId().isEmpty()) {
        NoteElement updated;
        for (const NoteElement &candidate : m_canvas->node().elements)
            if (candidate.id == m_canvas->selectedElementId()) { updated = candidate; break; }
        if (!updated.id.isEmpty()) {
            updated.color = color;
            m_canvas->selectElement(updated.id);
            m_canvas->updateSelectedElement(updated);
        }
    }
}

void NoteStudio::applyPenWidth(int width)
{
    if (m_canvas->selectedElementId().isEmpty()) return;
    for (const NoteElement &candidate : m_canvas->node().elements) {
        if (candidate.id == m_canvas->selectedElementId()) {
            NoteElement updated = candidate;
            if (updated.kind != QStringLiteral("text")) updated.penWidth = width;
            m_canvas->updateSelectedElement(updated);
            break;
        }
    }
}

void NoteStudio::applyFontSize(int size)
{
    if (m_canvas->selectedElementId().isEmpty()) return;
    for (const NoteElement &candidate : m_canvas->node().elements) {
        if (candidate.id == m_canvas->selectedElementId()) {
            NoteElement updated = candidate;
            if (updated.kind == QStringLiteral("text")) updated.fontSize = size;
            m_canvas->updateSelectedElement(updated);
            break;
        }
    }
}

void NoteStudio::importImages()
{
    const QStringList paths = QFileDialog::getOpenFileNames(this, QStringLiteral("选择要嵌入便签的图片"),
                                                            QString(), QStringLiteral("图片 (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (paths.isEmpty()) return;
    int added = 0;
    for (const QString &path : paths) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (!size.isValid() || size.width() > 8192 || size.height() > 8192
                || qint64(size.width()) * size.height() > 32000000)
            continue;
        if (size.width() > 1600 || size.height() > 1600)
            reader.setScaledSize(size.scaled(1600, 1600, Qt::KeepAspectRatio));
        const QImage image = reader.read();
        if (image.isNull()) continue;
        if (m_canvas->elementCount() >= BoardDocument::elementLimit()) break;
        const QPointF position((m_canvas->width() - 150) / 2.0 + (added % 4) * 18, 40 + (added % 4) * 22);
        m_canvas->addElement(QStringLiteral("image"), m_canvas->mapFromEditorPoint(position), image);
        ++added;
    }
    if (added > 0) {
        // Image insertion is a single action; continue in normal selection mode.
        m_canvas->setTool(NoteCanvas::Select);
        m_canvas->setFocus();
    }
}

void NoteStudio::save()
{
    m_node = m_canvas->node();
    m_node.title = m_title->text().trimmed();
    if (m_node.title.isEmpty()) m_node.title = QStringLiteral("新的想法");
    m_node.tag = m_tag->text().trimmed();
    if (m_node.elements.size() > BoardDocument::elementLimit()) return;
    accept();
}

BoardNode NoteStudio::editedNode() const { return m_node; }
