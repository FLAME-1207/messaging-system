add_library(im_speech STATIC
    src/mock_asr_client.cpp
)

add_library(im::speech ALIAS im_speech)

target_include_directories(im_speech
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_options(im_speech PRIVATE -Wall -Wextra -Wpedantic)
