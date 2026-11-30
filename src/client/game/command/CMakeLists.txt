# swg_client_game_command -- clientGame command layer: ClientCommandQueue (+Entry), ClientStringIds, ClientMacroManager,
# AwayFromKeyBoardManager, ChatLogManager, AlarmManager.
# Top-level integration (after src/shared/game/data, src/shared/localization, src/shared/messageDispatch):
#     add_subdirectory(src/shared/commandParser)
#     add_subdirectory(src/client/game/command)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_command CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CGC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared (terrain) links it
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_shared_message_dispatch)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()
if(NOT TARGET swg_shared_utility_services)   # IffWriter, CurrentUserOptionManager
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/utility/services ${CMAKE_BINARY_DIR}/src_shared_utility_services)
endif()
if(NOT TARGET swg_shared_ioWin)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/ioWin ${CMAKE_BINARY_DIR}/src_shared_ioWin)
endif()
if(NOT TARGET swg_shared_inputMap)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/inputMap ${CMAKE_BINARY_DIR}/src_shared_inputMap)
endif()
if(NOT TARGET swg_shared_game_data)
    add_subdirectory(${SWG_CGC_ROOT}/src/shared/game/data ${CMAKE_BINARY_DIR}/src_shared_game_data)
endif()

if(NOT TARGET swg_client_game_command)
    add_library(swg_client_game_command STATIC
        ClientStringIds.cpp
        ClientCommandQueue.cpp
        CuiStringIdsAlarm.cpp
        AlarmManager.cpp
        AwayFromKeyBoardManager.cpp
        ChatLogManager.cpp
        ClientCommandTables.cpp
        ClientMacroManager.cpp)
    target_include_directories(swg_client_game_command PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_game_command PUBLIC swg_shared_game_data swg_shared_localization swg_shared_message_dispatch swg_shared_unicode
                          swg_shared_inputMap swg_shared_utility_services swg_shared_file swg_shared_foundation_core swg_shared_foundation)
    target_compile_features(swg_client_game_command PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_game_command PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
