# Tests of the help and customer service screens; every test name starts with "w9_19_" (ctest regex w9_19_)
#   w9_19_service_unit_test    SwgCuiHolocron, SwgCuiHarassmentReport / Message, SwgCuiService with its pages (TicketList, AddComment, KnownIssues, KnowledgeBase, HowToSearch) and
#                              SwgCuiTicketSubmission with NewTicket / Instructions against expectations derived by hand; the real widgets, knowledge base manager,
#                              customer service manager and message transceivers, recording stand-ins for the network, the action manager, the message boxes and the
#                              tree widget (no client install needed)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/service) and add_subdirectory(tests/serviceScreens).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W919_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_swgcui_service)
    message(FATAL_ERROR "tests/serviceScreens needs swg_client_swgcui_service (add_subdirectory(src/client/swgUserInterface/service) first)")
endif()

set(SWG_W919_LIBS swg_client_swgcui_service swg_client_cui_service swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w9_19_service_unit_test w9_19_service_unit_test.cpp)
target_link_libraries(w9_19_service_unit_test PRIVATE ${SWG_W919_LIBS})
target_include_directories(w9_19_service_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W919_ROOT}/tests/foundation ${SWG_W919_ROOT}/tests/customerService)
add_test(NAME w9_19_service_unit_test COMMAND w9_19_service_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w9_19_service_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w9_19_service_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
