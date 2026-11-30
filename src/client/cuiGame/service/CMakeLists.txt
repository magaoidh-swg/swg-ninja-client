# swg_client_cui_service -- the customer service core of the user interface:
#   CuiCSManagerListener (the receiver of the customer service messages: connect, categories, tickets, comments, new ticket activity, knowledge
#   base search and articles; its translation unit also holds the transceiver instantiations and two string id header copies),
#   CustomerServiceCategoryArchive (the wire form of the category list) and
#   CuiKnowledgeBaseManager (the help article tree read from datatables/knowledgebase/filelist.iff).
# swg_client_cui_service_bindings -- CuiServiceBindings: the production Host of CustomerServiceManager (src/client/game/community) and the CuiManagerManager steps; it needs the
#   game (Game, GameNetwork, the player object, the settings), so it is a library of its own: the core above links only the shared libraries and the community managers.
# Top-level integration (after src/client/game/community + commerce, cuiGame/managers + chat + text + overlays + settings, game/core, game/gameNetwork, game/residual and the
# shared libraries):
#     add_subdirectory(src/client/cuiGame/service)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_community swg_client_game_commerce swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_utility
            swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/service needs ${dep}: add src/client/game/community, game/commerce and the shared libraries first")
    endif()
endforeach()

add_library(swg_client_cui_service STATIC
    CuiCSManagerListener.cpp
    CuiKnowledgeBaseManager.cpp
    CustomerServiceCategoryArchive.cpp)
target_include_directories(swg_client_cui_service PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_service PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_service PUBLIC
    swg_client_game_community swg_client_game_commerce swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_utility
    swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
if(MSVC)
    target_compile_options(swg_client_cui_service PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

set(SWG_CUISERVICE_BINDING_DEPS swg_client_cui_service swg_client_cui_settings swg_client_cui_managers swg_client_cui_game_chat swg_client_cui_text swg_client_cui_overlays
    swg_client_userinterface swg_client_ui swg_client_game_core swg_client_game_game_network swg_client_game_object swg_client_game_residual swg_shared_object
    swg_shared_terrain_appearance swg_shared_game_object_template swg_shared_config)
set(SWG_CUISERVICE_BINDINGS_OK TRUE)
foreach(dep ${SWG_CUISERVICE_BINDING_DEPS})
    if(NOT TARGET ${dep})
        message(WARNING "src/client/cuiGame/service: swg_client_cui_service_bindings is not built: ${dep} is missing (add its subdirectory before this one)")
        set(SWG_CUISERVICE_BINDINGS_OK FALSE)
    endif()
endforeach()
if(SWG_CUISERVICE_BINDINGS_OK)
    add_library(swg_client_cui_service_bindings STATIC CuiServiceBindings.cpp)
    target_include_directories(swg_client_cui_service_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(swg_client_cui_service_bindings PUBLIC cxx_std_17)
    target_link_libraries(swg_client_cui_service_bindings PUBLIC ${SWG_CUISERVICE_BINDING_DEPS})
    if(MSVC)
        target_compile_options(swg_client_cui_service_bindings PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
