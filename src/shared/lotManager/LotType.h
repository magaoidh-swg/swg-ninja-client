// LotType.h -- the lot (building plot) kinds and the four footprint rotations of sharedObject/lot.
//
#ifndef SWG_SHARED_LOTMANAGER_LOTTYPE_H
#define SWG_SHARED_LOTMANAGER_LOTTYPE_H

enum LotType
{
    LT_nothing,
    LT_hard,
    LT_structure,
    LT_illegal
};

enum RotationType
{
    RT_0,
    RT_90,
    RT_180,
    RT_270
};

#endif
