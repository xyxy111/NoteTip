#ifndef UITHEME_H
#define UITHEME_H

#include <QColor>
#include <QIcon>
#include <QString>
#include <QVector>

class QApplication;

namespace UiTheme {
QIcon icon(const QString &name, const QColor &color = QColor("#b9c3d8"));
QIcon applicationIcon();
QVector<QColor> noteColors();
QString styleSheet();
void apply(QApplication &application);
}

#endif
