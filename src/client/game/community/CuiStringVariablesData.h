// CuiStringVariablesData.h -- the variables a CuiStringVariablesManager::process call substitutes into a localized string (the user interface class is not part of
// this package; only its data record, which the managers fill, is reconstructed).
//
#ifndef SWG_CLIENT_GAME_COMMUNITY_CUISTRINGVARIABLESDATA_H
#define SWG_CLIENT_GAME_COMMUNITY_CUISTRINGVARIABLESDATA_H

#include "Unicode.h"

struct CuiStringVariablesData
{
    CuiStringVariablesData() : source(0), target(0), other(0), digit_i(0), digit_f(0.0f), sourceName(), targetName(), otherName() {}

    void *source;
    void *target;
    void *other;
    int digit_i;
    float digit_f;
    Unicode::String sourceName;
    Unicode::String targetName;
    Unicode::String otherName;
};

#endif
