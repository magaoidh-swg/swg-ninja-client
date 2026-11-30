// DustAppearance.h -- the space dust: a cloud of points around the camera that is drawn as short streaks (a line from the point to where it was one frame earlier relative to the
// reference object), so the player sees the ship's motion through space.
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_DUSTAPPEARANCE_H
#define SWG_CLIENT_GAME_SPACEVISUALS_DUSTAPPEARANCE_H

#include "Appearance.h"
#include "ShaderPrimitive.h"
#include "Vector.h"
#include "VertexBufferFormat.h"
#include "Watcher.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;
class StaticShader;
namespace DPVS { class Object; }

class DustAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static VertexBufferFormat getVertexBufferFormat();

        LocalShaderPrimitive(const Object *referenceObject, int numberOfDust, float dustRadius);
        virtual ~LocalShaderPrimitive();

        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;

        float getRadius() const { return m_dustRadius; }
        const std::vector<Vector> &getPoints() const { return m_pointList; }
        const Vector &getOldOrigin() const { return m_oldOrigin; }
        const Vector &getOldReferenceObjectPosition() const { return m_oldReferenceObjectPosition; }

    private:
        LocalShaderPrimitive();
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        ConstWatcher<Object> m_referenceObject;         // +4
        float m_dustRadius;                             // +0xc
        float m_dustRadiusSquared;                      // +0x10
        float m_ooDustRadiusSquared;                    // +0x14
        mutable Vector m_oldOrigin;                     // +0x18
        mutable Vector m_oldReferenceObjectPosition;    // +0x24
        mutable std::vector<Vector> m_pointList;        // +0x30
    };

    static void install();
    static void remove();
    static void setDisableRender(bool value);                                // DebugFlags ClientGame/DustAppearance disableRender
    static bool getDisableRender();

    DustAppearance(const Object *referenceObject, int numberOfDust, float dustRadius);
    virtual ~DustAppearance();

    virtual void render() const;
    const LocalShaderPrimitive *getLocalShaderPrimitive() const { return m_localShaderPrimitive; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    DustAppearance();
    DustAppearance(const DustAppearance &);
    DustAppearance &operator=(const DustAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object *m_dpvsObject;                     // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(DustAppearance) == 0x5c, "DustAppearance is 0x5c bytes (operator new 0x5c by the creator)");

#endif
