# Tests of ship destruction and debris: DynamicMeshAppearance and its plane split (MeshSplitter), the DynamicDebrisObject pieces of a
# destroyed ship and ShipObject::splitShipComponent (ShipDebrisSplit).  One regex selects them: ctest -R "^w29_02_".
#   w29_02_unit_test   asset free behaviour tests (expectations derived by hand)
# As part of the top-level build: add_subdirectory(src/client/object/dynamicMesh), add_subdirectory(tests/w29_02) (from tests/CMakeLists.txt).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_object_dynamic_mesh swg_client_game_ship swg_client_game_space_combat)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w29_02 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W2902_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

# ---- unit -------------------------------------------------------------------------------------------------------------------------------------------------
add_executable(w29_02_unit_test w29_02_unit_test.cpp)
target_link_libraries(w29_02_unit_test PRIVATE swg_client_game_space_combat swg_client_game_ship swg_client_object_dynamic_mesh)
target_include_directories(w29_02_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2902_ROOT}/tests/common ${SWG_W2902_ROOT}/tests/clientGraphics)
target_compile_features(w29_02_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w29_02_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
add_test(NAME w29_02_unit_test COMMAND w29_02_unit_test)
set_tests_properties(w29_02_unit_test PROPERTIES TIMEOUT 120)
