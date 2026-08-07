find_package(etcd-cpp-api CONFIG REQUIRED)

add_library(im_etcd
    src/registry.cpp
    src/discovery.cpp
)

add_library(im::etcd ALIAS im_etcd)

target_include_directories(im_etcd
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(im_etcd
    PUBLIC
        ${ETCD_CPP_LIBRARIES}
)

if(MSVC)
    target_compile_options(im_etcd PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_etcd PRIVATE -Wall -Wextra -Wpedantic)
endif()
