# sharedXml / sharedRegex tests.  Standalone:
#   cmake -S tests/xml -B build/xml -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/xml && ctest --test-dir build/xml
# As part of the top-level build: add_subdirectory(src/shared/xml), add_subdirectory(src/shared/regex), add_subdirectory(tests/xml).
#
# xml_unit_test : XmlTreeNode rules and Fatal texts, XmlTreeDocument / XmlTreeDocumentList caching and reference counting (stub libxml2 backend),
#                 SetupSharedXml / SetupSharedRegex install rules.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_xml_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_XMLT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_XMLT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_XMLT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared (terrain) links it
    add_subdirectory(${SWG_XMLT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_xml)
    add_subdirectory(${SWG_XMLT_ROOT}/src/shared/xml ${CMAKE_BINARY_DIR}/src_shared_xml)
endif()
if(NOT TARGET swg_shared_regex)
    add_subdirectory(${SWG_XMLT_ROOT}/src/shared/regex ${CMAKE_BINARY_DIR}/src_shared_regex)
endif()

enable_testing()

add_executable(xml_unit_test xml_unit_test.cpp)
target_link_libraries(xml_unit_test PRIVATE swg_shared_xml swg_shared_regex)
target_include_directories(xml_unit_test PRIVATE ${SWG_XMLT_ROOT}/tests/foundation)
target_compile_features(xml_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(xml_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME xml_unit_test COMMAND xml_unit_test)
set_tests_properties(xml_unit_test PROPERTIES TIMEOUT 120)
