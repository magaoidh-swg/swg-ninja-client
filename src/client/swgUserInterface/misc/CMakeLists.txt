# swg_client_swgcui_misc -- the small screens SwgCuiNews and SwgCuiIMEIndicator with their
# registrations (SwgCuiMiscSetup).
# The other pending non space registrations (Credits, StatMigration, IMEInput, DebugInfoPage, BugSubmission, VehicleProto) have no class yet.
# Integration (top level): add_subdirectory(src/client/swgUserInterface/misc) before src/client/swgUserInterface/core; SwgCuiMediatorFactorySetup calls
# SwgCuiMiscSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/misc needs ${dep}: add the src/shared subdirectories, src/client, userInterface and ui first")
    endif()
endforeach()

add_library(swg_client_swgcui_misc STATIC
    CuiIMEIndicator.cpp
    SwgCuiIMEIndicator.cpp
    SwgCuiMiscSetup.cpp
    SwgCuiNews.cpp)
target_include_directories(swg_client_swgcui_misc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_misc PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_misc PUBLIC swg_client_userinterface swg_client_ui_data swg_client_ui swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_misc)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_misc PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
