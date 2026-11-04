QT += core gui widgets
CONFIG += c++11
TARGET = MindCanvas

msvc:QMAKE_CXXFLAGS += /utf-8

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    MainWindowActions.cpp \
    NodeEditor.cpp \
    NoteStudio.cpp \
    NoteCanvas.cpp \
    UiTheme.cpp \
    BoardDocument.cpp \
    BoardStorage.cpp \
    CanvasView.cpp

HEADERS += \
    MainWindow.h \
    NodeEditor.h \
    NoteStudio.h \
    NoteCanvas.h \
    UiTheme.h \
    BoardDocument.h \
    CanvasView.h

DISTFILES += README.md docs/DEVELOPMENT.md

unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
