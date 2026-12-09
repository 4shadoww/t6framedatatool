set(TARGET common)

set(SRCS frame_data_analyser.cpp arg_parser.cpp frame_dump_reader.cpp input_dump_reader.cpp game_attach_result.cpp)

if(WIN32)
    set(SRCS ${SRCS} platform_threading_windows.cpp)
elseif(UNIX)
    set(SRCS ${SRCS} platform_threading_linux.cpp)
endif()

add_library(common_headers INTERFACE)
target_include_directories(common_headers INTERFACE .)

add_library(${TARGET} ${COMMON_LIB_TYPE} ${SRCS})
target_link_libraries(${TARGET}
    PUBLIC dispatcher
    PUBLIC common_headers
    PRIVATE utils
    PRIVATE memoryreader
)
