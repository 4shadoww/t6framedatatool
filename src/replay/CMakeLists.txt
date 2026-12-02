set(TARGET replay)

add_library(${TARGET} OBJECT macro_player.cpp)
target_include_directories(${TARGET} PUBLIC .)
target_link_libraries(${TARGET}
    PUBLIC vgamepad
    PRIVATE common
    PRIVATE memoryreader
    PRIVATE utils
)
