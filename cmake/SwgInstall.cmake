# SwgInstall.cmake -- the ONE place that says where the things outside the repository are: the user's game installation (SWG_CLIENT_DIR)
# and the Python of the tests (SWG_PYTHON).  Included once from the top-level CMakeLists.txt, before the first directory is added.  No
# other CMake file repeats these rules, and none names a machine.
#
#   SWG_CLIENT_DIR     (cache, PATH; empty by default) the directory of a Star Wars Galaxies installation: the one that holds swgemu.cfg.
#                      Set it with -DSWG_CLIENT_DIR=<dir>, or with the environment variable SWG_CLIENT_DIR, which is read while the cache
#                      holds no value.  The value is stored in the cache of the build directory.
#                      The build does not need it.  When it is set:
#                        - SwgClientSetup gets its application icon, which the build extracts from <dir>/SWGEmu_Setup.exe;
#                        - terrain_heightmap and the tests that can read game data use <dir> when no other directory is named at run time.
#                      Running the client always needs an installation (scripts\build\Run-Client.ps1 -Client <dir>).
#
#   SWG_PYTHON         (cache, FILEPATH) the Python of the tests that are scripts.  The first of these that exists:
#                      1. the cache value (-DSWG_PYTHON=<python.exe>, or the previous configure of this build directory)
#                      2. tools/bin/venv of this checkout (scripts\setup\Install-Toolchain.ps1 creates it)
#                      3. $SWG_BIN/venv (scripts\setup\Enter-DevEnv.ps1 sets SWG_BIN to the tools\bin directory it uses)
#                      4. python3 / python on PATH
#                      Without a Python those tests are not registered.
if(DEFINED SWG_INSTALL_INCLUDED)
    return()
endif()
set(SWG_INSTALL_INCLUDED ON)

get_filename_component(_swg_src "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

# ---- SWG_CLIENT_DIR ---------------------------------------------------------------------------------------------------------------------------------------------------
set(SWG_CLIENT_DIR "" CACHE PATH "Game installation directory (the one with swgemu.cfg); optional, see cmake/SwgInstall.cmake")
if(NOT SWG_CLIENT_DIR AND NOT "$ENV{SWG_CLIENT_DIR}" STREQUAL "")
    file(TO_CMAKE_PATH "$ENV{SWG_CLIENT_DIR}" _swg_env_client)
    set(SWG_CLIENT_DIR "${_swg_env_client}" CACHE PATH "Game installation directory (the one with swgemu.cfg); optional, see cmake/SwgInstall.cmake" FORCE)
endif()
if(NOT SWG_CLIENT_DIR)
    message(STATUS "SWG_CLIENT_DIR is not set: SwgClientSetup is built without its application icon, and the tests that can read game data skip that part.  "
                   "To use your game installation pass -DSWG_CLIENT_DIR=<dir> or set the environment variable SWG_CLIENT_DIR.")
elseif(EXISTS "${SWG_CLIENT_DIR}/swgemu.cfg")
    message(STATUS "SWG_CLIENT_DIR: ${SWG_CLIENT_DIR}")
else()
    message(WARNING "SWG_CLIENT_DIR is '${SWG_CLIENT_DIR}', but that directory holds no swgemu.cfg.  Set SWG_CLIENT_DIR to the directory of your game "
                    "installation (-DSWG_CLIENT_DIR=<dir> or the environment variable SWG_CLIENT_DIR), or leave it empty.")
endif()

# ---- SWG_PYTHON -------------------------------------------------------------------------------------------------------------------------------------------------------
set(_swg_py_exe "tools/bin/venv/Scripts/python.exe")
set(_swg_py_candidates "${SWG_PYTHON}" "${_swg_src}/${_swg_py_exe}")
if(DEFINED ENV{SWG_BIN})
    file(TO_CMAKE_PATH "$ENV{SWG_BIN}" _swg_env_bin)
    list(APPEND _swg_py_candidates "${_swg_env_bin}/venv/Scripts/python.exe")
endif()
set(_swg_python "")
foreach(_c IN LISTS _swg_py_candidates)
    if(_c AND EXISTS "${_c}")
        set(_swg_python "${_c}")
        break()
    endif()
endforeach()
if(NOT _swg_python)
    unset(SWG_PYTHON_ON_PATH CACHE)
    find_program(SWG_PYTHON_ON_PATH NAMES python3 python)
    if(SWG_PYTHON_ON_PATH)
        set(_swg_python "${SWG_PYTHON_ON_PATH}")
    endif()
    unset(SWG_PYTHON_ON_PATH CACHE)
endif()
if(NOT _swg_python)
    set(_swg_python "${_swg_src}/${_swg_py_exe}")
endif()
set(SWG_PYTHON "${_swg_python}" CACHE FILEPATH "Python used by the tests (see cmake/SwgInstall.cmake for the fallback list)" FORCE)
