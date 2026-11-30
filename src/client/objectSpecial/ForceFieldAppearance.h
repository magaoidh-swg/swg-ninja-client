// ForceFieldAppearance.h -- the picture of a force field door (the doors with the "isForceField" flag of their door style): the doorway polygon in a colour that oscillates
// between four blues, fades out to nearly clear white and turns the red of a "solid block" while the door does not let the player through.  The door's alter drives it through
// the Tweakable interface (tweak 0 = the fade, 1 = the block).  CellProperty::createForceField makes it through the factory that SetupClientGame installs
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_FORCEFIELDAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_FORCEFIELDAPPEARANCE_H

#include "SimpleAppearance.h"
#include "Tweakable.h"
#include "Colors.h"
#include "Vector.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ForceFieldAppearance : public SimpleAppearance, public Tweakable
{
public:
    typedef std::vector<Vector> VertexList;

    ForceFieldAppearance(const VertexList &verts, const VectorArgb &color);
    virtual ~ForceFieldAppearance();

    virtual float alter(float time);
    virtual void render() const;

    // slots 48 .. 52 of the primary vtable
    virtual float getTweakValue(int whichTweak);
    virtual void setLerpColors(VectorArgb a, VectorArgb b, VectorArgb c, VectorArgb d);
    virtual void setFadeColor(VectorArgb color);
    virtual void setBlockColor(VectorArgb color);
    virtual VectorArgb getColor() const;

    // the Tweakable interface (the second vtable): slot 2
    virtual void setTweakParameter(int whichTweak, float value);                // the thunk adjusts this by -0x58

    // test / diagnostic access
    float getTime() const { return m_time; }
    float getFade() const { return m_fade; }
    float getBlock() const { return m_block; }
    float getLerpS() const { return m_lerpS; }
    float getLerpT() const { return m_lerpT; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

    float m_time;                                                               // +0x5c
    float m_fade;                                                               // +0x60
    float m_block;                                                              // +0x64
    float m_lerpS;                                                              // +0x68
    float m_lerpT;                                                              // +0x6c
    float m_lerpFade;                                                           // +0x70
    VectorArgb m_colorA;                                                        // +0x74
    VectorArgb m_colorB;                                                        // +0x84
    VectorArgb m_colorC;                                                        // +0x94
    VectorArgb m_colorD;                                                        // +0xa4
    VectorArgb m_fadeColor;                                                     // +0xb4
    VectorArgb m_blockColor;                                                    // +0xc4
    DPVS::Object *m_dpvsObject;                                                 // +0xd4

private:
    ForceFieldAppearance();
    ForceFieldAppearance(const ForceFieldAppearance &);
    ForceFieldAppearance &operator=(const ForceFieldAppearance &);
};

SWG_ORIGINAL_LAYOUT(sizeof(ForceFieldAppearance) == 0xd8, "ForceFieldAppearance is 0xd8 bytes (operator new)");

#endif
