# swg_client_game_manufacture -- clientGame manufacture schematic classes: ManufactureSchematicObject (+ its variable callbacks and notifications),
# ClientManufactureSchematicSynchronizedUi (the crafting session's ingredient / experiment / customization package) and the MessageQueueCraftFillSlot
# controller message.
# Top-level integration (after src/client [-> src/client/game/object, objectTemplate], src/shared/game/resource, game/packaging, customizationData, autoDelta
# and src/client/game/crafting):  add_subdirectory(src/client/game/manufacture)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_client_game_object_template swg_shared_game_object_template swg_shared_object_template swg_shared_object
            swg_shared_customization_data swg_shared_game_resource swg_shared_game_packaging swg_shared_autodelta swg_shared_message_dispatch
            swg_shared_localization swg_shared_unicode swg_shared_foundation_core swg_shared_foundation)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/manufacture needs ${dep}: add the src/shared subdirectories, src/shared/game/resource and src/client first")
    endif()
endforeach()

add_library(swg_client_game_manufacture STATIC
    ManufactureExternals.cpp
    ClientManufactureSchematicSynchronizedUi.cpp
    ManufactureSchematicObject.cpp)
target_include_directories(swg_client_game_manufacture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_manufacture PUBLIC
    swg_client_game_object swg_client_game_object_template swg_shared_game_object_template swg_shared_object_template swg_shared_object
    swg_shared_customization_data swg_shared_game_resource swg_shared_game_packaging swg_shared_autodelta swg_shared_message_dispatch
    swg_shared_localization swg_shared_unicode swg_shared_foundation_core swg_shared_foundation)
target_compile_features(swg_client_game_manufacture PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_manufacture PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
