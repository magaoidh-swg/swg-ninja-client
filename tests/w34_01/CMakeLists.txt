# Cheaper per-frame object alters in crowded scenes ([ClientImprovements] fastAlters).  Every test is named w34_01_* (ctest -R ^w34_01_).
#
#   w34_01_scheduler_test       hermetic: random submit / remove / script / alter programs run with the switch off, on, on with the verification and flipping before every
#                               pass; every record (alter calls with their exact elapsed times, concludes, deletions, the hook, the clock, the whole schedule in order,
#                               every object's list membership) equals the v1.0 run's; the fast runs used the next frame list, the v1.0 runs never
get_filename_component(SWG_W34_01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(w34_01_scheduler_test w34_01_scheduler_test.cpp)
target_link_libraries(w34_01_scheduler_test PRIVATE swg_shared_object swg_shared_message_dispatch swg_shared_fast_alters)
target_include_directories(w34_01_scheduler_test PRIVATE ${SWG_W34_01_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(w34_01_scheduler_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w34_01_scheduler_test COMMAND w34_01_scheduler_test)
set_tests_properties(w34_01_scheduler_test PROPERTIES TIMEOUT 300)
