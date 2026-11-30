// ProxySkeletalAnimationTemplate.cpp -- see ProxySkeletalAnimationTemplate.h for the class description.
#include "ProxySkeletalAnimationTemplate.h"

#include "AnimationPriorityMap.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include "MaskedPrioritySkeletalAnimation.h"
#include "SinglePrioritySkeletalAnimation.h"
#include "TransformMask.h"

#include <initializer_list>
#include <utility>

using MaskedFactory  = ProxySkeletalAnimationTemplate::MaskedPriorityAnimationFactory;
using UniformFactory = ProxySkeletalAnimationTemplate::UniformPriorityAnimationFactory;
using BaseFactory    = ProxySkeletalAnimationTemplate::PriorityAnimationFactory;

namespace
{
    constexpr Tag kFormProxy   = TAG(P, X, A, T);    // 0x50584154
    constexpr Tag kFormVersion = TAG_STR("0000");    // 0x30303030
    constexpr Tag kChunkInfo   = TAG(I, N, F, O);    // 0x494e464f
    constexpr Tag kChunkMasked = TAG(P, P, T, R);    // 0x50505452
    constexpr Tag kChunkUnif   = TAG(P, U, N, F);    // 0x50554e46

    SkeletalAnimationTemplateUiFactory *s_editorFactory = nullptr;
    bool                                s_typeInstalled = false;

    // reads a string field from the current chunk and returns it as a new CrcLowerString
    CrcLowerString *readGroupName(Iff &source)
    {
        const std::string text = SkelIff::readString(source);
        return new CrcLowerString(text.c_str());
    }

    int priorityOf(const CrcString &group)
    {
        return AnimationPriorityMap::getPriorityValue(group);
    }

    // one group name of a factory chunk; its priority is resolved as soon as it is read
    void readGroup(Iff &source, CrcLowerString *&name, int &priority)
    {
        name     = readGroupName(source);
        priority = priorityOf(*name);
    }

    // a chunk holding nothing but strings
    void writeNames(IffWriter &sink, Tag chunk, std::initializer_list<const CrcLowerString *> names)
    {
        sink.insertChunk(chunk);
        for (const CrcLowerString *each : names)
            sink.insertChunkString(each->getString());
        sink.exitChunk();
    }

    void dropNames(std::initializer_list<CrcLowerString *> names)
    {
        for (CrcLowerString *each : names)
            delete each;
    }

    // the target takes the source's text and crc as they are
    void copyName(CrcLowerString &target, const CrcString &source)
    {
        target.set(source.getString(), source.getCrc());
    }

    // a new priority wrapper is handed out holding one reference
    SkeletalAnimation *referenced(SkeletalAnimation *made)
    {
        made->fetch();
        return made;
    }

    // the editor setters: the old factory is deleted (and the slot cleared) before the new one is made
    template <typename Factory, typename... Names>
    void installFactory(BaseFactory *&slot, const Names &...names)
    {
        delete slot;
        slot = nullptr;
        slot = new Factory(names...);
    }

