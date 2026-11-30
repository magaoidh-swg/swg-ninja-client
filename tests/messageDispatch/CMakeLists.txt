# sharedMessageDispatch / Archive AutoDelta tests.  Standalone:
#   cmake -S tests/messageDispatch -B build/messageDispatch -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/messageDispatch && ctest --test-dir build/messageDispatch
# As part of the top-level build: add_subdirectory(src/shared/messageDispatch), add_subdirectory(src/shared/autoDelta),
# add_subdirectory(tests/messageDispatch).
#
# messagedispatch_unit_test : behaviour of Emitter / Receiver / MessageManager / Transceiver / Callback.
# autodelta_unit_test       : AutoDeltaByteStream / AutoDeltaVariable / containers.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_messagedispatch_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_MDT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_MDT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_archive)
    add_subdirectory(${SWG_MDT_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_message_dispatch)
    add_subdirectory(${SWG_MDT_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()
if(EXISTS ${SWG_MDT_ROOT}/src/shared/autoDelta/CMakeLists.txt AND NOT TARGET swg_shared_autodelta)
    add_subdirectory(${SWG_MDT_ROOT}/src/shared/autoDelta ${CMAKE_BINARY_DIR}/src_shared_autoDelta)
endif()

# the assertion helpers (TestHarness.h) are shared with tests/localization
set(SWG_LOWIMAGE_SRC "${SWG_MDT_ROOT}/tests/localization/lowimage")

enable_testing()

add_executable(messagedispatch_unit_test messagedispatch_unit_test.cpp)
target_link_libraries(messagedispatch_unit_test PRIVATE swg_shared_message_dispatch)
target_include_directories(messagedispatch_unit_test PRIVATE ${SWG_LOWIMAGE_SRC})
target_compile_options(messagedispatch_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME messagedispatch_unit_test COMMAND messagedispatch_unit_test)
set_tests_properties(messagedispatch_unit_test PROPERTIES TIMEOUT 120)

# ---- AutoDelta unit tests --------------------------------------------------------------------------------------------------
if(TARGET swg_shared_autodelta)
    add_executable(autodelta_unit_test autodelta_unit_test.cpp)
    target_link_libraries(autodelta_unit_test PRIVATE swg_shared_autodelta)
    target_include_directories(autodelta_unit_test PRIVATE ${SWG_LOWIMAGE_SRC})
    target_compile_options(autodelta_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    add_test(NAME autodelta_unit_test COMMAND autodelta_unit_test)
    set_tests_properties(autodelta_unit_test PROPERTIES TIMEOUT 120)
endif()
