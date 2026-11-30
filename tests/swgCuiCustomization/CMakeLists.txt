# species / appearance customization tests.  Select with: ctest -R customization
#   creation_customization_bindings_test  the customization bindings of the creation flow on the scripted world; no window, input or device
#   w9_05_customization_unit_test  hand-derived expectations: SwgCuiAvatarCreation (species list, gender, models, description, Next / Back), SwgCuiAvatarCustomizationBase
#                                  (groups, tabs, morph sliders, hair styles, colour pickers, randomize) and SwgCuiAvatarCustomize2 on pages built from text with the real widgets,
#                                  the real CustomizationManager on synthetic data tables and real CustomizationData, behind a scripted world
# As part of the top-level build: add_subdirectory(swgCuiCustomization) in tests/CMakeLists.txt.
get_filename_component(SWG_W905_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(TARGET swg_client_swgcui_creation)
    set(SWG_W905_LIBS swg_client_swgcui_creation swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics swg_shared_random swg_shared_game_customization
        swg_shared_customization_data swg_shared_math)
    set(SWG_W905_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W905_ROOT}/tests/foundation ${SWG_W905_ROOT}/tests/swgCuiCreation)

    add_executable(creation_customization_bindings_test creation_customization_bindings_test.cpp)
    target_link_libraries(creation_customization_bindings_test PRIVATE ${SWG_W905_LIBS})
    target_include_directories(creation_customization_bindings_test PRIVATE ${SWG_W905_INCLUDES})
    add_test(NAME creation_customization_bindings_test COMMAND creation_customization_bindings_test)

    add_executable(w9_05_customization_unit_test w9_05_customization_unit_test.cpp)
    target_link_libraries(w9_05_customization_unit_test PRIVATE ${SWG_W905_LIBS})
    target_include_directories(w9_05_customization_unit_test PRIVATE ${SWG_W905_INCLUDES})
    add_test(NAME w9_05_customization_unit_test COMMAND w9_05_customization_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w9_05_customization_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w9_05_customization_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
