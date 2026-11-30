# The wire type guards of the network code.
#
#   w64b_05_wire_types_test        Archive widths, the overload set of Archive.h, no architecture dependent member type or unconverted size in the sources
get_filename_component(SWG_NW_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(w64b_05_wire_types_test w64b_05_wire_types_test.cpp)
target_link_libraries(w64b_05_wire_types_test PRIVATE swg_shared_archive)
if(MSVC)
    target_compile_options(w64b_05_wire_types_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w64b_05_wire_types_test COMMAND w64b_05_wire_types_test "${SWG_NW_ROOT}/src/shared/network")
set_tests_properties(w64b_05_wire_types_test PROPERTIES TIMEOUT 120)
