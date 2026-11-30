# swgUserInterface/space/hud: the space HUD -- SwgCuiHudSpace (HudSpace), SwgCuiHudWindowManagerSpace, SwgCuiHudActionSpace, SwgCuiShipReticle
# with its CuiArcGuage gauges, SwgCuiSpaceMissileCount, SwgCuiStatusSpace and the debug windows CuiShipInfo / CuiShipSelfInfo / CuiShipTargetInfo, their factory registrations
# (SwgCuiSpaceHudSetup) and the seam to the game (SpaceHud::Host).
foreach(dep swg_client_hud swg_client_toolbar swg_client_userinterface swg_client_ui swg_client_cui_overlays swg_shared_network_messages_world swg_shared_message_dispatch
            swg_shared_unicode swg_shared_diagnostics swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/space/hud needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_swgcui_space_hud STATIC
    CuiArcGuage.cpp
    CuiShipInfo.cpp
    SpaceHudHost.cpp
    SwgCuiHudActionSpace.cpp
    SwgCuiHudSpace.cpp
    SwgCuiHudWindowManagerSpace.cpp
    SwgCuiShipReticle.cpp
    SwgCuiSpaceHudSetup.cpp
    SwgCuiSpaceMissileCount.cpp
    SwgCuiStatusSpace.cpp)
target_include_directories(swg_client_swgcui_space_hud PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_space_hud PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_space_hud PUBLIC swg_client_hud swg_client_toolbar swg_client_userinterface swg_client_ui swg_client_cui_overlays
    swg_shared_network_messages_world swg_shared_message_dispatch swg_shared_unicode swg_shared_diagnostics swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_space_hud)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_space_hud PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
