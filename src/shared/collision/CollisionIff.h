// CollisionIff.h -- thin forwarding wrappers that give the reconstruction's Iff the semantics the original sharedCollision code relies on.
//
// Since the logic lives once in sharedFile (src/shared/sharedFile/strict/StrictIff.h, the strict reader shared with SkelIff and ApprIff)
// this header only supplies the sharedCollision policy (Fatal(), the strictConsumption() switch) and the Vector reader.
#ifndef SWG_SHARED_COLLISION_COLLISIONIFF_H
#define SWG_SHARED_COLLISION_COLLISIONIFF_H

#include "Iff.h"
#include "Fatal.h"
#include "Vector.h"
#include "../sharedFile/strict/StrictIff.h"

namespace CollisionIff
{
    inline bool &strictConsumption()
    {
        static bool s_strict = false;
        return s_strict;
    }

    // the retail failure style: Fatal() (the process ends)
    inline const StrictIff::Policy &policy()
    {
        static const StrictIff::Policy s_policy = {
            [](const std::string &message) { Fatal("Iff: %s", message.c_str()); },
            []() { return strictConsumption(); }
        };
        return s_policy;
    }

    inline void enterForm(Iff &iff, Tag name) { StrictIff::enterForm(iff, name, policy()); }
    inline void enterChunk(Iff &iff, Tag name) { StrictIff::enterChunk(iff, name, policy()); }
    inline void exitForm(Iff &iff) { StrictIff::exitForm(iff, policy()); }
    inline void exitChunk(Iff &iff) { StrictIff::exitChunk(iff, policy()); }

    inline Vector readFloatVector(Iff &iff)
    {
        Vector v;
        v.x = iff.read_float();
        v.y = iff.read_float();
        v.z = iff.read_float();
        return v;
    }

    // skip the next child
    inline void goForward(Iff &iff) { StrictIff::goForward(iff); }
}

#endif
