# clientParticle DATA half: the description classes behind .prt particle effect files and the swoosh / lightning
# appearance templates:
#
#   ConfigClientParticle, ParticleIff (IFF reader helpers + write-side Writer), ColorRamp, ParticleTiming, ParticleTexture, ParticleEmitterShape (6 shapes),
#   ParticleDescription / Quad / Mesh, ParticleAttachmentDescription, ParticleEmitterDescription (versions 0000-0014), ParticleEmitterGroupDescription,
#   ParticleEffectDescription, ParticleEffectAppearanceTemplate (FORM PEFT), SwooshAppearanceTemplate (FORM SWSH + weapon swoosh tables),
#   LightningAppearanceTemplate (FORM LEFX)
#
# Out of scope (particle runtime package): ParticleEffectAppearance / ParticleEmitter / ParticleEmitterGroup / Particle* simulation, SwooshAppearance,
# LightningAppearance, ParticleManager, LightningBolt.  createAppearance() of the three templates calls a factory the runtime package registers.
#
# Integrate from the top level with (after src/shared/*, src/client (graphics/shader) and src/client/audio):
#     add_subdirectory(src/client/particle/template)
#     add_subdirectory(tests/particle)
cmake_minimum_required(VERSION 3.16)

get_filename_component(SWG_PRT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()
if(NOT TARGET swg_shared_customization_data)   # the blade colour lookup (CustomizationData, PaletteColorCustomizationVariable)
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/customizationData ${CMAKE_BINARY_DIR}/src_shared_customization_data)
endif()
if(NOT TARGET swg_shared_localization)   # client-graphics-core needs StringId
    add_subdirectory(${SWG_PRT_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_client_graphics_core)
    add_subdirectory(${SWG_PRT_ROOT}/src/client/graphics/core ${CMAKE_BINARY_DIR}/src_client_graphics_core)
endif()
if(NOT TARGET swg_client_shader)
    add_subdirectory(${SWG_PRT_ROOT}/src/client/graphics/shader ${CMAKE_BINARY_DIR}/src_client_shader)
endif()
if(NOT TARGET swg_client_audio)
    add_subdirectory(${SWG_PRT_ROOT}/src/client/audio ${CMAKE_BINARY_DIR}/src_client_audio)
endif()

if(NOT TARGET swg_client_particle_template)
    add_library(swg_client_particle_template STATIC
        ParticleIff.cpp
        ConfigClientParticle.cpp
        ColorRamp.cpp
        ParticleTiming.cpp
        ParticleTexture.cpp
        ParticleEmitterShape.cpp
        ParticleAttachmentDescription.cpp
        ParticleDescription.cpp
        ParticleDescriptionQuad.cpp
        ParticleDescriptionMesh.cpp
        ParticleEmitterDescription.cpp
        ParticleEmitterGroupDescription.cpp
        ParticleEffectDescription.cpp
        ParticleEffectAppearanceTemplate.cpp
        SwooshAppearanceTemplate.cpp
        LightningAppearanceTemplate.cpp)
    target_include_directories(swg_client_particle_template PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_particle_template PUBLIC
        swg_client_shader swg_client_audio swg_shared_customization_data swg_shared_object swg_shared_utility swg_shared_math swg_shared_random swg_shared_file swg_shared_config
        swg_shared_foundation_core swg_shared_foundation swg_shared_debug swg_shared_utility_services)   # IffWriter (ParticleIff::Writer)
    target_compile_features(swg_client_particle_template PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_particle_template PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the x87 blocks of this library as ml64 routines on x64 (cmake/SwgClientX87.cmake; nothing on x86)
if(TARGET swg_client_particle_template)
    swg_use_client_x87(swg_client_particle_template)
endif()
