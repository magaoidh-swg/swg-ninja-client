# swg_client_game_image_designer -- the client side of the image designer:
#   ClientImageDesignerManager (+ MyCallback), and the CustomizationManager::MorphParameter class it drives.
# Top-level integration (after src/client/game/object, src/client/game/snapshot, src/shared/game/customization, src/shared/customizationData, src/shared/messageDispatch):
#     add_subdirectory(src/client/game/imageDesigner)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_client_game_snapshot swg_shared_game_customization swg_shared_customization_data swg_shared_message_dispatch
            swg_shared_diagnostics swg_shared_foundation_core swg_shared_object swg_shared_unicode swg_shared_game_object_template)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/imageDesigner needs ${dep}: add the src/shared subdirectories, src/client/game/object and src/client/game/snapshot first")
    endif()
endforeach()

add_library(swg_client_game_image_designer STATIC
    CustomizationMorphParameter.cpp
    ClientImageDesignerManager.cpp)
target_include_directories(swg_client_game_image_designer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_image_designer PUBLIC
    swg_client_game_object swg_client_game_snapshot swg_shared_game_customization swg_shared_customization_data swg_shared_message_dispatch
    swg_shared_diagnostics swg_shared_foundation_core swg_shared_object swg_shared_unicode swg_shared_game_object_template)
target_compile_features(swg_client_game_image_designer PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_image_designer PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
