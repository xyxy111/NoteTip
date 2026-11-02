#ifndef UITHEME_H
#define UITHEME_H

#include <QColor>
#include <QIcon>
#include <QString>
#include <QStringList>
#include <QVector>

class QApplication;

struct ThemePalette
{
    QString id;
    QString name;
    bool dark = true;
    QColor window;
    QColor header;
    QColor panel;
    QColor panelBorder;
    QColor tile;
    QColor tileBorder;
    QColor floating;
    QColor floatingBorder;
    QColor input;
    QColor inputBorder;
    QColor hover;
    QColor pressed;
    QColor selected;
    QColor checked;
    QColor checkedBorder;
    QColor text;
    QColor textMuted;
    QColor textSection;
    QColor iconColor;
    QColor accent;
    QColor accentText;
    QColor accentHover;
    QColor canvas;
    QColor canvasDot;
    QColor emptyTitle;
    QColor emptySubtitle;
    QColor connection;
    QColor connectionSelected;
    QColor selectionBorder;
    QColor hoverBorder;
    QColor searchBorder;
    QColor linkBorder;
    QColor handleFill;
    QColor handleBorder;
    QColor miniMapFrame;
    QColor miniMapViewport;
    QColor statusSaved;
    QColor statusDirty;
    QColor statusFailed;
    QColor tooltip;
    QColor tooltipBorder;
    QColor menu;
    QColor menuBorder;
    QColor scrollHandle;
    QColor cardInk;
    QColor cardMuted;
    QColor imageCard;
};

namespace UiTheme {
QStringList themeIds();
ThemePalette palette(const QString &id);
const ThemePalette &current();
void setCurrent(const QString &id);
QIcon icon(const QString &name, const QColor &color = QColor());
QIcon applicationIcon();
QVector<QColor> noteColors();
QString styleSheet(const ThemePalette &palette);
void apply(QApplication &application, const QString &themeId = QString());
}

#endif
