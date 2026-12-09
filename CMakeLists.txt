cmake_minimum_required(VERSION 3.20)
project(goldenland2dec LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(GL_BUILD_TESTS "Build tests" ON)
option(GL_BUILD_TOOLS "Build CLI tools" ON)

if (WIN32 AND MINGW)
    get_filename_component(GL_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(GL_RUNTIME_COPY_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    foreach(GL_RUNTIME_DLL libc++.dll libunwind.dll libwinpthread-1.dll)
        if (EXISTS "${GL_TOOLCHAIN_BIN}/${GL_RUNTIME_DLL}")
            list(APPEND GL_RUNTIME_COPY_COMMANDS
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${GL_TOOLCHAIN_BIN}/${GL_RUNTIME_DLL}"
                    "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
        endif()
    endforeach()
    add_custom_target(gl_runtime_dlls ALL ${GL_RUNTIME_COPY_COMMANDS}
        COMMENT "Copying MinGW runtime DLLs to ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
endif()

add_subdirectory(third_party/miniz)

add_library(gl_assets STATIC
    src/assets/src/log.cpp
    src/assets/src/byte_reader.cpp
    src/assets/src/cp1251.cpp
    src/assets/src/pak.cpp
    src/assets/src/vfs.cpp
    src/assets/src/csx.cpp
    src/assets/src/csx_frames.cpp
    src/assets/src/mdf.cpp
    src/assets/src/sdb.cpp
    src/assets/src/itm.cpp
    src/assets/src/lvl.cpp
    src/assets/src/lao.cpp
    src/assets/src/sef.cpp
    src/assets/src/save.cpp
    src/assets/src/save_payload.cpp
    src/assets/src/cs.cpp
    src/assets/src/pad.cpp
    src/assets/src/iad.cpp
    src/assets/src/wear_had.cpp
    src/assets/src/wear_seq.cpp
    src/assets/src/person_script.cpp
    src/assets/src/inv_table.cpp
    src/assets/src/specials.cpp
    src/assets/src/hero_equipment.cpp
    src/assets/src/save_item.cpp
    src/assets/src/save_item_convert.cpp
    src/assets/src/hero_save_body.cpp
    src/assets/src/hero_stats.cpp
    src/assets/src/herowear.cpp
    src/assets/src/item_catalog.cpp
    src/assets/src/item_name_index.cpp
    src/assets/src/image.cpp
    src/assets/src/stb_impl.cpp
    src/assets/src/decode_wav.cpp
    src/assets/src/decode_ogg.cpp
    src/assets/src/ogg_stream.cpp
    third_party/stb/stb_vorbis.c
)
set_source_files_properties(third_party/stb/stb_vorbis.c PROPERTIES COMPILE_FLAGS "-w")
target_include_directories(gl_assets PUBLIC src/assets/include)
target_link_libraries(gl_assets PUBLIC miniz)
target_include_directories(gl_assets PRIVATE third_party/stb)
include(cmake/CompilerWarnings.cmake)
gl_enable_warnings(gl_assets)

include(cmake/SDL2.cmake)

add_subdirectory(src/audio)
add_subdirectory(src/platform)
add_subdirectory(src/render)
add_subdirectory(src/game)
add_subdirectory(src/core)
add_subdirectory(src/script)
add_subdirectory(src/app)

if (GL_BUILD_TOOLS)
    add_subdirectory(tools/glpak)
    add_subdirectory(tools/glscript)
    add_subdirectory(tools/glview)
    add_subdirectory(tools/glgame)
endif()

if (GL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/assets)
    add_subdirectory(tests/audio)
    add_subdirectory(tests/game)
    add_subdirectory(tests/core)
    add_subdirectory(tests/script)
    if (GL_BUILD_TOOLS)
        add_subdirectory(tests/tools)
        add_subdirectory(tests/render)
        add_subdirectory(tests/app)
    endif()
endif()
