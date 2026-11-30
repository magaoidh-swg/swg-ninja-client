# character creation flow tests.
#   creation_network_test       the creation helper against the network bindings: incoming bytes go through the same GameMessageEnvelope and dispatcher as a live connection
#                               (no sockets)
#   w9_04_creation_unit_test    hand-derived expectations: the helper (ClientCreateCharacter, random names, the create / failed replies, the creature pool), the profession,
#                               starting location and summary screens and the biography editor on pages built from text with the real widgets and a scripted world
# As part of the top-level build: add_subdirectory(swgCuiCreation) in tests/CMakeLists.txt.
get_filename_component(SWG_W904_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(TARGET swg_client_swgcui_creation)
    set(SWG_W904_LIBS swg_client_swgcui_creation swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_W904_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W904_ROOT}/tests/foundation)

    add_executable(creation_network_test creation_network_test.cpp)
    target_link_libraries(creation_network_test PRIVATE ${SWG_W904_LIBS} swg_client_creation_network_bindings)
    target_include_directories(creation_network_test PRIVATE ${SWG_W904_INCLUDES} ${SWG_W904_ROOT}/src/client/game/commerce)
    swg_target_warnings(creation_network_test)
    add_test(NAME creation_network_test COMMAND creation_network_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(creation_network_test PROPERTIES TIMEOUT 120)

    add_executable(w9_04_creation_unit_test w9_04_creation_unit_test.cpp)
    target_link_libraries(w9_04_creation_unit_test PRIVATE ${SWG_W904_LIBS})
    target_include_directories(w9_04_creation_unit_test PRIVATE ${SWG_W904_INCLUDES})
    add_test(NAME w9_04_creation_unit_test COMMAND w9_04_creation_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w9_04_creation_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w9_04_creation_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
