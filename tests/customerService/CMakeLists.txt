# customer service / knowledge base tests; every test name starts with "w9_18_" (ctest regex):
#   w9_18_service_unit_test     CuiKnowledgeBaseManager (tree, the rows that end a table, reload), the category archive and the customer service listener on synthetic tables and
#                               messages; hand-derived expectations (no client install needed)
#   w9_18_bindings_unit_test    CuiServiceBindings: the production Host of CustomerServiceManager (forwarding, config, player information) and the CuiManagerManager steps
# As part of the top-level build: add_subdirectory(src/client/cuiGame/service) and add_subdirectory(tests/customerService).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W918_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_service)
    message(FATAL_ERROR "tests/customerService needs swg_client_cui_service (add_subdirectory(src/client/cuiGame/service) first)")
endif()

set(SWG_W918_LIBS swg_client_cui_service swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w9_18_service_unit_test w9_18_service_unit_test.cpp)
target_link_libraries(w9_18_service_unit_test PRIVATE ${SWG_W918_LIBS})
target_include_directories(w9_18_service_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W918_ROOT}/tests/foundation)
add_test(NAME w9_18_service_unit_test COMMAND w9_18_service_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w9_18_service_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w9_18_service_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

if(TARGET swg_client_cui_service_bindings)
    add_executable(w9_18_bindings_unit_test w9_18_bindings_unit_test.cpp)
    target_link_libraries(w9_18_bindings_unit_test PRIVATE swg_client_cui_service_bindings ${SWG_W918_LIBS})
    target_include_directories(w9_18_bindings_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W918_ROOT}/tests/foundation ${SWG_W918_ROOT}/tests/common ${SWG_W918_ROOT}/tests/clientGraphics)
    add_test(NAME w9_18_bindings_unit_test COMMAND w9_18_bindings_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w9_18_bindings_unit_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w9_18_bindings_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
