# Tests of the run time probe and of the attribute requests of a datapad with more than 1000 objects.  Every test name starts with
# "w26_07_" (ctest -R ^w26_07_).
#   w26_07_runtime_probe_test      RuntimeProbe (the "[perf]" lines): the sampling interval, the frame time mean / maximum, the counters, the process statistics against the
#                                  operating system's own answers (a known 64 MB commit, 40 handles, one thread more), the log line; the sampling profiler: a region spent in
#                                  one function names that function in >= 70 % of its samples
#   w26_07_attribute_batch_test    ObjectAttributeManager with a large datapad (1606 draft schematic icons + 41 inventory icons): the original's rules of
#                                  one getAttributesBatch per frame with exactly the requested ids in the set's order, none repeated, nothing in quiet frames
#                                  (the original has no batch limit; Core3 caps a batch at 1000)

# ---- the run time probe (unit) ----------------------------------------------------------------------------------------------------------------------------------
add_executable(w26_07_runtime_probe_test w26_07_runtime_probe_test.cpp)
target_link_libraries(w26_07_runtime_probe_test PRIVATE swg_shared_runtime_probe swg_shared_debug)
target_link_options(w26_07_runtime_probe_test PRIVATE /DEBUG)   # a PDB with the public symbols: the profiler test names its busy function
target_compile_features(w26_07_runtime_probe_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w26_07_runtime_probe_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w26_07_runtime_probe_test COMMAND w26_07_runtime_probe_test)
set_tests_properties(w26_07_runtime_probe_test PROPERTIES TIMEOUT 120)

# ---- the attribute requests of a datapad with more than 1000 objects (unit) ---------------------------------------------------------------------------------------
add_executable(w26_07_attribute_batch_test w26_07_attribute_batch_test.cpp)
target_link_libraries(w26_07_attribute_batch_test PRIVATE swg_client_game_datapad swg_client_game_object swg_client_game_object_template swg_shared_game_packaging
                      swg_shared_network_messages_commerce swg_shared_game_data swg_shared_game_player swg_shared_object swg_shared_object_template swg_shared_localization
                      swg_shared_unicode swg_shared_random swg_shared_math swg_shared_message_dispatch swg_shared_utility swg_shared_foundation_core swg_shared_config
                      swg_shared_file swg_shared_debug swg_shared_foundation swg_shared_skill_system)
target_compile_features(w26_07_attribute_batch_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w26_07_attribute_batch_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w26_07_attribute_batch_test COMMAND w26_07_attribute_batch_test)
set_tests_properties(w26_07_attribute_batch_test PROPERTIES TIMEOUT 120)
