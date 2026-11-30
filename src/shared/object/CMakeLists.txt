# sharedObject core: Object, Property, Controller, Dynamics (base), ObjectNotification + the interned notification lists, ScheduleData,
# MemoryBlockManagedObject, Appearance, AppearanceTemplate, AppearanceTemplateList, NoRenderAppearance(Template), Hardpoint, ConfigSharedObject,
# AlterResult, SetupSharedObjectCore (SetupSharedObject::install).
# Integrate from the top level with (after add_subdirectory(src/shared), foundation, random, math, collision, objectTemplate, utility, customization, container):
#     add_subdirectory(src/shared/object)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_object CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_OBJ_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_object_template)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_objectTemplate)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_customization)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/customization ${CMAKE_BINARY_DIR}/src_shared_customization)
endif()
if(NOT TARGET swg_shared_container)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/container ${CMAKE_BINARY_DIR}/src_shared_container)
endif()
if(NOT TARGET swg_shared_message_dispatch)   # World::Emitter and the World:: messages
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()
if(NOT TARGET swg_shared_fast_alters)   # the [ClientImprovements] fastAlters switch of the alter paths
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/fastAlters ${CMAKE_BINARY_DIR}/src_shared_fastAlters)
endif()
if(NOT TARGET swg_shared_collision)   # ExtentList (SetupSharedObject step) and the extent hooks (ObjectCollisionHooks.cpp)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/collision ${CMAKE_BINARY_DIR}/src_shared_collision)
endif()
# CrashReportInformation (ObjectExternals default).  The top level adds src/shared/crashReport later; a standalone build adds it here.
if(NOT TARGET swg_shared_crash_report AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_subdirectory(${SWG_OBJ_ROOT}/src/shared/crashReport ${CMAKE_BINARY_DIR}/src_shared_crashReport)
endif()

if(NOT TARGET swg_shared_object)
    add_library(swg_shared_object STATIC
        ObjectExternals.cpp
        AlterResult.cpp
        ConfigSharedObject.cpp
        Property.cpp
        ObjectNotification.cpp
        Dynamics.cpp
        Controller.cpp
        ScheduleData.cpp
        Hardpoint.cpp
        Appearance.cpp
        AppearanceTemplate.cpp
        AppearanceTemplateList.cpp
        NoRenderAppearance.cpp
        Object.cpp
        MemoryBlockManagedObject.cpp
        SetupSharedObjectCore.cpp
        ObjectCollisionHooks.cpp
        PortalPropertyTemplate.cpp
        NetworkIdManager.cpp
        CachedNetworkId.cpp
        ContainedByProperty.cpp
        Container.cpp
        SlottedContainmentProperty.cpp
        SlottedContainer.cpp
        VolumeContainmentProperty.cpp
        VolumeContainer.cpp
        ObjectContainerHooks.cpp
        ObjectList.cpp
        World.cpp
        AlterScheduler.cpp
        NetworkController.cpp
        Portal.cpp
        CellProperty.cpp
        PortalProperty.cpp
        SpherePolygonOverlap.cpp
        PortalPropertyTemplateList.cpp
        CustomizationDataProperty.cpp
        LayerProperty.cpp
        DebugYawedFloorNotification.cpp)
    target_include_directories(swg_shared_object PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_object PUBLIC
        swg_shared_collision swg_shared_message_dispatch swg_shared_math swg_shared_random swg_shared_object_template swg_shared_container swg_shared_utility
        swg_shared_foundation_core swg_shared_file swg_shared_foundation swg_shared_config swg_shared_debug
        swg_shared_crash_report    # CrashReportInformation::addDynamicText (ObjectExternals default)
        swg_shared_fast_alters)    # [ClientImprovements] fastAlters (AlterScheduler, SlottedContainer, Object::getProperty)
    target_compile_features(swg_shared_object PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_object PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
