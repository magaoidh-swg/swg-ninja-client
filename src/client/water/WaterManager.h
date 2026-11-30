// WaterManager (abstract base, vtable, ctor, dtor body)
// WaterManager.h
//
#ifndef SWG_CLIENT_WATER_WATERMANAGER_H
#define SWG_CLIENT_WATER_WATERMANAGER_H

class WaterManager
{
public:
    WaterManager();
    virtual ~WaterManager();
    virtual void alter(float elapsedTime) = 0;       // slot 1
    virtual void draw() const = 0;                   // slot 2

private:
    WaterManager(const WaterManager &);
    WaterManager &operator=(const WaterManager &);
};

namespace WaterConstants
{
    // AlterResult::cms_alterNextFrame: the float, read by the water primitives' alter (0x008630..) as their return value.
    // Not present in src/shared/object/AlterResult.h (that header has the constants only).
    static const float kAlterNextFrame = 0.0f;
}

#endif
