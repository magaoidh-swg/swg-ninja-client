# Tests of the client's profile root.  Select with: ctest -R ^w22_02_
#   w22_02_profile_root_test          ProfileRoot (the client's --profile-root): seeding from a fake install, the marker, emptying a root of an earlier run, every refusal (nothing is
#                                     deleted), reparse points never followed, install-relative archive paths, the command line option; hand-derived expectations (no assets, no GPU)
# The client's automatic root is described in src/game/client/application/SwgClient/ProfileRoot.h.
get_filename_component(SWG_W2202_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(SWG_W2202_CLIENT_SRC ${SWG_W2202_ROOT}/src/game/client/application/SwgClient)

add_executable(w22_02_profile_root_test profile_root_test.cpp ${SWG_W2202_CLIENT_SRC}/ProfileRoot.cpp ${SWG_W2202_CLIENT_SRC}/CommandLine.cpp)
target_include_directories(w22_02_profile_root_test PRIVATE ${SWG_W2202_CLIENT_SRC})
target_compile_features(w22_02_profile_root_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w22_02_profile_root_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w22_02_profile_root_test COMMAND w22_02_profile_root_test)
set_tests_properties(w22_02_profile_root_test PROPERTIES TIMEOUT 120)
