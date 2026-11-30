# World and object wiring tests (CollisionCallbackManager -> CollisionWorld, the Group / Guild / Mission / ManufactureSchematic create functions, the clear flora notification,
# rotating dynamics, resource icon, door Tweakable parameters, the CuiPreferences callback manager, the mount and lot seams).  Every test name starts with "w15c_02_"
# (ctest -R ^w15c_02_).  Part of the top-level build:
# add_subdirectory(tests/w15c_02) (after tests/w14_04).
#   w15c_02_binding_test   no assets: the four CollisionWorld callbacks are CollisionCallbackManager's after the production binding, intersectAndReflect over the bound
#                          CollisionProperty / extent queries against hand worked geometry, the object factory creates Group / Guild / Mission / ManufactureSchematic objects, the rotating
#                          dynamics turn the owner, the Tweakable parameters of a door, the notification / icon / mount / lot / callback manager seams are bound
get_filename_component(SWG_W15C02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_game_core OR NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w15c_02: swg_client_game_core / swg_client_screen_hosts not configured -- skipped")
    return()
endif()

foreach(t w15c_02_binding_test)
    add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE swg_client_game_core swg_client_game_structure swg_shared_game_customization)
    target_include_directories(${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W15C02_ROOT}/tests/foundation)
    target_compile_definitions(${t} PRIVATE NOMINMAX)
    target_compile_features(${t} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
# the callback manager seams are checked on their production owner, ScreenHostsInternal::installChatPrefsHooks
target_link_libraries(w15c_02_binding_test PRIVATE swg_client_screen_hosts)

add_test(NAME w15c_02_binding_test COMMAND w15c_02_binding_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w15c_02_binding_test PROPERTIES TIMEOUT 300)
