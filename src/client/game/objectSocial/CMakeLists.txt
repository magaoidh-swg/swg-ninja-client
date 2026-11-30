# swg_client_game_object_social -- clientGame social object classes on the UniverseObject / IntangibleObject bases: GroupObject, GuildObject, ClientMissionObject
# (+ the seams to the neighbouring packages, ObjectSocialExternals, and the ClientObjectFactory binding).
# Needs (all added by the top-level CMakeLists): swg_client_game_object, swg_client_game_object_template, swg_shared_game_packaging, swg_shared_autodelta,
# swg_shared_message_dispatch, swg_shared_localization, swg_shared_unicode, swg_shared_foundation.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_client_game_object_template swg_shared_game_packaging swg_shared_autodelta swg_shared_message_dispatch
            swg_shared_localization swg_shared_unicode)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/objectSocial needs ${dep}: add the src/shared subdirectories and src/client first")
    endif()
endforeach()

add_library(swg_client_game_object_social STATIC
    ObjectSocialExternals.cpp
    GroupObject.cpp
    GuildObject.cpp
    ClientMissionObject.cpp)
target_include_directories(swg_client_game_object_social PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_object_social PUBLIC
    swg_client_game_object swg_client_game_object_template swg_shared_game_packaging swg_shared_autodelta swg_shared_message_dispatch
    swg_shared_localization swg_shared_unicode)
target_compile_features(swg_client_game_object_social PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_object_social PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
