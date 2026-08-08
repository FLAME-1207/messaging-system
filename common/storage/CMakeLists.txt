add_library(im_storage STATIC
    src/local_file_storage.cpp
)

add_library(im::storage ALIAS im_storage)

target_include_directories(im_storage
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_storage
    PUBLIC
        im::common_id
)

target_compile_options(im_storage PRIVATE -Wall -Wextra -Wpedantic)
