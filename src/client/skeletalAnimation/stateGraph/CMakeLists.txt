# Animation state graph library: .ash state hierarchies (EditableAnimationStateHierarchyTemplate + states, links, action groups, actions), .lat logical animation
# tables (LogicalAnimationTableTemplate + list) and the state name id manager.  Pure data code: depends on the skeletal animation data library (SkeletalAnimationTemplate,
# the strict IFF helpers), sharedFile (Iff), the shared IffWriter (sharedUtility services) and sharedFoundation (CrcString family, ExitChain, Fatal, StlportSort).  No controller, no Object, no D3D.
#
# Integrate from the top level with (after add_subdirectory(src/client/skeletalAnimation)):
#     add_subdirectory(src/client/skeletalAnimation/stateGraph)
#     add_subdirectory(tests/stateGraph)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_skeletal_animation)
    message(FATAL_ERROR "src/client/skeletalAnimation/stateGraph needs swg_client_skeletal_animation: add_subdirectory(src/client/skeletalAnimation) first")
endif()

if(NOT TARGET swg_client_animation_state_graph)
    add_library(swg_client_animation_state_graph STATIC
        StateGraphCommon.cpp
        UniqueNameList.cpp
        AnimationStateNameIdManager.cpp
        AnimationStatePath.cpp
        AnimationTrackId.cpp
        AnimationAction.cpp
        AnimationActionGroup.cpp
        AnimationStateLink.cpp
        AnimationState.cpp
        AnimationStateHierarchyTemplate.cpp
        AnimationStateHierarchyTemplateList.cpp
        EditableBasicAnimationAction.cpp
        EditableMovementAnimationAction.cpp
        EditableAnimationActionGroup.cpp
        EditableAnimationStateLink.cpp
        EditableAnimationState.cpp
        EditableAnimationStateHierarchyTemplate.cpp
        LogicalAnimationTableTemplate.cpp
        LogicalAnimationTableTemplateList.cpp
        SetupStateGraph.cpp)
    target_include_directories(swg_client_animation_state_graph PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_animation_state_graph PUBLIC swg_client_skeletal_animation swg_shared_utility_services)   # IffWriter: the write side of Iff
    target_compile_features(swg_client_animation_state_graph PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_animation_state_graph PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
