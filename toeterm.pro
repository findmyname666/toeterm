# Modified 2026-12-12 for the ToeTerm fork.
TARGET = toeterm
CONFIG += sailfishapp link_pkgconfig
PKGCONFIG += sailfishapp nemonotifications-qt5 Qt5Feedback
LIBS += -lutil

# Update .spec file too
VER = 1.9.16
REL = 1

VERSION = $${VER}-$${REL}
# This doesn't get executed anymore, for whatever reason.
# CMD_OUT = $$system(bash update-spec-version.sh $$TARGET $$VER $$REL)
DEFINES += APP_VERSION=\"\\\"$$VERSION\\\"\"
DEFINES += APP_NAME=\"\\\"$$TARGET\\\"\"

HEADERS += \
    src/actionitem.h \
    src/ptyiface.h \
    src/terminal.h \
    src/textrender.h \
    src/util.h \
    src/keyloader.h

SOURCES += \
    src/actionitem.cpp \
    src/main.cpp \
    src/terminal.cpp \
    src/textrender.cpp \
    src/ptyiface.cpp \
    src/util.cpp \
    src/keyloader.cpp

OTHER_FILES += \
    qml/* \
    update-spec-version.sh

RESOURCES += \
    resources.qrc

target.path = /usr/bin

images.files = images
images.path = /usr/share/$${TARGET}

INSTALLS += target images

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

CONFIG += sailfishapp_i18n

TRANSLATIONS += \
    translations/toeterm-es.ts \
    translations/toeterm-fi_FI.ts \
    translations/toeterm-nl.ts \
    translations/toeterm-nl_BE.ts \
    translations/toeterm-pl_PL.ts \
    translations/toeterm-ru.ts \
    translations/toeterm-sv.ts \
    translations/toeterm-zh_CN.ts

DISTFILES += \
    qml/ActionPage.qml \
    translations/toeterm-es.ts \
    translations/toeterm-fi_FI.ts \
    translations/toeterm-nl.ts \
    translations/toeterm-nl_BE.ts \
    translations/toeterm-pl_PL.ts \
    translations/toeterm-ru.ts \
    translations/toeterm-sv.ts \
    translations/toeterm-zh_CN.ts \
    rpm/toeterm.changes \
    rpm/toeterm.yaml \
    rpm/toeterm.spec
