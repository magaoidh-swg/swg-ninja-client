# sharedObject core tests.  Standalone:
#   cmake -S tests/object -B build/object -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/object --target object_unit_test object_world_test object_alter_scheduler_test && ctest --test-dir build/object --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/object) and add_subdirectory(tests/object).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_object_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_OBJT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_OBJT_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()

enable_testing()

add_executable(object_unit_test object_unit_test.cpp)
target_link_libraries(object_unit_test PRIVATE swg_shared_object)
target_include_directories(object_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_OBJT_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(object_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME object_unit_test COMMAND object_unit_test)
set_tests_properties(object_unit_test PROPERTIES TIMEOUT 120)

# object_world_test: ObjectList (model based) and World (notifications, lists, queue, remove).  Hermetic.
add_executable(object_world_test object_world_test.cpp)
target_link_libraries(object_world_test PRIVATE swg_shared_object swg_shared_message_dispatch)
target_include_directories(object_world_test PRIVATE ${SWG_OBJT_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(object_world_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME object_world_test COMMAND object_world_test)
set_tests_properties(object_world_test PROPERTIES TIMEOUT 120)

# object_alter_scheduler_test: AlterScheduler against an independent list model (random submit / remove / alter / conclude programs).  Hermetic.
add_executable(object_alter_scheduler_test object_alter_scheduler_test.cpp)
target_link_libraries(object_alter_scheduler_test PRIVATE swg_shared_object swg_shared_message_dispatch)
target_include_directories(object_alter_scheduler_test PRIVATE ${SWG_OBJT_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(object_alter_scheduler_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME object_alter_scheduler_test COMMAND object_alter_scheduler_test)
set_tests_properties(object_alter_scheduler_test PROPERTIES TIMEOUT 120)
