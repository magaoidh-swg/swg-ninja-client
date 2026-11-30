# Object template tests. Standalone:
#   cmake -S tests/objectTemplate -B build/objectTemplate -G Ninja -DCMAKE_BUILD_TYPE=Release
#   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1), then  cmake --build build/objectTemplate && ctest --test-dir build/objectTemplate
# As part of the top-level build: add_subdirectory(src/shared/objectTemplate), add_subdirectory(src/shared/game/objectTemplate)
# and add_subdirectory(tests/objectTemplate).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_object_template_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_OT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_OT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_OT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_object_template)
    add_subdirectory(${SWG_OT_ROOT}/src/shared/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_objectTemplate)
endif()
if(NOT TARGET swg_shared_game_object_template)
    add_subdirectory(${SWG_OT_ROOT}/src/shared/game/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_game_objectTemplate)
endif()

add_executable(objecttemplate_unit_test objecttemplate_unit_test.cpp)
target_link_libraries(objecttemplate_unit_test PRIVATE swg_shared_game_object_template swg_shared_config)
target_include_directories(objecttemplate_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(objecttemplate_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

enable_testing()
add_test(NAME objecttemplate_unit_test COMMAND objecttemplate_unit_test)
