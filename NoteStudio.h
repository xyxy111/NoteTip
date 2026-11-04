#ifndef NOTESTUDIO_H
#define NOTESTUDIO_H

#include "BoardDocument.h"

#include <QDialog>
#include <QMap>

class QAction;
class QActionGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QToolButton;
class NoteCanvas;

class NoteStudio : public QDialog
{
    Q_OBJECT
public:
    explicit NoteStudio(const BoardNode &node, QWidget *parent = nullptr);
    BoardNode editedNode() const;

private:
    enum Tool { SelectTool, TextTool, RectTool, EllipseTool, LineTool };
    void buildUi();
    void createTools();
    void addElement(const QString &kind, const QPointF &position);
    void deleteSelection();
    void commitSelection();
    void updateSelectionUi();
    void bringToFront();
    void sendToBack();
    void importImages();
    void applyElementColor(const QColor &color);
    void applyPenWidth(int width);
    void applyFontSize(int size);
    void editSelectedText();
    void save();

    BoardNode m_node;
    NoteCanvas *m_canvas = nullptr;
    QToolButton *m_selectTool = nullptr;
    QToolButton *m_textTool = nullptr;
    QToolButton *m_rectTool = nullptr;
    QToolButton *m_ellipseTool = nullptr;
    QToolButton *m_lineTool = nullptr;
    QToolButton *m_frontTool = nullptr;
    QToolButton *m_backTool = nullptr;
    QLineEdit *m_title = nullptr;
    QLineEdit *m_tag = nullptr;
    QLabel *m_counter = nullptr;
    QLabel *m_selectionInfo = nullptr;
    QLabel *m_elementCount = nullptr;
    QComboBox *m_textEdit = nullptr;
    QSpinBox *m_penWidth = nullptr;
    QSpinBox *m_fontSize = nullptr;
    QMap<QString, QImage> m_pendingImages;
    Tool m_tool = SelectTool;
    QColor m_elementColor = QColor("#4a5568");
    bool m_updating = false;
};

#endif
