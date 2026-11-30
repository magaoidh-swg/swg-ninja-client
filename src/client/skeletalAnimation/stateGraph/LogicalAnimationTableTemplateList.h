// LogicalAnimationTableTemplateList.h -- cache of loaded .lat files, keyed by path name.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_LOGICALANIMATIONTABLETEMPLATELIST_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_LOGICALANIMATIONTABLETEMPLATELIST_H

#include "CrcStrings.h"

#include <cstddef>

class LogicalAnimationTableTemplate;

class LogicalAnimationTableTemplateList
{
public:
    static void install();
    static bool isInstalled();

    // The template is returned with its reference count incremented (caller releases).  nullptr when the file could not produce a template.
    static const LogicalAnimationTableTemplate *fetch(const CrcString &pathName);
    static void stopTracking(const LogicalAnimationTableTemplate &latTemplate);
    static void garbageCollect();
    static size_t getTemplateCount();

private:
    static void remove();
};

#endif
