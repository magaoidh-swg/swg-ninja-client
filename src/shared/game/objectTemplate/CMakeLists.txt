# Shared*ObjectTemplate classes (24 templates + 6 nested struct templates) and the SharedObjectTemplateInterface.
# Most files are GENERATED from a specification of the templates; the generator is not part of this repository.
# Integrate from the top level with (after add_subdirectory(src/shared) and add_subdirectory(src/shared/objectTemplate)):
#     add_subdirectory(src/shared/game/objectTemplate)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_object_template)
    message(FATAL_ERROR "src/shared/game/objectTemplate needs swg_shared_object_template: add_subdirectory(src/shared/objectTemplate) first")
endif()

add_library(swg_shared_game_object_template STATIC
    SharedBattlefieldMarkerObjectTemplate.cpp
    SharedBuildingObjectTemplate.cpp
    SharedCellObjectTemplate.cpp
    SharedConstructionContractObjectTemplate.cpp
    SharedCreatureObjectTemplate.cpp
    SharedDraftSchematicObjectTemplate.cpp
    SharedFactoryObjectTemplate.cpp
    SharedGroupObjectTemplate.cpp
    SharedGuildObjectTemplate.cpp
    SharedInstallationObjectTemplate.cpp
    SharedIntangibleObjectTemplate.cpp
    SharedManufactureSchematicObjectTemplate.cpp
    SharedMissionObjectTemplate.cpp
    SharedObjectTemplate.cpp
    SharedObjectTemplateClientData.cpp
    SharedObjectTemplateInstall.cpp
    SharedObjectTemplateInterface.cpp
    SharedPlayerObjectTemplate.cpp
    SharedResourceContainerObjectTemplate.cpp
    SharedShipObjectTemplate.cpp
    SharedStaticObjectTemplate.cpp
    SharedTangibleObjectTemplate.cpp
    SharedTerrainSurfaceObjectTemplate.cpp
    SharedUniverseObjectTemplate.cpp
    SharedVehicleObjectTemplate.cpp
    SharedWaypointObjectTemplate.cpp
    SharedWeaponObjectTemplate.cpp)
target_include_directories(swg_shared_game_object_template PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_game_object_template PUBLIC swg_shared_object_template swg_shared_object_dynamics swg_shared_utility swg_shared_container)   # SharedObjectTemplate::postLoad fetches the slot / arrangement descriptors
target_compile_features(swg_shared_game_object_template PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_game_object_template PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
