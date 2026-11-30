# Exe-side half of the graphics plugin ABI: the "DllExport" services the plugin calls back into.
# DllExportAbi.cpp/DllExport.cpp export the plugin's imported names under their exact MSVC-mangled names from every exe that links this
# library (SwgClient_r.exe and the test programs that link it). Foundation services are the real swg_shared_foundation_core classes.
# The Graphics front end itself is swg_client_graphics_core (src/client/graphics/core); the skeleton `namespace Graphics` that used to live
# here was retired at the client-graphics-core integration.
add_library(swg_client_graphics STATIC DllExport.cpp DllExportAbi.cpp)
target_include_directories(swg_client_graphics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_graphics PUBLIC swg_shared_foundation_core swg_shared_debug swg_shared_config)
# improved: [ClientImprovements] boundedCaches, the default of the plugin's [Direct3d9] dynamicIndexBufferSize (DllExportBridge::getKeyInt)
target_link_libraries(swg_client_graphics PUBLIC swg_shared_bounded_caches)
swg_target_warnings(swg_client_graphics)

# Hook-based stand-ins for the 11 exports whose real classes live in swg_client_graphics_core and the 7 of swg_client_shader
# (DllExportGraphicsCoreStandIns.cpp, DllExportShaderStandIns.cpp).
# OBJECT library: linked only by programs that host a plugin without the engine (the tests); SwgClient exports the real classes instead.
add_library(swg_client_graphics_standins OBJECT DllExportGraphicsCoreStandIns.cpp DllExportShaderStandIns.cpp)
target_include_directories(swg_client_graphics_standins PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_graphics_standins PUBLIC swg_client_graphics)
swg_target_warnings(swg_client_graphics_standins)
