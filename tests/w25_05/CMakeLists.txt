# Tests of the machine options of a profile root.  Every test name starts with "w25_05_" (ctest -R ^w25_05_).
#   w25_05_profile_seed_test          ProfileRoot::prepare with SeedOptions (defaults / a file / the install's on request / a missing file refused) and --machine-options; hand-derived
#                                     expectations on a fake install (no assets, no GPU)
get_filename_component(SWG_W25_05_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(SWG_W25_05_CLIENT_SRC ${SWG_W25_05_ROOT}/src/game/client/application/SwgClient)

# ---- the seed of a profile root (unit) ----------------------------------------------------------------------------------------------------------------
add_executable(w25_05_profile_seed_test w25_05_profile_seed_test.cpp ${SWG_W25_05_CLIENT_SRC}/ProfileRoot.cpp ${SWG_W25_05_CLIENT_SRC}/CommandLine.cpp)
target_include_directories(w25_05_profile_seed_test PRIVATE ${SWG_W25_05_CLIENT_SRC})
target_compile_features(w25_05_profile_seed_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w25_05_profile_seed_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w25_05_profile_seed_test COMMAND w25_05_profile_seed_test)
set_tests_properties(w25_05_profile_seed_test PROPERTIES TIMEOUT 120)
