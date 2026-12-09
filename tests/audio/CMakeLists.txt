add_executable(gl_audio_tests
    test_main.cpp
    test_sound_bank.cpp
    test_mixer.cpp
    test_audio_path.cpp
    test_audio_stream.cpp
)
target_include_directories(gl_audio_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_audio_tests PRIVATE gl_audio)
gl_enable_warnings(gl_audio_tests)
add_test(NAME gl_audio_tests COMMAND gl_audio_tests)
