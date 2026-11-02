#include "NodeEditor.h"
#include "UiTheme.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

NodeEditor::NodeEditor(const BoardNode &node, QWidget *parent) : QDialog(parent), m_node(node)
{
    setObjectName(QStringLiteral("nodeEditor"));
    setWindowTitle(node.kind == QStringLiteral("image") ? QStringLiteral("编辑图片卡片") : QStringLiteral("编辑灵感便签"));
    setMinimumWidth(460);
    resize(490, 520);
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 24, 26, 24);
    layout->setSpacing(12);
    QLabel *heading = new QLabel(QStringLiteral("把想法，写下来。"));
    heading->setStyleSheet(QStringLiteral("font-size: 21px; font-weight: 600; color: #ecf0fa;"));
    layout->addWidget(heading);
    QLabel *subtitle = new QLabel(QStringLiteral("不必一次想清楚，留一点空间给下一次灵感。"));
    subtitle->setObjectName(QStringLiteral("muted"));
    layout->addWidget(subtitle);
    layout->addSpacing(7);
    layout->addWidget(new QLabel(QStringLiteral("标题")));
    m_title = new QLineEdit(node.title);
    m_title->setObjectName(QStringLiteral("noteTitle"));
    m_title->setMaxLength(200);
    m_title->setPlaceholderText(QStringLiteral("给这个想法起个名字"));
    layout->addWidget(m_title);
    QHBoxLayout *tagRow = new QHBoxLayout;
    QLabel *tagLabel = new QLabel(QStringLiteral("分类标签"));
    tagRow->addWidget(tagLabel);
    m_tag = new QLineEdit(node.tag);
    m_tag->setObjectName(QStringLiteral("noteTag"));
    m_tag->setMaxLength(40);
    m_tag->setPlaceholderText(QStringLiteral("IDEA / 待办 / 灵感"));
    tagRow->addWidget(m_tag, 1);
    layout->addLayout(tagRow);
    layout->addWidget(new QLabel(node.kind == QStringLiteral("image") ? QStringLiteral("图片备注（可搜索）") : QStringLiteral("内容")));
    m_text = new QTextEdit;
    m_text->setObjectName(QStringLiteral("noteText"));
    m_text->setAcceptRichText(false);
    m_text->setPlainText(node.text);
    m_text->setPlaceholderText(QStringLiteral("写下一段文字、一个问题，或者下一步行动…"));
    m_text->setMinimumHeight(150);
    layout->addWidget(m_text, 1);
    m_counter = new QLabel;
    m_counter->setObjectName(QStringLiteral("muted"));
    m_counter->setAlignment(Qt::AlignRight);
    layout->addWidget(m_counter);
    QHBoxLayout *colors = new QHBoxLayout;
    colors->addWidget(new QLabel(QStringLiteral("便签颜色")));
    QButtonGroup *group = new QButtonGroup(this);
    group->setExclusive(true);
    const QVector<QColor> palette = UiTheme::noteColors();
    for (int i = 0; i < palette.size(); ++i) {
        const QColor color = palette.at(i);
        QPushButton *button = new QPushButton;
        button->setFixedSize(28, 28);
        button->setCheckable(true);
        button->setChecked(color == node.color);
        button->setAccessibleName(QStringLiteral("便签颜色 %1").arg(i + 1));
        button->setStyleSheet(QStringLiteral("QPushButton {background:%1; border:3px solid #232936; border-radius:14px; padding:0;} QPushButton:checked {border-color:#e7edff;} QPushButton:hover {border-color:#8194bb;}").arg(color.name()));
        group->addButton(button);
        colors->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, color] { m_node.color = color; });
    }
    colors->addStretch();
    if (node.kind != QStringLiteral("image")) layout->addLayout(colors);
    else { QWidget *hiddenColors = new QWidget(this); hiddenColors->setLayout(colors); hiddenColors->hide(); }
    layout->addSpacing(6);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("保存卡片"));
    buttons->button(QDialogButtonBox::Save)->setObjectName(QStringLiteral("saveNoteButton"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto updateCounter = [this, buttons] {
        const int count = m_text->toPlainText().size();
        m_counter->setText(QStringLiteral("%1 / 20000 字 · 长内容可随时双击查看").arg(count));
        buttons->button(QDialogButtonBox::Save)->setEnabled(count <= 20000);
    };
    connect(m_text, &QTextEdit::textChanged, this, updateCounter);
    updateCounter();
    layout->addWidget(buttons);
    m_title->setFocus();
    m_title->selectAll();
}

BoardNode NodeEditor::editedNode() const
{
    BoardNode node = m_node;
    node.title = m_title->text().trimmed();
    if (node.title.isEmpty()) node.title = node.kind == QStringLiteral("image") ? QStringLiteral("视觉参考") : QStringLiteral("新的想法");
    node.tag = m_tag->text().trimmed();
    node.text = m_text->toPlainText();
    return node;
}
