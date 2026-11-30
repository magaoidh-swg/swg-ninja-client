// ProxySkeletalAnimationTemplate.h -- PXAT: a reference (by file name) to another animation template, optionally layering a priority on it.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_PROXYSKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_PROXYSKELETALANIMATIONTEMPLATE_H

#include "AnimationVariantsCommon.h"

class TransformMask;

class ProxySkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    class PriorityAnimationFactory
    {
    public:
        enum Kind { K_masked, K_uniform };
        static PriorityAnimationFactory *fetch_0000(Iff &iff);
        virtual ~PriorityAnimationFactory() {}
        virtual void write(IffWriter &iff) const = 0;                                            // vtable slot 0 (masked / uniform)
        virtual SkeletalAnimation *fetch(const TransformNameMap &transformNameMap, SkeletalAnimation *baseAnimation) const = 0;   // vtable slot 3
        virtual Kind getKind() const = 0;
    protected:
        PriorityAnimationFactory() {}
    };

    class MaskedPriorityAnimationFactory : public PriorityAnimationFactory
    {
    public:
        MaskedPriorityAnimationFactory();
        MaskedPriorityAnimationFactory(const CrcString &maskName, const CrcString &inGroupTransformPriorityGroup, const CrcString &outGroupTransformPriorityGroup, const CrcString &locomotionPriorityGroup);
        virtual ~MaskedPriorityAnimationFactory();
        void load_0000(Iff &iff);
        virtual void write(IffWriter &iff) const;
        virtual SkeletalAnimation *fetch(const TransformNameMap &transformNameMap, SkeletalAnimation *baseAnimation) const;
        virtual Kind getKind() const { return K_masked; }
        const CrcLowerString &getTransformMaskName() const { return *m_transformMaskName; }
        const CrcLowerString &getInGroupTransformPriorityGroup() const { return *m_inGroupTransformPriorityGroup; }
        const CrcLowerString &getOutGroupTransformPriorityGroup() const { return *m_outGroupTransformPriorityGroup; }
        const CrcLowerString &getLocomotionPriorityGroup() const { return *m_locomotionPriorityGroup; }
        int getInGroupTransformPriority() const { return m_inGroupTransformPriority; }
        int getOutGroupTransformPriority() const { return m_outGroupTransformPriority; }
        int getLocomotionPriority() const { return m_locomotionPriority; }
    private:
        MaskedPriorityAnimationFactory(const MaskedPriorityAnimationFactory &);
        MaskedPriorityAnimationFactory &operator=(const MaskedPriorityAnimationFactory &);
        const TransformMask *m_transformMask;          // +4
        int                  m_inGroupTransformPriority;    // +8
        int                  m_outGroupTransformPriority;   // +0xc
        int                  m_locomotionPriority;     // +0x10
        CrcLowerString      *m_transformMaskName;      // +0x14
        CrcLowerString      *m_inGroupTransformPriorityGroup;    // +0x18
        CrcLowerString      *m_outGroupTransformPriorityGroup;   // +0x1c
        CrcLowerString      *m_locomotionPriorityGroup;          // +0x20
    };

    class UniformPriorityAnimationFactory : public PriorityAnimationFactory
    {
    public:
        UniformPriorityAnimationFactory();
        UniformPriorityAnimationFactory(const CrcString &uniformTransformPriorityGroup, const CrcString &locomotionPriorityGroup);
        virtual ~UniformPriorityAnimationFactory();
        void load_0000(Iff &iff);
        virtual void write(IffWriter &iff) const;
        virtual SkeletalAnimation *fetch(const TransformNameMap &transformNameMap, SkeletalAnimation *baseAnimation) const;
        virtual Kind getKind() const { return K_uniform; }
        const CrcLowerString &getUniformTransformPriorityGroup() const { return *m_uniformTransformPriorityGroup; }
        const CrcLowerString &getLocomotionPriorityGroup() const { return *m_locomotionPriorityGroup; }
        int getUniformTransformPriority() const { return m_uniformTransformPriority; }
        int getLocomotionPriority() const { return m_locomotionPriority; }
    private:
        UniformPriorityAnimationFactory(const UniformPriorityAnimationFactory &);
        UniformPriorityAnimationFactory &operator=(const UniformPriorityAnimationFactory &);
        int             m_uniformTransformPriority;    // +4
        int             m_locomotionPriority;          // +8
        CrcLowerString *m_uniformTransformPriorityGroup;   // +0xc
        CrcLowerString *m_locomotionPriorityGroup;         // +0x10
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous factory and takes ownership of the new one

    ProxySkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    ProxySkeletalAnimationTemplate();

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;

    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;
    const CrcLowerString &getTargetAnimationTemplateName() const { return *m_targetSkeletalAnimationTemplateName; }
    void setTargetAnimationTemplateName(const CrcString &pathName);
    void setUniformPriority(const CrcString &uniformTransformPriorityGroup, const CrcString &locomotionPriorityGroup);
    bool hasUniformPriority() const { return m_priorityAnimationFactory && m_priorityAnimationFactory->getKind() == PriorityAnimationFactory::K_uniform; }
    void getUniformPriority(CrcLowerString &uniformTransformPriorityGroup, CrcLowerString &locomotionPriorityGroup) const;
    void setMaskedPriority(const CrcString &maskName, const CrcString &inGroupTransformPriorityGroup, const CrcString &outGroupTransformPriorityGroup, const CrcString &locomotionPriorityGroup);
    bool hasMaskedPriority() const { return m_priorityAnimationFactory && m_priorityAnimationFactory->getKind() == PriorityAnimationFactory::K_masked; }
    void getMaskedPriority(CrcLowerString &maskName, CrcLowerString &inGroupTransformPriorityGroup, CrcLowerString &outGroupTransformPriorityGroup, CrcLowerString &locomotionPriorityGroup) const;
    void setHasNoAssignedPriority();
    bool hasNoAssignedPriority() const { return m_priorityAnimationFactory == nullptr; }
    const PriorityAnimationFactory *getPriorityAnimationFactory() const { return m_priorityAnimationFactory; }

protected:
    virtual ~ProxySkeletalAnimationTemplate();

private:
    const SkeletalAnimationTemplate *getTargetSkeletalAnimationTemplate() const;
    void load_0000(Iff &iff);

    CrcLowerString                           *m_targetSkeletalAnimationTemplateName;   // +0x18
    mutable const SkeletalAnimationTemplate  *m_targetSkeletalAnimationTemplate;       // +0x1c
    PriorityAnimationFactory                 *m_priorityAnimationFactory;              // +0x20
};

#endif
