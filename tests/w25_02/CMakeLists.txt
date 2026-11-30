# Tests of command abbreviations: how the chat window resolves a typed "/word" (/t once ran the social "TMI" instead of the command table's "t" = tell).
# Every test name starts with "w25_02_" (ctest -R ^w25_02_).  Part of the test build: tests/CMakeLists.txt add_subdirectory.
#   w25_02_resolution_unit_test   CuiChatParserStrategy on small trees shaped like the real ones: the order commands -> default parser -> socials, the case-insensitive first-prefix rule,
#                                 an answer other than "command not found" ends the search, the result is cleared between the parsers, then the chat rooms and the chat line parser,
#                                 the emoticon pre-parse first, tab completion in the same order, aliases; no game installation
get_filename_component(SWG_W2502_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_chat)
    message(STATUS "tests/w25_02: swg_client_cui_chat not configured -- skipped")
    return()
endif()

# ---- unit test --------------------------------------------------------------------------------------------------------------------------------------------
add_executable(w25_02_resolution_unit_test w25_02_resolution_unit_test.cpp)
target_link_libraries(w25_02_resolution_unit_test PRIVATE swg_client_cui_chat swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
target_include_directories(w25_02_resolution_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2502_ROOT}/tests/foundation)
add_test(NAME w25_02_resolution_unit_test COMMAND w25_02_resolution_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w25_02_resolution_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w25_02_resolution_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
