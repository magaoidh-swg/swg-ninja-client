# The settings of every visual upgrade of the Direct3D 9 plugin and the game's markers.  Every test name starts with "dxv_k1_" (ctest -R ^dxv_k1_).
# No device, no window.
#   dxv_k1_settings_test   the keys (src/client/graphics/Direct3d9/Direct3d9SceneSettings.h) through the exe's own ConfigFile exports: defaults, enabled=0
#                          reads nothing, every key at and around the edges of its range, the words (renderScaleFilter, aa=smaa), the keys read only under a
#                          condition, the log lines; the shadow marker's rule (Direct3d9SoftShadows.h)
#   dxv_k1_exports_test    the game's lookup (Graphics::sceneLayer / Graphics::shadowAlpha) finds Recon_SceneLayer and Recon_ShadowAlpha in recon_s207_r.dll,
#                          calls them with the game's arguments, calls nothing in a module without them; the plugin answers 0 at the defaults.  SKIP 77 without
#                          the plugin
if(TARGET swg_d3d9_scene_settings AND TARGET swg_client_graphics)
    add_executable(dxv_k1_settings_test dxv_k1_settings_test.cpp)
    target_link_libraries(dxv_k1_settings_test PRIVATE swg_d3d9_scene_settings swg_client_graphics swg_shared_config swg_shared_foundation_core)
    target_compile_features(dxv_k1_settings_test PRIVATE cxx_std_17)
    swg_target_warnings(dxv_k1_settings_test)
    add_test(NAME dxv_k1_settings_test COMMAND dxv_k1_settings_test)
    set_tests_properties(dxv_k1_settings_test PROPERTIES TIMEOUT 60)
endif()

if(TARGET swg_client_graphics_core AND TARGET recon_s207_r)
    add_executable(dxv_k1_exports_test dxv_k1_exports_test.cpp)
    target_link_libraries(dxv_k1_exports_test PRIVATE swg_client_graphics_core)
    target_include_directories(dxv_k1_exports_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/clientGraphics)
    target_compile_features(dxv_k1_exports_test PRIVATE cxx_std_17)
    add_dependencies(dxv_k1_exports_test recon_s207_r)
    swg_target_warnings(dxv_k1_exports_test)
    add_test(NAME dxv_k1_exports_test COMMAND dxv_k1_exports_test --plugin "$<TARGET_FILE:recon_s207_r>")
    set_tests_properties(dxv_k1_exports_test PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endif()
