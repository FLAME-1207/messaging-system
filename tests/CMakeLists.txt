add_executable(im_unit_tests
    gtest_smoke_test.cpp
    logging_test.cpp
)

target_link_libraries(im_unit_tests
    PRIVATE
        im::logging
        GTest::gtest_main
)

if(MSVC)
    target_compile_options(im_unit_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(im_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GoogleTest)
gtest_discover_tests(im_unit_tests DISCOVERY_MODE PRE_TEST)