    template <typename Factory>
    Factory *loaded(Iff &source)
    {
        Factory *const made = new Factory();
        made->load_0000(source);
        return made;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// PriorityAnimationFactory

// the current chunk's name picks the factory.  For any other name the release code only formats the tag (for a stripped
// warning) and returns no factory.
BaseFactory *BaseFactory::fetch_0000(Iff &source)
{
    switch (source.getCurrentName())
    {
    case kChunkMasked:
        return loaded<MaskedFactory>(source);
    case kChunkUnif:
        return loaded<UniformFactory>(source);
    default:
        return nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// MaskedPriorityAnimationFactory

// everything zero until load_0000 fills it
MaskedFactory::MaskedPriorityAnimationFactory()
    : PriorityAnimationFactory(),
      m_transformMask(nullptr), m_inGroupTransformPriority(0), m_outGroupTransformPriority(0), m_locomotionPriority(0),
      m_transformMaskName(nullptr), m_inGroupTransformPriorityGroup(nullptr), m_outGroupTransformPriorityGroup(nullptr), m_locomotionPriorityGroup(nullptr)
{
}

// the mask is fetched and the three priorities looked up first, then the four names are copied
MaskedFactory::MaskedPriorityAnimationFactory(const CrcString &mask, const CrcString &insideGroup, const CrcString &outsideGroup, const CrcString &movementGroup)
    : MaskedPriorityAnimationFactory()
{
    m_transformMask             = TransformMaskList::fetch(mask);
    m_inGroupTransformPriority  = priorityOf(insideGroup);
    m_outGroupTransformPriority = priorityOf(outsideGroup);
    m_locomotionPriority        = priorityOf(movementGroup);

    m_transformMaskName              = new CrcLowerString(mask);
    m_inGroupTransformPriorityGroup  = new CrcLowerString(insideGroup);
    m_outGroupTransformPriorityGroup = new CrcLowerString(outsideGroup);
    m_locomotionPriorityGroup        = new CrcLowerString(movementGroup);
}

// the mask reference first, then the names from the last field back to the first
MaskedFactory::~MaskedPriorityAnimationFactory()
{
    if (const TransformMask *const mask = std::exchange(m_transformMask, nullptr))
        mask->release();
    dropNames({m_locomotionPriorityGroup, m_outGroupTransformPriorityGroup, m_inGroupTransformPriorityGroup, m_transformMaskName});
}

// chunk PPTR: locomotion group, mask file, in-mask group, out-of-mask group; each value is resolved as soon as it is read
void MaskedFactory::load_0000(Iff &source)
{
    SkelIff::enterChunk(source, kChunkMasked);
    readGroup(source, m_locomotionPriorityGroup, m_locomotionPriority);
    m_transformMaskName = readGroupName(source);
    m_transformMask     = TransformMaskList::fetch(*m_transformMaskName);
    readGroup(source, m_inGroupTransformPriorityGroup, m_inGroupTransformPriority);
    readGroup(source, m_outGroupTransformPriorityGroup, m_outGroupTransformPriority);
    SkelIff::exitChunk(source);
}

// factory vtable slot 0 -- the same field order as load_0000
void MaskedFactory::write(IffWriter &sink) const
{
    writeNames(sink, kChunkMasked, {m_locomotionPriorityGroup, m_transformMaskName, m_inGroupTransformPriorityGroup, m_outGroupTransformPriorityGroup});
}

// wraps the base animation
SkeletalAnimation *MaskedFactory::fetch(const TransformNameMap &names, SkeletalAnimation *inner) const
{
    if (inner == nullptr)
        return nullptr;
    return referenced(new MaskedPrioritySkeletalAnimation(*inner, names, *m_transformMask, m_inGroupTransformPriority, m_outGroupTransformPriority,
                                                          m_locomotionPriority));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// UniformPriorityAnimationFactory

UniformFactory::UniformPriorityAnimationFactory()
    : PriorityAnimationFactory(),
      m_uniformTransformPriority(0), m_locomotionPriority(0), m_uniformTransformPriorityGroup(nullptr), m_locomotionPriorityGroup(nullptr)
{
}

// priorities first, then the name copies
UniformFactory::UniformPriorityAnimationFactory(const CrcString &everyGroup, const CrcString &movementGroup)
    : UniformPriorityAnimationFactory()
{
    m_uniformTransformPriority      = priorityOf(everyGroup);
    m_locomotionPriority            = priorityOf(movementGroup);
    m_uniformTransformPriorityGroup = new CrcLowerString(everyGroup);
    m_locomotionPriorityGroup       = new CrcLowerString(movementGroup);
}

UniformFactory::~UniformPriorityAnimationFactory()
{
    dropNames({m_locomotionPriorityGroup, m_uniformTransformPriorityGroup});
}

// chunk PUNF: locomotion group, then the group of every transform
void UniformFactory::load_0000(Iff &source)
{
    SkelIff::enterChunk(source, kChunkUnif);
    readGroup(source, m_locomotionPriorityGroup, m_locomotionPriority);
    readGroup(source, m_uniformTransformPriorityGroup, m_uniformTransformPriority);
    SkelIff::exitChunk(source);
}

// factory vtable slot 0
void UniformFactory::write(IffWriter &sink) const
{
    writeNames(sink, kChunkUnif, {m_locomotionPriorityGroup, m_uniformTransformPriorityGroup});
}

// the name map is not needed by a single-priority wrapper
SkeletalAnimation *UniformFactory::fetch(const TransformNameMap &, SkeletalAnimation *inner) const
{
    if (inner == nullptr)
        return nullptr;
    return referenced(new SinglePrioritySkeletalAnimation(*inner, m_uniformTransformPriority, m_locomotionPriority));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ProxySkeletalAnimationTemplate: registration

// registers the PXAT creator (the registration result is not checked) and the remove hook.  The original also sets up the
// MemoryBlockManager pools of the template and its two factories and registers the XML element "referenceAnimation"; neither exists here.
void ProxySkeletalAnimationTemplate::install()
{
    static_cast<void>(SkeletalAnimationTemplateList::registerCreateFunction(kFormProxy, &ProxySkeletalAnimationTemplate::create));
    s_typeInstalled = true;
    ExitChain::add(&ProxySkeletalAnimationTemplate::remove, "ProxySkeletalAnimationTemplate");
}

// clears the flag, drops the registered editor factory and deregisters the creator.  The original runs once from the
// ExitChain; here SetupClientSkeletalAnimation may call it as well, so a second call (after the template list is gone) does nothing.
void ProxySkeletalAnimationTemplate::remove()
{
    if (!s_typeInstalled)
        return;
    s_typeInstalled = false;

    delete std::exchange(s_editorFactory, nullptr);
    static_cast<void>(SkeletalAnimationTemplateList::deregisterCreateFunction(kFormProxy));
}

bool ProxySkeletalAnimationTemplate::isInstalled()
{
    return s_typeInstalled;
}

// the template type owns the factory from now on; a different previous one is deleted
void ProxySkeletalAnimationTemplate::setUiFactory(SkeletalAnimationTemplateUiFactory *replacement)
{
    if (replacement != s_editorFactory)
    {
        delete s_editorFactory;
        s_editorFactory = replacement;
    }
}

SkeletalAnimationTemplate *ProxySkeletalAnimationTemplate::create(const CrcLowerString &fileName, Iff &source)
{
    return new ProxySkeletalAnimationTemplate(fileName, source);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ProxySkeletalAnimationTemplate: life cycle and data

// an empty template name and an empty target name, no factory
ProxySkeletalAnimationTemplate::ProxySkeletalAnimationTemplate()
    : SkeletalAnimationTemplate(CrcLowerString::getEmpty()),
      m_targetSkeletalAnimationTemplateName(new CrcLowerString(CrcLowerString::getEmpty())),
      m_targetSkeletalAnimationTemplate(nullptr),
      m_priorityAnimationFactory(nullptr)
{
}

// FORM PXAT holding version 0000.  The release code only formats any other version tag; this code reports it as a
// SkeletalAnimationError, the error style of this library.
ProxySkeletalAnimationTemplate::ProxySkeletalAnimationTemplate(const CrcString &fileName, Iff &source)
    : SkeletalAnimationTemplate(fileName),
      m_targetSkeletalAnimationTemplateName(nullptr),
      m_targetSkeletalAnimationTemplate(nullptr),
      m_priorityAnimationFactory(nullptr)
{
    SkelIff::enterForm(source, kFormProxy);
    const Tag format = source.getCurrentName();
    if (format != kFormVersion)
        throw SkeletalAnimationError("unsupported ProxySkeletalAnimationTemplate format [" + SkelIff::describe(format) + "].");
    load_0000(source);
    SkelIff::exitForm(source);
}

// the cached target reference, the factory, the target name
ProxySkeletalAnimationTemplate::~ProxySkeletalAnimationTemplate()
{
    AnimationVariants::releaseTemplate(m_targetSkeletalAnimationTemplate);
    delete std::exchange(m_priorityAnimationFactory, nullptr);
    delete std::exchange(m_targetSkeletalAnimationTemplateName, nullptr);
}

// FORM 0000 { INFO { target file } [PPTR | PUNF] }; the factory chunk is optional
void ProxySkeletalAnimationTemplate::load_0000(Iff &source)
{
    SkelIff::enterForm(source, kFormVersion);

    SkelIff::enterChunk(source, kChunkInfo);
    CrcLowerString *const target = readGroupName(source);
    delete std::exchange(m_targetSkeletalAnimationTemplateName, target);
    SkelIff::exitChunk(source);

    if (!source.atEndOfForm())
    {
        BaseFactory *const factory = PriorityAnimationFactory::fetch_0000(source);
        delete std::exchange(m_priorityAnimationFactory, factory);
    }

    SkelIff::exitForm(source);
}

// FORM PXAT { FORM 0000 { INFO { target file }  [factory chunk] } }
void ProxySkeletalAnimationTemplate::write(IffWriter &sink) const
{
    sink.insertForm(kFormProxy);
    sink.insertForm(kFormVersion);
    writeNames(sink, kChunkInfo, {m_targetSkeletalAnimationTemplateName});
    if (m_priorityAnimationFactory != nullptr)
        m_priorityAnimationFactory->write(sink);
    sink.exitForm();
    sink.exitForm();
}

bool ProxySkeletalAnimationTemplate::supportsWriting() const
{
    return true;
}

const SkeletalAnimationTemplateUiFactory *ProxySkeletalAnimationTemplate::getConstUiFactory() const
{
    return s_editorFactory;
}

// the target is fetched on first use, and only when the name is non-empty and the file exists
const SkeletalAnimationTemplate *ProxySkeletalAnimationTemplate::getTargetSkeletalAnimationTemplate() const
{
    if (m_targetSkeletalAnimationTemplate == nullptr)
    {
        const char *const file = m_targetSkeletalAnimationTemplateName->getString();
        if (file != nullptr && file[0] != '\0' && AnimationVariants::fileExists(file))
            m_targetSkeletalAnimationTemplate = SkeletalAnimationTemplateList::fetch(*m_targetSkeletalAnimationTemplateName);
    }
    return m_targetSkeletalAnimationTemplate;
}

// the target's animation, wrapped by the priority factory when there is one (the wrapper holds its own reference to the base)
SkeletalAnimation *ProxySkeletalAnimationTemplate::fetchSkeletalAnimation(AnimationEnvironment &world, const TransformNameMap &names) const
{
    const SkeletalAnimationTemplate *const target = getTargetSkeletalAnimationTemplate();
    SkeletalAnimation *const inner = (target != nullptr) ? target->fetchSkeletalAnimation(world, names) : nullptr;
    if (inner == nullptr || m_priorityAnimationFactory == nullptr)
        return inner;

    SkeletalAnimation *const outer = m_priorityAnimationFactory->fetch(names, inner);
    inner->release();
    return outer;
}

// template vtable slot 5 -- the base default first, then the cached target is let go
void ProxySkeletalAnimationTemplate::garbageCollect() const
{
    SkeletalAnimationTemplate::garbageCollect();
    if (const SkeletalAnimationTemplate *const cached = std::exchange(m_targetSkeletalAnimationTemplate, nullptr))
        cached->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ProxySkeletalAnimationTemplate: editor interface

void ProxySkeletalAnimationTemplate::setTargetAnimationTemplateName(const CrcString &file)
{
    copyName(*m_targetSkeletalAnimationTemplateName, file);
}

void ProxySkeletalAnimationTemplate::setUniformPriority(const CrcString &everyGroup, const CrcString &movementGroup)
{
    installFactory<UniformFactory>(m_priorityAnimationFactory, everyGroup, movementGroup);
}

// assumes a uniform factory is installed (no type test in the original)
void ProxySkeletalAnimationTemplate::getUniformPriority(CrcLowerString &everyGroup, CrcLowerString &movementGroup) const
{
    const auto &uniform = static_cast<const UniformFactory &>(*m_priorityAnimationFactory);
    copyName(everyGroup, uniform.getUniformTransformPriorityGroup());
    copyName(movementGroup, uniform.getLocomotionPriorityGroup());
}

void ProxySkeletalAnimationTemplate::setMaskedPriority(const CrcString &mask, const CrcString &insideGroup, const CrcString &outsideGroup,
                                                       const CrcString &movementGroup)
{
    installFactory<MaskedFactory>(m_priorityAnimationFactory, mask, insideGroup, outsideGroup, movementGroup);
}

// assumes a masked factory is installed (no type test in the original)
void ProxySkeletalAnimationTemplate::getMaskedPriority(CrcLowerString &mask, CrcLowerString &insideGroup, CrcLowerString &outsideGroup,
                                                       CrcLowerString &movementGroup) const
{
    const auto &masked = static_cast<const MaskedFactory &>(*m_priorityAnimationFactory);
    copyName(mask, masked.getTransformMaskName());
    copyName(insideGroup, masked.getInGroupTransformPriorityGroup());
    copyName(outsideGroup, masked.getOutGroupTransformPriorityGroup());
    copyName(movementGroup, masked.getLocomotionPriorityGroup());
}

void ProxySkeletalAnimationTemplate::setHasNoAssignedPriority()
{
    delete std::exchange(m_priorityAnimationFactory, nullptr);
}
