# swg_client_game_object_template -- the Client*ObjectTemplate classes (createObject only) over the Shared*ObjectTemplate classes, the install order of
# SetupClientGame and the ClientObjectFactory seam for the object classes of other packages.
# Most Client*ObjectTemplate files are generated code (Building, Ship and Weapon are hand written: interior layout, preload manager, weapon effects).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_object)
    message(FATAL_ERROR "src/client/game/objectTemplate needs swg_client_game_object: add_subdirectory(game/object) first")
endif()

add_library(swg_client_game_object_template STATIC
    ClientBattlefieldMarkerObjectTemplate.cpp
    ClientBuildingObjectTemplate.cpp
    ClientCellObjectTemplate.cpp
    ClientConstructionContractObjectTemplate.cpp
    ClientCreatureObjectTemplate.cpp
    ClientFactoryObjectTemplate.cpp
    ClientGroupObjectTemplate.cpp
    ClientGuildObjectTemplate.cpp
    ClientInstallationObjectTemplate.cpp
    ClientIntangibleObjectTemplate.cpp
    ClientManufactureSchematicObjectTemplate.cpp
    ClientMissionObjectTemplate.cpp
    ClientObjectTemplate.cpp
    ClientPlayerObjectTemplate.cpp
    ClientResourceContainerObjectTemplate.cpp
    ClientShipObjectTemplate.cpp
    ClientStaticObjectTemplate.cpp
    ClientTangibleObjectTemplate.cpp
    ClientUniverseObjectTemplate.cpp
    ClientVehicleObjectTemplate.cpp
    ClientWaypointObjectTemplate.cpp
    ClientWeaponObjectTemplate.cpp
    ClientObjectFactory.cpp
    ClientObjectTemplateInstall.cpp
    ClientInteriorPreloadManager.cpp
    ClientObjectTerrainModificationNotification.cpp
    ClientTemplateExternals.cpp)
target_include_directories(swg_client_game_object_template PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_object_template PUBLIC swg_client_game_object swg_shared_utility_services swg_shared_diagnostics)
target_compile_features(swg_client_game_object_template PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_object_template PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
