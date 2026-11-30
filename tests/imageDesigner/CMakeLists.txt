# Image designer tests; every test name starts with "w9_17_"
#   w9_17_imagedesigner_unit_test   CustomizationMorphParameter, ClientImageDesignerManager, the image design message transceivers, SwgCuiImageDesignerRecipient and
#                                   SwgCuiImageDesignerDesigner against hand derived expectations; the real CreatureObject, SharedImageDesignerManager,
#                                   CustomizationData and UI widgets, a recording host and fake 3D viewers / colour pickers.
# As part of the top-level build: add_subdirectory(src/client/game/imageDesigner), add_subdirectory(src/client/swgUserInterface/imageDesigner) and add_subdirectory(tests/imageDesigner).
get_filename_component(SWG_ID_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_swgcui_image_designer AND TARGET swg_client_game_object_template)
    add_executable(w9_17_imagedesigner_unit_test imagedesigner_unit_test.cpp)
    target_link_libraries(w9_17_imagedesigner_unit_test PRIVATE swg_client_swgcui_image_designer swg_client_game_image_designer swg_client_game_object_template
        swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w9_17_imagedesigner_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_ID_ROOT}/tests/foundation)
    add_test(NAME w9_17_imagedesigner_unit_test COMMAND w9_17_imagedesigner_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w9_17_imagedesigner_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w9_17_imagedesigner_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
