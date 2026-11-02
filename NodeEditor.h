#ifndef NODEEDITOR_H
#define NODEEDITOR_H

#include "BoardDocument.h"
#include <QDialog>

class QLineEdit;
class QTextEdit;
class QLabel;

class NodeEditor : public QDialog
{
    Q_OBJECT
public:
    explicit NodeEditor(const BoardNode &node, QWidget *parent = nullptr);
    BoardNode editedNode() const;
private:
    BoardNode m_node;
    QLineEdit *m_title;
    QLineEdit *m_tag;
    QTextEdit *m_text;
    QLabel *m_counter;
};

#endif
