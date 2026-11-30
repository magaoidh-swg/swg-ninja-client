# SwgClientSetup -- the client's options editor and launcher (the replacement for SWGEmu_Setup.exe, the "SwgClientSetup MFC Application").
#
#   swg_client_setup_logic  everything that does not open a window: options.cfg, hardware detection and the machine description, the
#                           SwgClient registry values, command line, launch checks, crash-dump and survey reporting (tests link this)
#   SwgClientSetup          the Win32 dialogs (plain Win32 on the original's dialog templates; MFC is not used) -> SwgClientSetup_r.exe
#   swg_setup_extract_icon  build tool: writes the original's application icon from ${SWG_CLIENT_DIR}/SWGEmu_Setup.exe into the build tree;
#                           defined only when that file exists, so a build without it does not compile the tool
enable_language(RC)

add_library(swg_client_setup_logic STATIC
    SetupText.cpp SetupLog.cpp SetupStrings.cpp HardwareInfo.cpp HardwareDetect.cpp Options.cpp ClientRegistry.cpp CommandLine.cpp
    LaunchChecks.cpp Reporting.cpp)
target_include_directories(swg_client_setup_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(swg_client_setup_logic PUBLIC UNICODE _UNICODE)
target_link_libraries(swg_client_setup_logic PUBLIC d3d9 ddraw dinput8 dxguid ole32 oleaut32 advapi32 user32)
target_link_libraries(swg_client_setup_logic PUBLIC dxgi)   # the real dedicated video memory (HardwareDetect.cpp)
# the keys of the "Visual quality" page (the picture upgrades), their ranges and texts
target_sources(swg_client_setup_logic PRIVATE VisualQuality.cpp)
target_compile_options(swg_client_setup_logic PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
# The renderer choice of the Graphics page (x64 only): RendererChoice.cpp checks for a Vulkan driver and for the DXVK library beside the client.
# Without SWG_VULKAN (x86, or x64 with it OFF) nothing of this exists and the setup is as the original.
if(SWG_VULKAN)
    target_sources(swg_client_setup_logic PRIVATE RendererChoice.cpp)
    target_compile_definitions(swg_client_setup_logic PUBLIC SWG_SETUP_VULKAN_CHOICE)
endif()

# the application icon: extracted at build time, never committed
set(SWG_SETUP_ORIGINAL_EXE "${SWG_CLIENT_DIR}/SWGEmu_Setup.exe")
set(SWG_SETUP_RC_DEFINES "")
if(SWG_CLIENT_DIR AND EXISTS "${SWG_SETUP_ORIGINAL_EXE}")
    add_executable(swg_setup_extract_icon ExtractIcon.cpp)
    target_compile_options(swg_setup_extract_icon PRIVATE /W4 /utf-8)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/SwgClientSetup.ico
        COMMAND swg_setup_extract_icon "${SWG_SETUP_ORIGINAL_EXE}" "${CMAKE_CURRENT_BINARY_DIR}/SwgClientSetup.ico"
        DEPENDS swg_setup_extract_icon "${SWG_SETUP_ORIGINAL_EXE}"
        COMMENT "Extracting the SwgClientSetup icon from ${SWG_SETUP_ORIGINAL_EXE}")
    set(SWG_SETUP_ICON ${CMAKE_CURRENT_BINARY_DIR}/SwgClientSetup.ico)
    set(SWG_SETUP_RC_DEFINES SWG_SETUP_HAVE_ICON)
else()
    if(SWG_CLIENT_DIR)
        message(STATUS "SwgClientSetup: ${SWG_SETUP_ORIGINAL_EXE} not found, building without the application icon")
    endif()
    set(SWG_SETUP_ICON "")
endif()

add_executable(SwgClientSetup WIN32
    SwgClientSetupApp.cpp SetupUi.cpp SetupDialogs.cpp SetupPages.cpp SetupMainDialog.cpp SwgClientSetup.rc ${SWG_SETUP_ICON})
set_target_properties(SwgClientSetup PROPERTIES OUTPUT_NAME SwgClientSetup_r)
target_include_directories(SwgClientSetup PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(SwgClientSetup PRIVATE $<$<COMPILE_LANGUAGE:RC>:${SWG_SETUP_RC_DEFINES}>)
target_link_libraries(SwgClientSetup PRIVATE swg_client_setup_logic comctl32 shell32 gdi32)
target_compile_options(SwgClientSetup PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /D_CRT_SECURE_NO_WARNINGS /utf-8>)
if(SWG_SETUP_ICON)
    set_source_files_properties(SwgClientSetup.rc PROPERTIES OBJECT_DEPENDS ${SWG_SETUP_ICON})
endif()
