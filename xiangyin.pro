QT += core gui widgets network
!win32: error("Xiangyin currently requires the Windows desktop backend.")
TARGET = Xiangyin
TEMPLATE = app
CONFIG += c++17 windows release
CONFIG -= debug
DEFINES += WIN32_LEAN_AND_MEAN NOMINMAX
INCLUDEPATH += src
LIBS += -luser32 -ladvapi32
win32-msvc*: QMAKE_CXXFLAGS += /utf-8
SOURCES += src/dialect/phrasetable.cpp \
           src/app/apimodel.cpp \
           src/ui/apisettings.cpp \
           src/app/codexmodel.cpp \
           src/app/localmodel.cpp \
           src/app/controller.cpp \
           src/ui/panel.cpp \
           src/dialect/engine.cpp \
           src/core/hotkeysequence.cpp \
           src/platform/hotkeymanager_win.cpp \
           src/platform/selectiongrabber_win.cpp \
           src/platform/windowactivation_win.cpp
HEADERS += src/app/controller.h \
           src/app/apistore.h \
           src/app/apimodel.h \
           src/dialect/phrasetable.h \
           src/app/codexmodel.h \
           src/app/localmodel.h \
           src/dialect/prompt.h \
           src/ui/panel.h \
           src/dialect/engine.h \
           src/core/hotkeysequence.h \
           src/platform/hotkeymanager.h \
           src/platform/selectiongrabber.h \
           src/platform/windowactivation.h
RESOURCES += data.qrc
RC_ICONS = assets/seal.ico
VERSION = 0.4.0
contains(CONFIG, smoke) {
    TARGET = XiangyinChecks
    DEFINES += XIANGYIN_TESTS
    SOURCES += tests/main.cpp tests/apistore_fake.cpp
    HEADERS += tests/smoke.h tests/dialect_tests.h tests/comparisonchecks.h tests/api_tests.h
} else {
    SOURCES += src/main.cpp src/app/apistore.cpp
}
QMAKE_TARGET_PRODUCT = Xiangyin
QMAKE_TARGET_DESCRIPTION = Xiangyin - Taizhou dialect assistant
QMAKE_TARGET_COPYRIGHT = 2026 YoukaiCat and contributors, GPL-3.0-or-later
