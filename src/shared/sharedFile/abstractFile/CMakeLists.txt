# swg_shared_abstract_file -- the ONE AbstractFile / StdioFile / StdioFileFactory of the program (vtables
# sharedLog's StdioFile.h and the localization library's AbstractFile.h used to define their own classes of the same name (LNK2005 in SwgClient)
# both now use this one.  Header-only dependencies: none (the header deliberately does not expose the bound Iff.h / TreeFile.h).
cmake_minimum_required(VERSION 3.16)
if(NOT TARGET swg_shared_abstract_file)
    add_library(swg_shared_abstract_file STATIC AbstractFile.cpp)
    target_include_directories(swg_shared_abstract_file PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(swg_shared_abstract_file PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_abstract_file PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
