#include "UiTheme.h"

#include <QApplication>
#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>

namespace UiTheme {
QIcon icon(const QString &name, const QColor &color)
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);
    p.setPen(QPen(color, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    if (name == QStringLiteral("plus")) {
        p.drawLine(QPointF(12, 5), QPointF(12, 19)); p.drawLine(QPointF(5, 12), QPointF(19, 12));
    } else if (name == QStringLiteral("minus")) {
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
    } else if (name == QStringLiteral("note")) {
        QPainterPath path; path.moveTo(5, 3); path.lineTo(19, 3); path.lineTo(19, 15); path.lineTo(13, 21); path.lineTo(5, 21); path.closeSubpath();
        p.drawPath(path); p.drawLine(13, 21, 13, 15); p.drawLine(13, 15, 19, 15); p.drawLine(8, 8, 15, 8); p.drawLine(8, 11, 13, 11);
    } else if (name == QStringLiteral("image")) {
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 3, 3); p.drawEllipse(QPointF(8, 9), 1.5, 1.5);
        QPainterPath path; path.moveTo(4, 17); path.lineTo(10, 12); path.lineTo(14, 16); path.lineTo(17, 13); path.lineTo(21, 17); p.drawPath(path);
    } else if (name == QStringLiteral("select")) {
        QPainterPath path; path.moveTo(5, 3); path.lineTo(19, 12); path.lineTo(12, 13); path.lineTo(9, 20); path.closeSubpath(); p.drawPath(path);
    } else if (name == QStringLiteral("hand")) {
        QPainterPath path; path.moveTo(8, 12); path.lineTo(8, 6); path.cubicTo(8, 3, 11, 3, 11, 6); path.lineTo(11, 10); path.lineTo(11, 4);
        path.cubicTo(11, 1.5, 14, 1.5, 14, 4); path.lineTo(14, 10); path.lineTo(14, 5); path.cubicTo(14, 2.5, 17, 2.5, 17, 5);
        path.lineTo(17, 11); path.lineTo(17, 8); path.cubicTo(17, 5.5, 20, 5.5, 20, 8); path.lineTo(20, 14);
        path.cubicTo(20, 21, 13, 23, 9, 19); path.lineTo(4, 13); path.cubicTo(2, 10, 5, 9, 8, 12); p.drawPath(path);
    } else if (name == QStringLiteral("connect")) {
        p.drawRoundedRect(QRectF(2, 3, 7, 6), 2, 2); p.drawRoundedRect(QRectF(15, 15, 7, 6), 2, 2);
        QPainterPath path; path.moveTo(9, 6); path.cubicTo(18, 6, 6, 18, 15, 18); p.drawPath(path);
    } else if (name == QStringLiteral("search")) {
        p.drawEllipse(QRectF(4, 3, 12, 12)); p.drawLine(QPointF(14, 14), QPointF(20, 20));
    } else if (name == QStringLiteral("folder")) {
        QPainterPath path; path.moveTo(3, 7); path.lineTo(3, 5); path.lineTo(10, 5); path.lineTo(12, 8); path.lineTo(21, 8);
        path.lineTo(19, 20); path.lineTo(3, 20); path.closeSubpath(); p.drawPath(path); p.drawLine(3, 10, 20, 10);
    } else if (name == QStringLiteral("save")) {
        QPainterPath path; path.moveTo(4, 3); path.lineTo(17, 3); path.lineTo(21, 7); path.lineTo(21, 21); path.lineTo(3, 21); path.lineTo(3, 3); p.drawPath(path);
        p.drawRect(QRectF(7, 3, 9, 6)); p.drawRoundedRect(QRectF(7, 14, 10, 7), 1, 1);
    } else if (name == QStringLiteral("export")) {
        p.drawLine(12, 3, 12, 15); p.drawLine(8, 7, 12, 3); p.drawLine(12, 3, 16, 7);
        QPainterPath path; path.moveTo(4, 13); path.lineTo(4, 20); path.lineTo(20, 20); path.lineTo(20, 13); p.drawPath(path);
    } else if (name == QStringLiteral("fit")) {
        p.drawLine(3, 9, 3, 3); p.drawLine(3, 3, 9, 3); p.drawLine(15, 3, 21, 3); p.drawLine(21, 3, 21, 9);
        p.drawLine(3, 15, 3, 21); p.drawLine(3, 21, 9, 21); p.drawLine(15, 21, 21, 21); p.drawLine(21, 21, 21, 15);
        p.drawRect(QRectF(8, 8, 8, 8));
    } else if (name == QStringLiteral("undo") || name == QStringLiteral("redo")) {
        if (name == QStringLiteral("redo")) { p.translate(24, 0); p.scale(-1, 1); }
        QPainterPath path; path.moveTo(4, 9); path.lineTo(14, 9); path.cubicTo(23, 9, 23, 19, 14, 19); p.drawPath(path);
        p.drawLine(4, 9, 9, 4); p.drawLine(4, 9, 9, 14);
    } else if (name == QStringLiteral("trash")) {
        p.drawLine(4, 6, 20, 6); p.drawLine(9, 3, 15, 3); p.drawLine(6, 6, 7, 21); p.drawLine(7, 21, 17, 21);
        p.drawLine(17, 21, 18, 6); p.drawLine(10, 10, 10, 17); p.drawLine(14, 10, 14, 17);
    } else if (name == QStringLiteral("help")) {
        p.drawEllipse(QRectF(3, 3, 18, 18)); QPainterPath path; path.moveTo(9, 8); path.cubicTo(9, 4.5, 17, 5.5, 15, 10); path.lineTo(12, 13); p.drawPath(path); p.drawPoint(12, 17);
    } else if (name == QStringLiteral("more")) {
        p.setBrush(color); p.setPen(Qt::NoPen); for (int x = 5; x <= 19; x += 7) p.drawEllipse(QPointF(x, 12), 1.4, 1.4);
    } else if (name == QStringLiteral("grid")) {
        for (int x = 4; x < 16; x += 10) for (int y = 4; y < 16; y += 10) p.drawRoundedRect(QRectF(x, y, 6, 6), 1.2, 1.2);
    } else if (name == QStringLiteral("chevron")) {
        p.drawLine(9, 6, 15, 12); p.drawLine(15, 12, 9, 18);
    }
    p.end();
    QIcon result;
    result.addPixmap(pixmap);
    return result;
}

