// SetupStateGraph.h -- install order of the animation state graph library (state hierarchies, logical animation tables, state name ids).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_SETUP_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_SETUP_H

class SetupStateGraph
{
public:
    static void install();
    static bool isInstalled();
};

#endif
