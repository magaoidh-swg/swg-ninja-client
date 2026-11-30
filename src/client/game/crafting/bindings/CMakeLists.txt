# swg_client_game_crafting_bindings -- the engine binding of ResourceIconManager: the IconAssetProvider over TreeFile,
# AppearanceTemplateList, AsynchronousLoader, SpriteAppearance, StaticShader, Texture and Object / Watcher.
# Top-level integration (after src/client/game/crafting and src/client):  add_subdirectory(src/client/game/crafting/bindings); swg_client_game_core links it and Game::install
# calls ResourceIconBinding::install().
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_crafting swg_client_object swg_client_object_special swg_client_shader swg_client_graphics_core swg_shared_object swg_shared_foundation)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/crafting/bindings needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_crafting_bindings STATIC
    ResourceIconBinding.cpp)
target_include_directories(swg_client_game_crafting_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_crafting_bindings PUBLIC
    swg_client_game_crafting swg_client_object swg_client_object_special swg_client_shader swg_client_graphics_core swg_shared_object swg_shared_foundation)
target_compile_features(swg_client_game_crafting_bindings PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_crafting_bindings PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
