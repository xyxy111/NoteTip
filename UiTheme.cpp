#include "UiTheme.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>

namespace {
ThemePalette makeTheme(const QString &id, const QString &name, bool dark, const QStringList &colors)
{
    ThemePalette t;
    t.id = id;
    t.name = name;
    t.dark = dark;
    int i = 0;
    const auto next = [&colors, &i] { return QColor(colors.value(i++)); };
    t.window = next(); t.header = next(); t.panel = next(); t.panelBorder = next();
    t.tile = next(); t.tileBorder = next(); t.floating = next(); t.floatingBorder = next();
    t.input = next(); t.inputBorder = next(); t.hover = next(); t.pressed = next();
    t.selected = next(); t.checked = next(); t.checkedBorder = next();
    t.text = next(); t.textMuted = next(); t.textSection = next(); t.iconColor = next();
    t.accent = next(); t.accentText = next(); t.accentHover = next();
    t.canvas = next(); t.canvasDot = next(); t.emptyTitle = next(); t.emptySubtitle = next();
    t.connection = next(); t.connectionSelected = next(); t.selectionBorder = next();
    t.hoverBorder = next(); t.searchBorder = next(); t.linkBorder = next();
    t.handleFill = next(); t.handleBorder = next(); t.miniMapFrame = next(); t.miniMapViewport = next();
    t.statusSaved = next(); t.statusDirty = next(); t.statusFailed = next();
    t.tooltip = next(); t.tooltipBorder = next(); t.menu = next(); t.menuBorder = next();
    t.scrollHandle = next(); t.cardInk = next(); t.cardMuted = next(); t.imageCard = next();
    return t;
}

QVector<ThemePalette> buildThemes()
{
    QVector<ThemePalette> themes;
    themes << makeTheme(QStringLiteral("midnight"), QStringLiteral("午夜深蓝"), true, {
        "#191d26", "#1c202a", "#1b1f28", "#303542", "#2a3042", "#444d69", "#222834", "#3a4253",
        "#151922", "#394155", "#2d3444", "#3a445c", "#303b53", "#374365", "#566995",
        "#dce2ef", "#8b97ad", "#808da5", "#b9c3d8", "#b9c7fa", "#20283f", "#cbd5ff",
        "#15181f", "#303542", "#dfe4ef", "#8792a8", "#75849e", "#b3c3ff", "#aebcff",
        "#77849e", "#f2cc81", "#8ce1c4", "#e5eaff", "#687caf", "#303641", "#9baff0",
        "#a0c9b7", "#d7cba4", "#f1b18f", "#30394c", "#546079", "#242b39", "#414b62",
        "#424c62", "#292b36", "#55545a", "#e6e9ef"});
    themes << makeTheme(QStringLiteral("daylight"), QStringLiteral("晨光浅色"), false, {
        "#f3f4f8", "#ffffff", "#f7f8fb", "#dfe3ea", "#eef1f7", "#cfd6e2", "#ffffff", "#d5dae4",
        "#ffffff", "#c9d0dc", "#e6eaf2", "#d8dee9", "#dde4f3", "#d6dff5", "#9fb0dc",
        "#2a3140", "#6b7488", "#7d8699", "#505a70", "#4f66c9", "#ffffff", "#5e75d6",
        "#f6f7fa", "#d2d7e2", "#2d3447", "#75809a", "#8b96ae", "#4f66c9", "#4f66c9",
        "#9aa6bf", "#d99a21", "#2aa283", "#ffffff", "#4f66c9", "#d3d8e3", "#4f66c9",
        "#2f8f66", "#a7782a", "#c25d3b", "#2a3140", "#1f2636", "#ffffff", "#d3d9e5",
        "#c3cad8", "#292b36", "#55545a", "#e9ecf2"});
    themes << makeTheme(QStringLiteral("forest"), QStringLiteral("森林墨绿"), true, {
        "#141c18", "#17201b", "#16201a", "#28382f", "#1f2d26", "#3b5245", "#1d2a23", "#355046",
        "#111a15", "#2f4238", "#243429", "#2d4234", "#2a4034", "#2f4a3b", "#4f7a60",
        "#d9e5dc", "#8ba497", "#7f978a", "#aec5b5", "#9fd4b0", "#12261a", "#b4e2c3",
        "#0f1714", "#27332c", "#dbe8df", "#7f978a", "#6f8f7c", "#a8dcbc", "#9fd4b0",
        "#6f8f7c", "#e4c27a", "#8bd4e0", "#e0f1e5", "#5f9474", "#2a3a31", "#8fcfa7",
        "#9fd4b0", "#d8c48c", "#ef9f88", "#24352c", "#456355", "#1b2922", "#3a5446",
        "#3b5447", "#1f2a24", "#4e5f55", "#e3ebe4"});
    themes << makeTheme(QStringLiteral("sunset"), QStringLiteral("暖阳杏色"), false, {
        "#fbf4ec", "#fffaf4", "#fcf5ee", "#eadfd2", "#f6ebdf", "#dcc8b3", "#fffaf5", "#e1d2c2",
        "#fffdf9", "#dfd0bf", "#f3e6d8", "#eadbc9", "#f1dfca", "#f0dcc3", "#d49a63",
        "#3d2f24", "#8a7563", "#9a8470", "#6c5747", "#e27d3e", "#ffffff", "#ec8c4f",
        "#f8efe4", "#e4d5c3", "#3d2f24", "#8a7563", "#b08b6a", "#e27d3e", "#e27d3e",
        "#c7ac92", "#c98a1a", "#2f9e8f", "#fff7ee", "#e27d3e", "#e5d6c4", "#e27d3e",
        "#3f8f5a", "#a67624", "#c6432e", "#3d2f24", "#2d2118", "#fffaf4", "#e2d3c2",
        "#d2bfa9", "#2f2620", "#5e4f43", "#f3e9df"});
    return themes;
}

ThemePalette &currentTheme()
{
    static ThemePalette theme = buildThemes().first();
    return theme;
}
}

