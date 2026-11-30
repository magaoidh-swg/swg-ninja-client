// no original counterpart
// StandInAppearance.h
//
// An appearance kind that has no binding in AppearanceTemplateList is a Fatal there when it is fetched.  The world replay needs the objects that use such a
// kind to exist, so they get an appearance with nothing to draw (NoRenderAppearance).  Every replaced kind is logged UNIMPLEMENTED once with its tag and
// counted; the report lists the counts.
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
