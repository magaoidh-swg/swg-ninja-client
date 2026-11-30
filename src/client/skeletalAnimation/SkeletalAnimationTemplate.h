// SkeletalAnimationTemplate.h -- SkeletalAnimationTemplate (shared, ref-counted animation data) and SkeletalAnimationTemplateList.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_SKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_SKELETALANIMATIONTEMPLATE_H

#include "CrcStrings.h"
#include "Iff.h"
#include "SkeletalAnimationCommon.h"
#include <map>
#include <string>

class SkeletalAnimation;
class AnimationEnvironment;
class IffWriter;
class TransformNameMap;

// The retail client only stores the pointer the tool
// registers with the per type setUiFactory and deletes it again when the template type is removed (virtual deleting destructor, vtable slot 0).
class SkeletalAnimationTemplateUiFactory
{
public:
    virtual ~SkeletalAnimationTemplateUiFactory() {}

protected:
    SkeletalAnimationTemplateUiFactory() {}
};

class SkeletalAnimationTemplate
{
public:
    static void install();

    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }
    CrcString const &getName() const { return m_name; }                          // template+4

    // vtable slot 0 of the concrete templates: create the playing instance. Returned with refcount 1.
    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const = 0;

    // The other virtual slots of the base class vtable.  Their defaults are the shared stubs that KFAT / CKAT keep; the
    // eight selector / blend / proxy template types override them (YWAT AGAT TSCL SSAT SPAT PBAT DRAT PXAT).  Slot 3 (writeXml, the libxml2 era XML
    // authoring writer, which takes an IndentedFileWriter) has no counterpart here: no shipped file is XML and libxml2 is not part of this tree.
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;                                       // slot 2: nothing
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;                                            // slot 5: nothing (the overrides forward to their children)

protected:
    explicit SkeletalAnimationTemplate(const CrcString &name);
    virtual ~SkeletalAnimationTemplate();

private:
    SkeletalAnimationTemplate(const SkeletalAnimationTemplate &);
    SkeletalAnimationTemplate &operator=(const SkeletalAnimationTemplate &);

    PersistentCrcString m_name;               // +4
    mutable int         m_referenceCount;     // +0x14
};

class SkeletalAnimationTemplateList
{
public:
    typedef SkeletalAnimationTemplate *(*CreateFunction)(const CrcLowerString &name, Iff &iff);

    static void install();
    static void remove();
    static bool isInstalled();

    static bool registerCreateFunction(Tag tag, CreateFunction createFunction);
    static bool deregisterCreateFunction(Tag tag);
    static bool hasCreateFunction(Tag tag);

    // returned with the reference count already incremented (caller releases)
    static const SkeletalAnimationTemplate *fetch(const CrcString &name);
    static const SkeletalAnimationTemplate *fetch(Iff &iff);
    static void stopTracking(const SkeletalAnimationTemplate *skeletalAnimationTemplate);
    static size_t getNamedTemplateCount();

    // registration only -- the XML creation path is UNIMPLEMENTED
    static void registerXmlCreateFunction(const char *elementName, void *createFunction);
    static void deregisterXmlCreateFunction(const char *elementName);
    static const SkeletalAnimationTemplate *fetchXml(const char *elementName);  // always UNIMPLEMENTED -> throws
};

#endif
