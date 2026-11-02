QT += core gui widgets
CONFIG += c++11
TARGET = MindCanvas

msvc:QMAKE_CXXFLAGS += /utf-8

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    BoardDocument.cpp \
    BoardStorage.cpp \
    CanvasView.cpp

HEADERS += \
    MainWindow.h \
    BoardDocument.h \
    CanvasView.h

FORMS += MainWindow.ui

unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
