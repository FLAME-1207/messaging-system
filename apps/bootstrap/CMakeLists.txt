add_executable(im_bootstrap main.cpp)

target_link_libraries(im_bootstrap PRIVATE im_logging)

if(MSVC)
    target_compile_options(im_bootstrap PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_bootstrap PRIVATE -Wall -Wextra -Wpedantic)
endif()
