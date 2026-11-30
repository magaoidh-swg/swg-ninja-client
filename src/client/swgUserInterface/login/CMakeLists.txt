# swgUserInterface/login: the SwgCui login and character-select screens (login page, cluster list, avatar list, delete confirmation, scene selection, splash,
# loading ground, server disconnected) plus the data layer under them (CuiLoginManager: cluster / avatar tables, pings, permissions; CuiCachedAvatarManager: the
# character list file and the Cached Avatar Data files).  They run on the existing LoginFlow / GameNetworkMessage layer (no second connection stack): the
# application hands them the login-phase messages (CuiLoginManager::Listener) and installs the game services in SwgCuiLoginHost.
add_library(swg_client_swgcui_login STATIC
    CuiCachedAvatarManager.cpp
    CuiLoginManager.cpp
    SwgCuiAvatarSelection.cpp
    SwgCuiClusterSelection.cpp
    SwgCuiDeleteAvatarConfirmation.cpp
    SwgCuiLoginConfig.cpp
    SwgCuiLoadingGround.cpp
    SwgCuiLoadingSpace.cpp
    SwgCuiLoginHost.cpp
    SwgCuiLoginScreen.cpp
    SwgCuiLoginSetup.cpp
    SwgCuiPageGroup.cpp
    SwgCuiSceneSelection.cpp
    SwgCuiServerDisconnected.cpp
    SwgCuiSplash.cpp)
target_include_directories(swg_client_swgcui_login PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_login PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_login PUBLIC swg_client_userinterface swg_client_ui_data swg_client_ui swg_shared_network_messages swg_shared_random
    swg_shared_localization swg_shared_message_dispatch swg_shared_unicode swg_shared_config swg_shared_diagnostics swg_shared_foundation)
if(TARGET swg_shared_network_messages_world)
    target_link_libraries(swg_client_swgcui_login PUBLIC swg_shared_network_messages_world)
endif()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_login)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_login PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
