# Tests of the bounded caches and of the memory census tools.  Every test name starts with "w31_05_" (ctest -R ^w31_05_).
#   w31_05_bounded_caches_test   [ClientImprovements] boundedCaches (BoundedCaches.h) with the real ConfigFile and the exe side of the graphics plugin's config services
#                                (DllExportBridge::getKeyInt): the switch, the improved default of [Direct3d9] dynamicIndexBufferSize (0x400 instead of the plugin's 0x40),
#                                a configured value wins, enabled=0 / boundedCaches=0 / no ConfigFile answer as v1.0, the other keys untouched
#   w31_05_census_test           the measurement tools: RuntimeProbe::readMemoryBreakdown / readNonHeapAllocations against VirtualAlloc and malloc blocks of known sizes,
#                                UIBaseObject::GetLiveObjectCensus (SWG_UI_CENSUS=1) on a UI tree built by hand
cmake_minimum_required(VERSION 3.16)

add_executable(w31_05_bounded_caches_test w31_05_bounded_caches_test.cpp)
target_link_libraries(w31_05_bounded_caches_test PRIVATE swg_shared_bounded_caches swg_client_graphics swg_shared_config)
target_compile_features(w31_05_bounded_caches_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w31_05_bounded_caches_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w31_05_bounded_caches_test COMMAND w31_05_bounded_caches_test)
set_tests_properties(w31_05_bounded_caches_test PROPERTIES TIMEOUT 120)

add_executable(w31_05_census_test w31_05_census_test.cpp)
target_link_libraries(w31_05_census_test PRIVATE swg_shared_runtime_probe swg_client_ui)
target_compile_features(w31_05_census_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w31_05_census_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w31_05_census_test COMMAND w31_05_census_test)
set_tests_properties(w31_05_census_test PROPERTIES TIMEOUT 120 ENVIRONMENT "SWG_UI_CENSUS=1")
