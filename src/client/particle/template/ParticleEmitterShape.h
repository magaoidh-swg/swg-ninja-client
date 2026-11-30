// ParticleEmitterShape.h -- the six emitter volumes (circle, sphere, rectangle, cube, line, X) that give a random unit position for a new particle.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEMITTERSHAPE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEMITTERSHAPE_H

#include "Vector.h"

class ParticleEmitterShape
{
public:
    enum Shape { Shape_circle = 0, Shape_sphere, Shape_rectangle, Shape_cube, Shape_line, Shape_x };

    static ParticleEmitterShape *createEmitterShape(int shape);
    virtual ~ParticleEmitterShape() {}

    virtual ParticleEmitterShape *createEmitterShape() const = 0;   // slot 0
    virtual Vector getValue() const = 0;                            // slot 1
    virtual Shape  getEnum() const = 0;                             // slot 2
};

class ParticleEmitterShapeCircle : public ParticleEmitterShape
{
public:
    virtual ParticleEmitterShape *createEmitterShape() const;
    virtual Vector getValue() const;
    virtual Shape  getEnum() const;
};

class ParticleEmitterShapeSphere : public ParticleEmitterShape
{
public:
    virtual ParticleEmitterShape *createEmitterShape() const;
    virtual Vector getValue() const;
    virtual Shape  getEnum() const;
};

class ParticleEmitterShapeRectangle : public ParticleEmitterShape
{
public:
    virtual ParticleEmitterShape *createEmitterShape() const;
    virtual Vector getValue() const;
    virtual Shape  getEnum() const;
};

class ParticleEmitterShapeCube : public ParticleEmitterShape
{
public:
    virtual ParticleEmitterShape *createEmitterShape() const;
    virtual Vector getValue() const;
    virtual Shape  getEnum() const;
};

class ParticleEmitterShapeLine : public ParticleEmitterShape
{
public:
    virtual ParticleEmitterShape *createEmitterShape() const;
    virtual Vector getValue() const;
    virtual Shape  getEnum() const;
};

class ParticleEmitterShapeX : public ParticleEmitterShape
{
public:
    virtual ParticleEmitterShape *createEmitterShape() const;
    virtual Vector getValue() const;
    virtual Shape  getEnum() const;
};

#endif
