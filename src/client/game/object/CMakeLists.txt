# swg_client_game_object -- clientGame object classes on sharedObject: ClientObject, TangibleObject, StaticObject, IntangibleObject, UniverseObject, WeaponObject,
# InstallationObject, ResourceContainerObject, ClientWaypointObject + the seams to the neighbouring packages (ClientObjectExternals) and the template tables.
# Needs (all added by the top-level CMakeLists): swg_shared_object, swg_shared_game_object_template
# swg_shared_autodelta, swg_shared_message_dispatch, swg_shared_localization, swg_shared_unicode, swg_shared_container, swg_shared_utility.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_object swg_shared_game_object_template swg_shared_autodelta swg_shared_message_dispatch swg_shared_localization swg_shared_unicode
            swg_shared_container swg_shared_utility swg_shared_archive)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/object needs ${dep}: add the src/shared subdirectories first")
    endif()
endforeach()

add_library(swg_client_game_object STATIC
    PlayerCreationManagerClient.cpp
    ClientObjectExternals.cpp
    ContainerInterface.cpp
    ClientCollisionProperty.cpp
    ClientLights.cpp
    ClientObject.cpp
    TangibleObject.cpp
    StaticObject.cpp
    UniverseObject.cpp
    IntangibleObject.cpp
    WeaponObject.cpp
    InstallationObject.cpp
    ResourceContainerObject.cpp
    ClientWaypointObject.cpp
    ClientObjectTemplateTables.cpp
    CreatureBuildingExternals.cpp
    CreatureMountExternals.cpp
    ClientGameAppearanceEvents.cpp
    CreatureAnimation.cpp
    CreatureWearables.cpp
    TangibleCustomization.cpp
    ClientController.cpp
    CreatureController.cpp
    RemoteCreatureController.cpp
    CreatureObject.cpp
    CreatureMount.cpp
    PlayerObject.cpp
    CellObject.cpp
    BuildingObject.cpp)
target_include_directories(swg_client_game_object PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_object PUBLIC
    swg_shared_object swg_shared_game_object_template swg_shared_autodelta swg_shared_message_dispatch swg_shared_localization swg_shared_unicode
    swg_shared_collision_world swg_client_render_world   # ClientCollisionProperty, the cell and player lights (Light)
    swg_shared_container swg_shared_utility swg_shared_archive swg_shared_skill_system swg_shared_random swg_shared_math swg_shared_game_data
    # creature wearables / customization / animation drive: the skeletal appearance and its controllers (targets defined later in the tree, resolved at
    # generate time; none of them links swg_client_game_object), the playback scripts, the customization data and slot rules, the species appearance table
    swg_client_skeletal_appearance swg_client_animation_controller swg_client_animation_state_graph swg_client_skeletal_animation swg_client_animation
    swg_shared_customization_data swg_shared_game_customization swg_client_game_customization swg_shared_game_player swg_shared_game_data
    swg_shared_game_packaging
    # mounts and vehicles live: the ship slot ids of the seat types, VehicleHoverDynamics::setInitialParams of the vehicle constructor
    swg_shared_game_ship swg_shared_object_dynamics)   # StringId / NetworkId Archive overloads
target_compile_features(swg_client_game_object PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_object PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
