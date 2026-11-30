// ProjectileDynamics.h -- SimpleDynamics used by projectiles (allocated from a MemoryBlockManager).
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_PROJECTILEDYNAMICS_H
#define SWG_CLIENT_GAME_DYNAMICS_PROJECTILEDYNAMICS_H

#include "SimpleDynamics.h"
#include <cstddef>

class ProjectileDynamics : public SimpleDynamics
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    explicit ProjectileDynamics(Object *owner);
    virtual ~ProjectileDynamics();

private:
    ProjectileDynamics();
    ProjectileDynamics(const ProjectileDynamics &);
    ProjectileDynamics &operator=(const ProjectileDynamics &);
};

#if defined(_M_IX86)
static_assert(sizeof(ProjectileDynamics) == 0x18, "ProjectileDynamics is 0x18 bytes (MemoryBlockManager element size)");
#endif

#endif
