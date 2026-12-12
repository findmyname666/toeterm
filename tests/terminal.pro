TARGET = terminal-tests
QT += quick dbus
CONFIG += console link_pkgconfig c++11
PKGCONFIG += sailfishapp Qt5Feedback
INCLUDEPATH += ../src
SOURCES += terminal-tests.cpp \
    ../src/terminal.cpp ../src/ptyiface.cpp ../src/util.cpp \
    ../src/textrender.cpp ../src/actionitem.cpp
HEADERS += ../src/terminal.h ../src/ptyiface.h ../src/util.h \
    ../src/textrender.h ../src/actionitem.h
