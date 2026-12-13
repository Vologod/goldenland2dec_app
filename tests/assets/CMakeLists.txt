add_executable(gl_assets_tests
    test_main.cpp
    test_smoke.cpp
    test_result.cpp
    test_byte_reader.cpp
    test_cp1251.cpp
    test_pak.cpp
    test_vfs.cpp
    test_csx.cpp
    test_csx_frames.cpp
    test_sdb.cpp
    test_itm.cpp
    test_image.cpp
    test_lvl.cpp
    test_lao.cpp
    test_sef.cpp
    test_save.cpp
    test_save_payload.cpp
    test_save_item.cpp
    test_save_item_convert.cpp
    test_tail_section.cpp
    test_info_body.cpp
    test_tail_index.cpp
    test_hero_save_body.cpp
    test_cs.cpp
    test_pad.cpp
    test_iad.cpp
    test_wear_had.cpp
    test_wear_seq.cpp
    test_person_script.cpp
    test_hero_equipment.cpp
    test_hero_stats.cpp
    test_herowear.cpp
    test_item_name_index.cpp
    test_inv_table.cpp
    test_specials.cpp
    test_mdf.cpp
    test_audio_decode.cpp
)
target_include_directories(gl_assets_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_assets_tests PRIVATE gl_assets)
gl_enable_warnings(gl_assets_tests)

add_test(NAME gl_assets_tests COMMAND gl_assets_tests)

add_executable(gl_assets_real_tests
    test_real_main.cpp
    test_real_data.cpp
    test_real_levels.cpp
    test_level_loader.cpp
    test_real_cs.cpp
    test_real_persons.cpp
    test_hero_wear_real.cpp
    test_hero_equipment_real.cpp
    test_hero_save_body_real.cpp
    test_tail_section_real.cpp
    test_item_modifier_map_real.cpp
    test_item_catalog.cpp
    test_item_name_index.cpp
    test_inv_table_real.cpp
    test_specials_real.cpp
    test_save_payload_real.cpp
    test_mdf_real.cpp
    test_audio_real.cpp
    test_csx_real.cpp
)
target_include_directories(gl_assets_real_tests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(gl_assets_real_tests PRIVATE gl_assets gl_game)
gl_enable_warnings(gl_assets_real_tests)
add_test(NAME gl_assets_real_tests COMMAND gl_assets_real_tests)
set_tests_properties(gl_assets_real_tests PROPERTIES SKIP_RETURN_CODE 77)
