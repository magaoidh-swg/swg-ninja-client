# Tests of the space messages of a Core3 server.  Every test name starts with "w29_01_" (ctest -R ^w29_01_).
#   w29_01_core3_wire_test   asset free: Core3's space messages written byte for byte from Core3's packet writers, decoded by the client's message classes (scene create /
#                            destroy with the hyperspace byte, ShipUpdateTransformMessage, the collision / destroy ship / hyperspace messages, the controller messages 0x41D,
#                            0x3FE, 0x42D, 0x42E, 0x42F), and the client's 0x41C parsed as Core3's JtlShipListRequestCallback parses it
# As part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)

get_filename_component(SWG_W2901_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the wire formats (asset free) ------------------------------------------------------------------------------------------------------------------------------
add_executable(w29_01_core3_wire_test w29_01_core3_wire_test.cpp)
target_link_libraries(w29_01_core3_wire_test PRIVATE swg_shared_network_messages swg_shared_network_messages_world swg_shared_math swg_shared_foundation)
target_include_directories(w29_01_core3_wire_test PRIVATE ${SWG_W2901_ROOT}/tests/foundation)
target_compile_features(w29_01_core3_wire_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w29_01_core3_wire_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
add_test(NAME w29_01_core3_wire_test COMMAND w29_01_core3_wire_test)
set_tests_properties(w29_01_core3_wire_test PROPERTIES TIMEOUT 120)
