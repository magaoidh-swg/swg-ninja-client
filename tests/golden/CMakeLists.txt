# tests/golden -- unit tests of the x87 routines (inline assembly on x86, ml64 on x64) and of the setup program's memory figures.
#   ctest -R "^w64b_02|^w64f_setup_"

# the x87 routines of the shared libraries (ctest -R "^w64b_02a_")
add_subdirectory(w64b_02a)

# the x87 blocks of the client libraries (ctest -R "^w64b_02b1_")
add_subdirectory(w64b_02b1)

# the x87 sequences of the client's game / camera / space / UI code (ctest -R "^w64b_02b2_")
add_subdirectory(w64b_02b2)

# SwgClientSetup_r.exe on x64: the memory figures test (ctest -R "^w64f_setup_")
add_subdirectory(w64f_setup)
