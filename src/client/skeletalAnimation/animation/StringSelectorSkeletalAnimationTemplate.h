// StringSelectorSkeletalAnimationTemplate.h -- SSAT: chooses one of several child animation templates from the value of a named environment string.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STRINGSELECTORSKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_STRINGSELECTORSKELETALANIMATIONTEMPLATE_H

#include "AnimationVariantsCommon.h"
#include <map>
#include <vector>

class StringSelectorSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous factory and takes ownership of the new one

    StringSelectorSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    StringSelectorSkeletalAnimationTemplate();

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;

    const CrcLowerString &getEnvironmentVariableName() const { return m_environmentVariableName; }
    void setEnvironmentVariableName(const CrcString &variableName);
    const SkeletalAnimationTemplate *fetchConstAnimationTemplateForValue(const CrcString &value) const;
    int  getSelectionAnimationTemplateCount() const;
    int  getSelectionIndexForValue(const CrcString &value) const;
    const SkeletalAnimationTemplate *fetchSelectionAnimationTemplate(int index) const;
    int  getSelectionValueCount(const SkeletalAnimationTemplate *selectionTemplate) const;
    const CrcLowerString &getSelectionValue(const SkeletalAnimationTemplate *selectionTemplate, int index) const;
    bool hasValue(const CrcString &value) const;
    void addSelectionAnimationTemplateMapping(const SkeletalAnimationTemplate *selectionTemplate, const CrcString &value);
    void replaceSelectionAnimationTemplateMapping(const SkeletalAnimationTemplate *selectionTemplate, const CrcString &oldValue, const CrcString &newValue);
    void deleteSelectionAnimationTemplateMapping(const SkeletalAnimationTemplate *selectionTemplate, const CrcString &value);
    void addSelectionAnimationTemplate(const SkeletalAnimationTemplate *selectionTemplate);
    void replaceSelectionAnimationTemplate(const SkeletalAnimationTemplate *oldTemplate, const SkeletalAnimationTemplate *newTemplate);
    void removeSelectionAnimationTemplate(const SkeletalAnimationTemplate *selectionTemplate);
    void setDefaultTemplate(const SkeletalAnimationTemplate *defaultTemplate);
    const SkeletalAnimationTemplate *getDefaultTemplate() const { return m_defaultTemplate; }

protected:
    virtual ~StringSelectorSkeletalAnimationTemplate();

private:
    typedef std::map<CrcLowerString, const SkeletalAnimationTemplate *, AnimationVariants::CrcStringLess> ValueMap;

    void load_0000(Iff &iff);
    void addSelectionTemplateIfNotPresent(const SkeletalAnimationTemplate *selectionTemplate);
    void removeSelectionTemplateIfUnreferenced(const SkeletalAnimationTemplate *selectionTemplate);

    CrcLowerString                                    m_environmentVariableName;   // +0x18
    std::vector<const SkeletalAnimationTemplate *>    m_templates;                 // +0x28
    ValueMap                                          m_valueMap;                  // +0x2c
    const SkeletalAnimationTemplate                  *m_defaultTemplate;           // +0x30
};

#endif
