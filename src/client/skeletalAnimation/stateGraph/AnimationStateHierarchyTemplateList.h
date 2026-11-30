// AnimationStateHierarchyTemplateList.h -- cache of loaded .ash files, keyed by path name.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATEHIERARCHYTEMPLATELIST_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATEHIERARCHYTEMPLATELIST_H

#include "CrcStrings.h"
#include "Iff.h"

#include <cstdint>
#include <vector>

class AnimationStateHierarchyTemplate;

class AnimationStateHierarchyTemplateList
{
public:
    typedef AnimationStateHierarchyTemplate *(*CreateFunction)(const CrcString &pathName, Iff &iff);
    // XML documents are not parsed in this library: the function receives the raw bytes of the .xml file.
    typedef AnimationStateHierarchyTemplate *(*XmlCreateFunction)(const CrcString &pathName, const std::vector<uint8_t> &xmlBytes);

    static void install();
    static bool isInstalled();
    static void setCreateFunction(CreateFunction createFunction);
    static void setXmlCreateFunction(XmlCreateFunction xmlCreateFunction);

    // The template is returned with its reference count incremented (caller releases).  nullptr when the file could not produce a template.
    static const AnimationStateHierarchyTemplate *fetch(const CrcString &pathName);
    static void stopTracking(const AnimationStateHierarchyTemplate &ashTemplate);
    static size_t getTemplateCount();

private:
    static void remove();
};

#endif
