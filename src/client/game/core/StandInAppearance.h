// no original counterpart
// StandInAppearance.h
//
// The appearance kinds that no package reconstructed yet (skeletal creature appearances 'SMAT', particle effects, sprites, beams, lightning, trails, ...) have no
// binding in AppearanceTemplateList; fetching one is a Fatal there.  The world replay needs the objects that use them to exist (a creature is an object with
// containers, a position and a skeleton nobody can draw yet), so they get an appearance with nothing to draw (NoRenderAppearance).  Every replaced kind is logged
// UNIMPLEMENTED once with its tag and counted; the report lists the counts.
#ifndef SWG_CLIENT_GAME_CORE_STANDINAPPEARANCE_H
#define SWG_CLIENT_GAME_CORE_STANDINAPPEARANCE_H

#include "AppearanceTemplate.h"

#include <map>
#include <string>

namespace StandInAppearance
{
    // the CreateFunction for AppearanceTemplateList::setUnboundBindingFunction
    AppearanceTemplate *create(const char *name, Iff *iff);
    // tag text ("SMAT") -> number of templates replaced
    const std::map<std::string, int> &getReplacedCounts();
    int getTotalReplaced();
    void reset();
}

#endif
