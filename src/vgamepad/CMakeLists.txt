set(TARGET vgamepad)

if(WIN32)
    set(SRCS platform_vgamepad_windows.cpp)
elseif(UNIX)
    set(SRCS platform_vgamepad_linux.cpp)
else()
    message(FATAL_ERROR this platform is not supported)
endif()

add_library(${TARGET} OBJECT ${SRCS})
target_include_directories(${TARGET} PUBLIC .)
target_link_libraries(${TARGET} PRIVATE utils)
