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
    ../UiTheme.cpp

HEADERS += \
    ../BoardDocument.h \
    ../CanvasView.h \
    ../MainWindow.h \
    ../NodeEditor.h \
    ../UiTheme.h
