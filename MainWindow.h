#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QColor>
#include <QDateTime>
#include <QMainWindow>
#include <QTimer>

class QAction;
class BoardDocument;
class CanvasView;
class QLabel;
class QLineEdit;
class QListWidget;
class QLockFile;
class QMenu;
class QToolButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr, bool restoreSession = true);
    ~MainWindow() override;
    BoardDocument *document() const;
    CanvasView *canvas() const;
    bool loadInitialFile(const QString &path);
    QString themeId() const;
    void setThemeId(const QString &id);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    friend class BoardTests;
    void buildInterface();
    void createActions();
    void createMenus();
    void initializeSession();
    void newBoard(bool withExample = false);
    void openBoard(const QString &path = QString());
    bool saveBoard(bool saveAs = false);
    bool confirmReplace();
    void exportPng();
    void createNote(const QPointF &position);
    void editNode(const QString &id);
    void importImages(const QStringList &paths, const QPointF &position);
    void chooseImages();
    void pasteFromClipboard();
    void showHelp();
    void updateDocumentUi();
    void updateSelectionUi();
    void updateSaveStatus();
    void autoSave();
    void clearRecovery();
    void recordRecentFile(const QString &path);
    void updateRecentMenu();
    void showHint(const QString &message);
    void showError(const QString &title, const QString &error);
    void applyTheme(const QString &themeId, bool persist);
    void refreshThemedWidgets();

    BoardDocument *m_document;
    CanvasView *m_canvas = nullptr;
    QLineEdit *m_boardTitle = nullptr;
    QLineEdit *m_search = nullptr;
    QListWidget *m_nodeList = nullptr;
    QLabel *m_cardCount = nullptr;
    QLabel *m_boardName = nullptr;
    QLabel *m_saveStatus = nullptr;
    QLabel *m_hint = nullptr;
    QLabel *m_selection = nullptr;
    QLabel *m_searchCount = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QLabel *m_sidebarStats = nullptr;
    QToolButton *m_selectTool = nullptr;
    QToolButton *m_handTool = nullptr;
    QToolButton *m_connectTool = nullptr;
    QAction *m_newAction = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_saveAsAction = nullptr;
    QAction *m_exportAction = nullptr;
    QAction *m_undoAction = nullptr;
    QAction *m_redoAction = nullptr;
    QAction *m_duplicateAction = nullptr;
    QAction *m_pasteAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QMenu *m_fileMenu = nullptr;
    QMenu *m_recentMenu = nullptr;
    QMenu *m_themeMenu = nullptr;
    QTimer m_autoSaveTimer;
    QTimer m_maxAutoSaveTimer;
    QTimer m_hintTimer;
    QLockFile *m_sessionLock = nullptr;
    QString m_recoveryPath;
    QDateTime m_lastSavedModification;
    bool m_skipSessionRestore = false;
    QColor m_noteColor = QColor("#f5df9b");
    bool m_sessionEnabled;
    bool m_restoring = false;
    bool m_updatingList = false;
    bool m_autoSaveFailed = false;
    bool m_hasRecovery = false;
    bool m_closing = false;
};

#endif
