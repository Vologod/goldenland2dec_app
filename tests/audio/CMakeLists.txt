add_executable(gl_audio_tests
    test_main.cpp
    test_sound_bank.cpp
    test_mixer.cpp
    test_audio_path.cpp
    test_audio_stream.cpp
    test_soundscape.cpp
    test_ambience.cpp
)
target_include_directories(gl_audio_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_audio_tests PRIVATE gl_audio)
gl_enable_warnings(gl_audio_tests)
add_test(NAME gl_audio_tests COMMAND gl_audio_tests)

add_executable(gl_audio_real_tests
    test_real_main.cpp
    test_audio_stream_real.cpp
    test_ambience_real.cpp
)
target_include_directories(gl_audio_real_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_audio_real_tests PRIVATE gl_audio gl_assets)
gl_enable_warnings(gl_audio_real_tests)
add_test(NAME gl_audio_real_tests COMMAND gl_audio_real_tests)
set_tests_properties(gl_audio_real_tests PROPERTIES SKIP_RETURN_CODE 77)
