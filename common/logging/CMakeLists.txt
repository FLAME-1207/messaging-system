add_library(im_logging
    src/logger.cpp
)

add_library(im::logging ALIAS im_logging)

target_include_directories(im_logging
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(im_logging
    PUBLIC
        spdlog::spdlog
)

target_compile_definitions(im_logging
    PUBLIC
        SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE
)

if(MSVC)
    target_compile_options(im_logging PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_logging PRIVATE -Wall -Wextra -Wpedantic)
endif()
