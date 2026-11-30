# swg_shared_game_draft_schematic_group -- sharedGame DraftSchematicGroupManager (group name -> draft schematic crc pairs from the schematic_group datatable).
# install, getGroups, getSchematicsForGroup
# Top-level integration (after src/shared/utility, unicode and src/shared/game/data):  add_subdirectory(src/shared/game/draftSchematicGroup)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_utility swg_shared_unicode swg_shared_game_data swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/shared/game/draftSchematicGroup needs ${dep}: add the src/shared libraries first")
    endif()
endforeach()

add_library(swg_shared_game_draft_schematic_group STATIC DraftSchematicGroupManager.cpp)
target_include_directories(swg_shared_game_draft_schematic_group PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_game_draft_schematic_group PUBLIC swg_shared_utility swg_shared_unicode swg_shared_game_data swg_shared_foundation_core)
target_compile_features(swg_shared_game_draft_schematic_group PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_game_draft_schematic_group PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