QIcon applicationIcon()
{
    QPixmap pixmap(128, 128);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#b9c5ff")); p.drawRoundedRect(QRectF(4, 4, 120, 120), 32, 32);
    p.setBrush(QColor("#252d45"));
    QPainterPath path; path.moveTo(29, 89); path.lineTo(29, 40); path.lineTo(49, 40); path.lineTo(64, 65);
    path.lineTo(79, 40); path.lineTo(99, 40); path.lineTo(99, 89); path.lineTo(82, 89); path.lineTo(82, 63);
    path.lineTo(64, 88); path.lineTo(46, 63); path.lineTo(46, 89); path.closeSubpath(); p.drawPath(path);
    return QIcon(pixmap);
}

QVector<QColor> noteColors()
{
    return {QColor("#f5df9b"), QColor("#d9e6d2"), QColor("#e8d9eb"), QColor("#dbe6f2"), QColor("#f0d1c2")};
}

QString styleSheet()
{
    return QStringLiteral(R"(
QWidget { color: #dce2ef; font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI"; font-size: 12px; }
QMainWindow, QDialog { background: #191d26; }
QFrame#header { background: #1c202a; border-bottom: 1px solid #303542; }
QFrame#sidebar { background: #1b1f28; border-right: 1px solid #303542; }
QFrame#toolbar { background: #1c2029; border-bottom: 1px solid #2b303c; }
QFrame#statusBar { background: #1c2029; border-top: 1px solid #2d3340; }
QFrame#floatingPanel { background: #222834; border: 1px solid #3a4253; border-radius: 11px; }
QFrame#boardTile { background: #2a3042; border: 1px solid #444d69; border-radius: 9px; }
QFrame#tipBox { background: #242a36; border: 1px solid #30394a; border-radius: 9px; }
QLabel { background: transparent; }
QLabel#brand { font-family: "Segoe UI"; font-size: 21px; font-weight: 700; color: #edf0fb; }
QLabel#muted { color: #8b97ad; font-size: 11px; }
QLabel#section { color: #808da5; font-size: 10px; font-weight: 600; }
QLabel#subheading { color: #e3e8f2; font-size: 13px; font-weight: 600; }
QLabel#saveStatus { color: #a0c9b7; font-size: 11px; }
QLabel#selectionPill { color: #b7c4f3; background: #2b3448; border-radius: 5px; padding: 4px 9px; }
QLineEdit, QTextEdit { background: #151922; color: #e4e9f5; border: 1px solid #394155; border-radius: 7px; padding: 8px 10px; selection-background-color: #697cbd; }
QLineEdit:focus, QTextEdit:focus { border-color: #99acef; }
QLineEdit#boardTitle { background: transparent; border: 1px solid transparent; padding: 2px 3px; font-size: 16px; font-weight: 600; }
QLineEdit#boardTitle:hover { background: #242a37; }
QLineEdit#boardTitle:focus { border-color: #697dac; }
QLineEdit#search { background: #151923; border-color: #353c4d; border-radius: 7px; padding: 7px; font-size: 11px; }
QPushButton, QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 7px 10px; color: #b9c4d8; }
QPushButton:hover, QToolButton:hover { background: #2d3444; border-color: #404a60; color: #eff3ff; }
QPushButton:pressed, QToolButton:pressed { background: #3a445c; }
QPushButton:disabled, QToolButton:disabled { color: #515e75; }
QToolButton:checked { background: #374365; border: 1px solid #566995; color: #dce5ff; }
QPushButton#primary { background: #b9c7fa; border: 1px solid #c4cefa; color: #20283f; font-weight: 600; padding: 8px 17px; }
QPushButton#primary:hover { background: #cbd5ff; }
QPushButton#secondary { background: #272e3d; border: 1px solid #404a60; }
QPushButton#danger { color: #efaaaa; }
QToolButton::menu-indicator { image: none; }
QListWidget { background: transparent; border: none; outline: 0; color: #c5ccdb; }
QListWidget::item { padding: 7px 7px; border-radius: 6px; margin: 2px 0; }
QListWidget::item:hover { background: #252c3a; }
QListWidget::item:selected { background: #303b53; color: #edf1ff; }
QMenu { background: #242b39; border: 1px solid #414b62; padding: 6px; color: #d9e1f4; }
QMenu::item { padding: 8px 25px 8px 12px; border-radius: 4px; }
QMenu::item:selected { background: #3a4762; }
QMenu::separator { height: 1px; background: #3b4457; margin: 5px 8px; }
QMenu::item:disabled { color: #798396; }
QToolTip { background: #30394c; color: #e2e9fa; border: 1px solid #546079; padding: 6px; }
QScrollBar:vertical { background: transparent; width: 7px; margin: 0; }
QScrollBar::handle:vertical { background: #424c62; min-height: 24px; border-radius: 3px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QCheckBox { color: #b9c5db; spacing: 8px; }
QDialogButtonBox QPushButton { background: #2c364a; border: 1px solid #465470; min-width: 72px; }
QMessageBox QLabel { min-width: 240px; }
)");
}

void apply(QApplication &application)
{
    application.setStyle(QStringLiteral("Fusion"));
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#1c202a"));
    palette.setColor(QPalette::WindowText, QColor("#dce2ef"));
    palette.setColor(QPalette::Base, QColor("#151922"));
    palette.setColor(QPalette::AlternateBase, QColor("#242b39"));
    palette.setColor(QPalette::Text, QColor("#dce2ef"));
    palette.setColor(QPalette::Button, QColor("#293244"));
    palette.setColor(QPalette::ButtonText, QColor("#dce2ef"));
    palette.setColor(QPalette::Highlight, QColor("#526799"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    application.setPalette(palette);
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(12);
    application.setFont(font);
    application.setStyleSheet(styleSheet());
    application.setWindowIcon(applicationIcon());
}
}
