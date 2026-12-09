add_library(gl_audio STATIC
    src/sound_bank.cpp
    src/mixer.cpp
    src/audio_path.cpp
    src/audio_stream.cpp
    src/soundscape.cpp
    src/ambience.cpp
)
target_include_directories(gl_audio PUBLIC include)
target_link_libraries(gl_audio PUBLIC gl_assets)
gl_enable_warnings(gl_audio)
