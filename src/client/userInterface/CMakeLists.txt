# userInterface: the bridge between the UI library (src/client/ui) and the engine (CuiLayer canvases and factories, CuiManager install), the CuiMediator
# base class + factory, the CuiIoWin input claims, CuiMessageBox registry, CuiLoadingManager and CuiSoundManager.
add_library(swg_client_userinterface STATIC
    CuiIoWin.cpp
    CuiLayer.cpp
    CuiLayerRenderer.cpp
    CuiLoadingManager.cpp
    CuiManager.cpp
    CuiManagerManager.cpp
    CuiMediator.cpp
    CuiMediatorFactory.cpp
    CuiMediatorHost.cpp
    CuiMessageBox.cpp
    CuiPopupHelp.cpp
    CuiPopupHelpData.cpp
    CuiSoundCanvas.cpp
    CuiSoundManager.cpp
    MouseCursor.cpp
    UiScale.cpp)   # [ClientImprovements] uiScale (an improvement, no original counterpart)
target_include_directories(swg_client_userinterface PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_userinterface PUBLIC cxx_std_17)
target_link_libraries(swg_client_userinterface PUBLIC swg_client_ui swg_client_graphics_core swg_client_shader swg_shared_localization swg_shared_file
    swg_client_audio swg_client_object swg_shared_utility swg_shared_object swg_shared_ioWin swg_shared_message_dispatch swg_shared_unicode swg_shared_diagnostics
    swg_shared_inputMap swg_shared_foundation swg_client_ui_data   # CuiIoWin owns an InputMap and a MessageQueue
    swg_shared_utility_services)   # CuiIoWin registers the reticleDeadZoneSize LocalMachineOption
# the NetworkStatusManager listener of CuiManager (ErrorMessage, NewbieTutorialRequest) unpacks the two messages
target_link_libraries(swg_client_userinterface PUBLIC swg_shared_archive swg_shared_network_messages swg_shared_network_messages_world)
target_link_libraries(swg_client_userinterface PUBLIC swg_shared_debug)   # UiScale's log line
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_userinterface)
elseif(MSVC)
    target_compile_options(swg_client_userinterface PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
