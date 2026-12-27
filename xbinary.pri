greaterThan(QT_MAJOR_VERSION, 5): QT += core5compat

INCLUDEPATH += $$PWD
DEPENDPATH += $$PWD

# xbinary.h includes the executable format definitions
INCLUDEPATH += $$PWD/exec
DEPENDPATH += $$PWD/exec

HEADERS += \
    $$PWD/subdevice.h \
    $$PWD/xbinary.h \
    $$PWD/xcodepages.h \
    $$PWD/xbinary_def.h \
    $$PWD/xhandler.h \
    $$PWD/xiodevice.h

SOURCES += \
    $$PWD/subdevice.cpp \
    $$PWD/xbinary.cpp \
    $$PWD/xhandler.cpp \
    $$PWD/xiodevice.cpp

DISTFILES += \
    $$PWD/xbinary.cmake

contains(XCONFIG, use_xsimd) {
    DEFINES += USE_XSIMD
    !contains(XCONFIG, xsimd) {
        XCONFIG += xsimd
        include($$PWD/xsimd/xsimd.pri)
    }
}

