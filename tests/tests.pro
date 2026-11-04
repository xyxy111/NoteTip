QT += core gui widgets testlib
CONFIG += testcase c++11 console
CONFIG -= app_bundle
TARGET = mindcanvas_tests
TEMPLATE = app
INCLUDEPATH += ..
msvc:QMAKE_CXXFLAGS += /utf-8

SOURCES += \
    tst_board.cpp \
    ../BoardDocument.cpp \
    ../BoardStorage.cpp \
    ../CanvasView.cpp \
    ../MainWindow.cpp \
    ../MainWindowActions.cpp \
    ../NodeEditor.cpp \
    ../NoteStudio.cpp \
    ../NoteCanvas.cpp \
    ../UiTheme.cpp

HEADERS += \
    ../BoardDocument.h \
    ../CanvasView.h \
    ../MainWindow.h \
    ../NodeEditor.h \
    ../NoteStudio.h \
    ../NoteCanvas.h \
    ../UiTheme.h