namespace UiTheme {
QStringList themeIds()
{
    QStringList ids;
    for (const ThemePalette &theme : buildThemes()) ids << theme.id;
    return ids;
}

ThemePalette palette(const QString &id)
{
    const QVector<ThemePalette> themes = buildThemes();
    for (const ThemePalette &theme : themes) if (theme.id == id) return theme;
    return themes.first();
}

const ThemePalette &current() { return currentTheme(); }

void setCurrent(const QString &id) { currentTheme() = palette(id); }

QIcon icon(const QString &name, const QColor &requested)
{
    const QColor color = requested.isValid() ? requested : current().iconColor;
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
    } else if (name == QStringLiteral("palette")) {
        p.drawEllipse(QRectF(3, 3, 18, 18)); p.setBrush(color); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(8, 9), 1.6, 1.6); p.drawEllipse(QPointF(12, 7), 1.6, 1.6); p.drawEllipse(QPointF(16, 9), 1.6, 1.6); p.drawEllipse(QPointF(9, 15), 1.6, 1.6);
    } else if (name == QStringLiteral("text")) {
        p.drawLine(5, 5, 19, 5); p.drawLine(12, 5, 12, 20); p.drawLine(9, 20, 15, 20);
    } else if (name == QStringLiteral("rect")) {
        p.drawRoundedRect(QRectF(4, 5, 16, 14), 2, 2);
    } else if (name == QStringLiteral("ellipse")) {
        p.drawEllipse(QRectF(4, 5, 16, 14));
    } else if (name == QStringLiteral("line")) {
        p.drawLine(5, 19, 19, 5);
    } else if (name == QStringLiteral("front")) {
        p.drawRect(QRectF(8, 8, 12, 12)); p.setBrush(color); p.setPen(Qt::NoPen); p.drawRect(QRectF(4, 4, 10, 10));
    } else if (name == QStringLiteral("back")) {
        p.setBrush(color); p.setPen(Qt::NoPen); p.drawRect(QRectF(8, 8, 12, 12)); p.setBrush(Qt::NoBrush); p.setPen(QPen(color, 1.65)); p.drawRect(QRectF(4, 4, 10, 10));
    } else if (name == QStringLiteral("check")) {
        p.drawLine(5, 12, 10, 17); p.drawLine(10, 17, 19, 7);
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

QString styleSheet(const ThemePalette &t)
{
    QString css = QStringLiteral(R"(
QWidget { color: %TEXT%; font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI"; font-size: 12px; }
QMainWindow, QDialog { background: %WINDOW%; }
QFrame#header { background: %HEADER%; border-bottom: 1px solid %PANELBORDER%; }
QFrame#sidebar { background: %PANEL%; border-right: 1px solid %PANELBORDER%; }
QScrollArea#sidebarScroll { background: %PANEL%; border: none; }
QFrame#toolbar { background: %HEADER%; border-bottom: 1px solid %PANELBORDER%; }
QFrame#statusBar { background: %HEADER%; border-top: 1px solid %PANELBORDER%; }
QFrame#floatingPanel { background: %FLOATING%; border: 1px solid %FLOATINGBORDER%; border-radius: 11px; }
QFrame#boardTile { background: %TILE%; border: 1px solid %TILEBORDER%; border-radius: 9px; }
QFrame#tipBox { background: %TILE%; border: 1px solid %TILEBORDER%; border-radius: 9px; }
QFrame#editorToolbar { background: %HEADER%; border: 1px solid %PANELBORDER%; border-radius: 9px; }
QFrame#editorSidebar { background: %PANEL%; border: 1px solid %PANELBORDER%; border-radius: 9px; }
QLabel { background: transparent; }
QLabel#brand { font-family: "Segoe UI"; font-size: 21px; font-weight: 700; color: %TEXT%; }
QLabel#muted { color: %MUTED%; font-size: 11px; }
QLabel#section { color: %SECTION%; font-size: 10px; font-weight: 600; }
QLabel#subheading { color: %TEXT%; font-size: 13px; font-weight: 600; }
QLabel#saveStatus { color: %SAVED%; font-size: 11px; }
QLabel#selectionPill { color: %TEXT%; background: %SELECTED%; border-radius: 5px; padding: 4px 9px; }
QLineEdit, QTextEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox, QComboBox { background: %INPUT%; color: %TEXT%; border: 1px solid %INPUTBORDER%; border-radius: 7px; padding: 6px 9px; selection-background-color: %ACCENT%; selection-color: %ACCENTTEXT%; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QComboBox:focus { border-color: %ACCENT%; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView { background: %MENU%; border: 1px solid %MENUBORDER%; selection-background-color: %SELECTED%; color: %TEXT%; }
QLineEdit#boardTitle { background: transparent; border: 1px solid transparent; padding: 2px 3px; font-size: 16px; font-weight: 600; }
QLineEdit#boardTitle:hover { background: %HOVER%; }
QLineEdit#boardTitle:focus { border-color: %ACCENT%; }
QLineEdit#search { background: %INPUT%; border-color: %INPUTBORDER%; border-radius: 7px; padding: 7px; font-size: 11px; }
QPushButton, QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 7px 10px; color: %ICON%; }
QPushButton:hover, QToolButton:hover { background: %HOVER%; border-color: %TILEBORDER%; color: %TEXT%; }
QPushButton:pressed, QToolButton:pressed { background: %PRESSED%; }
QPushButton:disabled, QToolButton:disabled { color: %SECTION%; }
QToolButton:checked { background: %CHECKED%; border: 1px solid %CHECKEDBORDER%; color: %TEXT%; }
QPushButton#primary { background: %ACCENT%; border: 1px solid %ACCENT%; color: %ACCENTTEXT%; font-weight: 600; padding: 8px 17px; }
QPushButton#primary:hover { background: %ACCENTHOVER%; }
QPushButton#secondary { background: %TILE%; border: 1px solid %TILEBORDER%; }
QPushButton#danger { color: %FAILED%; }
QToolButton::menu-indicator { image: none; }
QListWidget { background: transparent; border: none; outline: 0; color: %TEXT%; }
QListWidget::item { padding: 7px 7px; border-radius: 6px; margin: 2px 0; }
QListWidget::item:hover { background: %HOVER%; }
QListWidget::item:selected { background: %SELECTED%; color: %TEXT%; }
QMenu { background: %MENU%; border: 1px solid %MENUBORDER%; padding: 6px; color: %TEXT%; }
QMenu::item { padding: 8px 25px 8px 12px; border-radius: 4px; }
QMenu::item:selected { background: %SELECTED%; }
QMenu::separator { height: 1px; background: %MENUBORDER%; margin: 5px 8px; }
QMenu::item:disabled { color: %SECTION%; }
QMenu::indicator { width: 14px; height: 14px; margin-left: 6px; }
QToolTip { background: %TOOLTIP%; color: %TEXT%; border: 1px solid %TOOLTIPBORDER%; padding: 6px; }
QScrollBar:vertical { background: transparent; width: 7px; margin: 0; }
QScrollBar::handle:vertical { background: %SCROLL%; min-height: 24px; border-radius: 3px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 7px; margin: 0; }
QScrollBar::handle:horizontal { background: %SCROLL%; min-width: 24px; border-radius: 3px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
QCheckBox { color: %TEXT%; spacing: 8px; }
QDialogButtonBox QPushButton { background: %TILE%; border: 1px solid %TILEBORDER%; min-width: 72px; }
QMessageBox QLabel { min-width: 240px; }
QSlider::groove:horizontal { height: 4px; background: %INPUTBORDER%; border-radius: 2px; }
QSlider::handle:horizontal { width: 14px; margin: -5px 0; background: %ACCENT%; border-radius: 7px; }
)");
    css.replace(QStringLiteral("%TEXT%"), t.text.name());
    css.replace(QStringLiteral("%WINDOW%"), t.window.name());
    css.replace(QStringLiteral("%HEADER%"), t.header.name());
    css.replace(QStringLiteral("%PANEL%"), t.panel.name());
    css.replace(QStringLiteral("%PANELBORDER%"), t.panelBorder.name());
    css.replace(QStringLiteral("%FLOATING%"), t.floating.name());
    css.replace(QStringLiteral("%FLOATINGBORDER%"), t.floatingBorder.name());
    css.replace(QStringLiteral("%TILE%"), t.tile.name());
    css.replace(QStringLiteral("%TILEBORDER%"), t.tileBorder.name());
    css.replace(QStringLiteral("%MUTED%"), t.textMuted.name());
    css.replace(QStringLiteral("%SECTION%"), t.textSection.name());
    css.replace(QStringLiteral("%SAVED%"), t.statusSaved.name());
    css.replace(QStringLiteral("%SELECTED%"), t.selected.name());
    css.replace(QStringLiteral("%INPUT%"), t.input.name());
    css.replace(QStringLiteral("%INPUTBORDER%"), t.inputBorder.name());
    css.replace(QStringLiteral("%ACCENT%"), t.accent.name());
    css.replace(QStringLiteral("%ACCENTTEXT%"), t.accentText.name());
    css.replace(QStringLiteral("%ACCENTHOVER%"), t.accentHover.name());
    css.replace(QStringLiteral("%HOVER%"), t.hover.name());
    css.replace(QStringLiteral("%PRESSED%"), t.pressed.name());
    css.replace(QStringLiteral("%CHECKED%"), t.checked.name());
    css.replace(QStringLiteral("%CHECKEDBORDER%"), t.checkedBorder.name());
    css.replace(QStringLiteral("%ICON%"), t.iconColor.name());
    css.replace(QStringLiteral("%FAILED%"), t.statusFailed.name());
    css.replace(QStringLiteral("%MENU%"), t.menu.name());
    css.replace(QStringLiteral("%MENUBORDER%"), t.menuBorder.name());
    css.replace(QStringLiteral("%TOOLTIP%"), t.tooltip.name());
    css.replace(QStringLiteral("%TOOLTIPBORDER%"), t.tooltipBorder.name());
    css.replace(QStringLiteral("%SCROLL%"), t.scrollHandle.name());
    return css;
}

void apply(QApplication &application, const QString &themeId)
{
    if (!themeId.isEmpty()) setCurrent(themeId);
    const ThemePalette &t = current();
    application.setStyle(QStringLiteral("Fusion"));
    QPalette palette;
    palette.setColor(QPalette::Window, t.window);
    palette.setColor(QPalette::WindowText, t.text);
    palette.setColor(QPalette::Base, t.input);
    palette.setColor(QPalette::AlternateBase, t.tile);
    palette.setColor(QPalette::Text, t.text);
    palette.setColor(QPalette::Button, t.tile);
    palette.setColor(QPalette::ButtonText, t.text);
    palette.setColor(QPalette::Highlight, t.accent);
    palette.setColor(QPalette::HighlightedText, t.accentText);
    palette.setColor(QPalette::ToolTipBase, t.tooltip);
    palette.setColor(QPalette::ToolTipText, t.text);
    palette.setColor(QPalette::PlaceholderText, t.textMuted);
    application.setPalette(palette);
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(12);
    application.setFont(font);
    application.setStyleSheet(styleSheet(t));
    application.setWindowIcon(applicationIcon());
}
}
