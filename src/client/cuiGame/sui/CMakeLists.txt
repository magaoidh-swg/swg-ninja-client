# swg_client_cui_sui -- the server driven (SUI) pages of the client:
#   CuiDataDrivenPageManager (the SuiCreatePageMessage / SuiUpdatePageMessage / SuiForceClosePage binding), CuiDataDrivenPage
#   and its CuiDataDrivenPageListener.
#
# Integration (top level): add_subdirectory(src/client/cuiGame/sui) after src/client/cuiGame/managers, swgUserInterface/hud and game/commerce / game/community;
# add_subdirectory(cuiSuiDialogs) in tests/CMakeLists.txt.  The network send goes through CuiManagersHost (GameNetwork::send), the workspace through CuiMediatorHost.
foreach(dep swg_client_cui_managers swg_client_hud swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_game_community swg_client_game_commerce
            swg_shared_game_packaging swg_shared_network_messages_chat swg_shared_message_dispatch)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/sui needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_sui STATIC
    CuiDataDrivenPage.cpp
    CuiDataDrivenPageListener.cpp
    CuiDataDrivenPageManager.cpp)
target_include_directories(swg_client_cui_sui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_sui PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_sui PUBLIC swg_client_cui_managers swg_client_hud swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_game_community
    swg_client_game_commerce swg_shared_game_packaging swg_shared_network_messages_chat swg_shared_message_dispatch swg_shared_unicode swg_shared_diagnostics)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_sui)
elseif(MSVC)
    target_compile_options(swg_client_cui_sui PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
