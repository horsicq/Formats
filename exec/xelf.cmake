include_directories(${CMAKE_CURRENT_LIST_DIR})

if (NOT DEFINED XBINARY_SOURCES)
    include(${CMAKE_CURRENT_LIST_DIR}/../xbinary.cmake)
    set(XELF_SOURCES ${XELF_SOURCES} ${XBINARY_SOURCES})
endif()

set(XELF_SOURCES
    ${XELF_SOURCES}
    ${CMAKE_CURRENT_LIST_DIR}/xelf.cpp
    ${CMAKE_CURRENT_LIST_DIR}/xelf.h
    ${CMAKE_CURRENT_LIST_DIR}/xelf_def.h
)


