# Tests (build flags, defaults, cleanup).  Every test name starts with "w15c_03_" (ctest -R "^w15c_03_").
#   w15c_03_defaults_test   AppearanceTemplateList::install(.., ensureDefaultAppearanceExists = true) Fatals when appearance/defaultappearance.apt is missing and passes when it
#                           exists; SetupClientObject::Data hook default; the SetupSharedObjectCore::Data defaults
#   w15c_03_large_address_aware_test   the PE header of SwgClient(_r).exe carries IMAGE_FILE_LARGE_ADDRESS_AWARE (0x20)
if(NOT TARGET swg_shared_object OR NOT TARGET swg_client_object_setup)
    message(STATUS "tests/w15c_03: swg_shared_object / swg_client_object_setup not configured -- skipped")
    return()
endif()
add_executable(w15c_03_defaults_test w15c_03_defaults_test.cpp)
target_link_libraries(w15c_03_defaults_test PRIVATE swg_client_object_setup swg_client_object swg_shared_object swg_shared_config swg_shared_foundation)
target_include_directories(w15c_03_defaults_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../foundation)
target_compile_features(w15c_03_defaults_test PRIVATE cxx_std_17)
add_test(NAME w15c_03_defaults_test COMMAND w15c_03_defaults_test)

if(TARGET SwgClient)
    add_executable(w15c_03_large_address_aware_test w15c_03_large_address_aware_test.cpp)
    target_compile_features(w15c_03_large_address_aware_test PRIVATE cxx_std_17)
    add_dependencies(w15c_03_large_address_aware_test SwgClient)
    add_test(NAME w15c_03_large_address_aware_test COMMAND w15c_03_large_address_aware_test "$<TARGET_FILE:SwgClient>")
endif()
