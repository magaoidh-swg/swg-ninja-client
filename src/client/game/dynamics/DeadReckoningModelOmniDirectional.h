// DeadReckoningModelOmniDirectional.h -- dead reckoning model that slerps the orientation and follows a cubic through start, start + 0.1 * heading,
// end - 0.1 * heading, end.
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_DEADRECKONINGMODELOMNIDIRECTIONAL_H
#define SWG_CLIENT_GAME_DYNAMICS_DEADRECKONINGMODELOMNIDIRECTIONAL_H

#include "DeadReckoningModel.h"

class DeadReckoningModelOmniDirectional : public DeadReckoningModel
{
public:
    DeadReckoningModelOmniDirectional();
    virtual ~DeadReckoningModelOmniDirectional();

    virtual void computeTransform(float t, Transform &transform_w) const;
};

#if defined(_M_IX86)
static_assert(sizeof(DeadReckoningModelOmniDirectional) == 0x7c, "DeadReckoningModelOmniDirectional adds no data");
#endif

#endif
