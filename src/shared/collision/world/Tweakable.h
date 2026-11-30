// Tweakable.h -- the mixin of the appearances whose look follows numeric parameters (the open fractions of a door).
//
#ifndef SWG_SHARED_COLLISION_WORLD_TWEAKABLE_H
#define SWG_SHARED_COLLISION_WORLD_TWEAKABLE_H

class Tweakable
{
public:
    virtual ~Tweakable() {}
    virtual float getTweakParameter(int /*index*/) const { return 0.0f; }
    virtual void setTweakParameter(int /*index*/, float /*value*/) {}
};

#endif
