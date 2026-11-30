# swg_client_particle_runtime -- the clientParticle SIMULATION half: ParticleManager, SetupClientParticle, ParticleEffectAppearance,
# ParticleEmitterGroup, ParticleEmitter, the particle classes (Particle / ParticleQuad / ParticleMesh / ParticleAttachment / ParticleGenerator), LightningAppearance
# (LightningBolt, the bolt pool) and SwooshAppearance.
# The vertex buffer filling / LocalShaderPrimitive submission is the render pipeline and is not part of this library.
#
# Integrate from the top level CMakeLists.txt after src/client (graphics, object) and src/client/particle/template:
#     add_subdirectory(src/client/particle/runtime)
#     add_subdirectory(tests/particleRuntime)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_particle_template swg_client_object swg_client_audio swg_client_graphics_core swg_client_dpvs swg_shared_object swg_shared_collision swg_shared_math
            swg_shared_random swg_shared_utility swg_shared_foundation_core swg_shared_foundation swg_shared_diagnostics)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/particle/runtime needs ${dep}")
    endif()
endforeach()

add_library(swg_client_particle_runtime STATIC
    ParticleExternals.cpp
    ParticleManager.cpp
    ParticleAttachment.cpp
    Particle.cpp
    ParticleGenerator.cpp
    ParticleEmitter.cpp
    ParticleEmitterCreate.cpp
    ParticleEmitterAlter.cpp
    ParticleEmitterUpdate.cpp
    ParticleEmitterRender.cpp
    LightningAppearanceRender.cpp
    SwooshAppearanceRender.cpp
    ParticleEmitterGroup.cpp
    ParticleEffectAppearance.cpp
    SetupClientParticle.cpp
    LightningBolt.cpp
    LightningManager.cpp
    LightningAppearance.cpp
    SwooshAppearance.cpp)
target_include_directories(swg_client_particle_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../../graphics/core/clientGraphics)
target_link_libraries(swg_client_particle_runtime PUBLIC
    swg_client_particle_template swg_client_object swg_client_audio swg_client_graphics_core swg_client_dpvs swg_shared_object swg_shared_collision swg_shared_math
    swg_shared_random swg_shared_utility swg_shared_foundation_core swg_shared_foundation swg_shared_diagnostics)
target_compile_features(swg_client_particle_runtime PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_particle_runtime PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the x87 blocks of this library as ml64 routines on x64 (cmake/SwgClientX87.cmake; nothing on x86)
if(TARGET swg_client_particle_runtime)
    swg_use_client_x87(swg_client_particle_runtime)
endif()
