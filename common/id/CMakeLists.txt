add_library(im_common_id INTERFACE)

add_library(im::common_id ALIAS im_common_id)

target_include_directories(im_common_id
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(MSVC)
    target_compile_options(im_common_id INTERFACE /W4 /permissive-)
else()
    target_compile_options(im_common_id INTERFACE -Wall -Wextra -Wpedantic)
endif()
