// ClientEffectTemplate.cpp -- see ClientEffectTemplate.h.
#include "ClientEffectTemplate.h"

#include "ClientEffect.h"
#include "ClientEffectExternals.h"
#include "ClientEffectTemplateList.h"
#include "Fatal.h"
#include "Iff.h"
#include "Tag.h"
#include "Transform.h"

namespace
{
    using Self = ClientEffectTemplate;

    Tag const cs_formClef = TAG_STR("CLEF");
    Tag const cs_cmdAppearance = TAG_STR("CPAP");
    Tag const cs_cmdSound = TAG_STR("PSND");
    Tag const cs_cmdLight = TAG_STR("CLGT");
    Tag const cs_cmdShake = TAG_STR("CAMS");
    Tag const cs_cmdFeedback = TAG_STR("FFBK");
    Tag const cs_version1 = TAG_STR("0001");
    Tag const cs_version2 = TAG_STR("0002");
    Tag const cs_version3 = TAG_STR("0003");

    // the original enters its forms with validation, so a wrong form is fatal there; the reconstructed Iff reports it instead
    void requireForm(Iff &iff, Tag expected)
    {
        if (iff.enterForm(expected))
            return;
        Fatal("ClientEffectTemplate: expected FORM [%s]", tagToString(expected).c_str());
    }

    // an unrecognised command: the original formats the location for a warning that is compiled out, then steps over the block
    void stepOver(Iff &iff)
    {
        if (!iff.isCurrentForm())
        {
            iff.enterChunk();
            iff.exitChunk();
            return;
        }
        iff.enterForm();
        iff.exitForm();
    }

    // The five command lists a load fills (the template's +0xc .. +0x1c vectors).
    struct Sinks
    {
        Self::CreateAppearanceList &appearances;
        Self::PlaySoundList &sounds;
        Self::CreateLightList &lights;
        Self::CameraShakeList &shakes;
        Self::ForceFeedbackList &feedback;
    };

    // CPAP: name and duration in every version; version 2 adds the soft particle terminate byte, version 3 the scale and playback rate ranges.
    // The appearance template is fetched once the chunk is read.
    void readAppearance(Iff &iff, int version, Self::CreateAppearanceList &into)
    {
        iff.enterChunk(cs_cmdAppearance);
        Self::CreateAppearanceFunc command;
        command.appearanceTemplateName = iff.read_string();
        command.timeInSeconds = iff.read_float();
        if (version >= 2)
            command.softParticleTerminate = (iff.read_uint8() != 0);
        if (version >= 3)
        {
            command.minScale = iff.read_float();
            command.maxScale = iff.read_float();
            command.minPlaybackRate = iff.read_float();
            command.maxPlaybackRate = iff.read_float();
        }
        command.appearanceTemplate = ClientEffectExternals::hooks().fetchAppearanceTemplate(command.appearanceTemplateName.c_str());
        iff.exitChunk();
        into.push_back(command);
    }

    // CAMS: four floats
    void readShake(Iff &iff, Self::CameraShakeList &into)
    {
        iff.enterChunk(cs_cmdShake);
        Self::CameraShakeFunc command;
        command.magnitudeInMeters = iff.read_float();
        command.frequencyInHz = iff.read_float();
        command.timeInSeconds = iff.read_float();
        command.falloffRadius = iff.read_float();
        iff.exitChunk();
        into.push_back(command);
    }

    // CLGT: three colour bytes, then five floats
    void readLight(Iff &iff, Self::CreateLightList &into)
    {
        iff.enterChunk(cs_cmdLight);
        Self::CreateLightFunc command;
        command.r = iff.read_uint8();
        command.g = iff.read_uint8();
        command.b = iff.read_uint8();
        command.timeInSeconds = iff.read_float();
        command.constantAttenuation = iff.read_float();
        command.linearAttenuation = iff.read_float();
        command.quadraticAttenuation = iff.read_float();
        command.range = iff.read_float();
        iff.exitChunk();
        into.push_back(command);
    }

    // FFBK: the file name; the template is fetched (name, true) before the iteration count and the range are read
    void readFeedback(Iff &iff, Self::ForceFeedbackList &into)
    {
        iff.enterChunk(cs_cmdFeedback);
        Self::ForceFeedbackFunc command;
        command.forceFeedbackFile = iff.read_string();
        command.forceFeedbackTemplate = ClientEffectExternals::hooks().fetchForceFeedbackTemplate(command.forceFeedbackFile);
        command.iterations = iff.read_int32();
        command.range = iff.read_float();
        iff.exitChunk();
        into.push_back(command);
    }

    // PSND: the sound template name, fetched
    void readSound(Iff &iff, Self::PlaySoundList &into)
    {
        iff.enterChunk(cs_cmdSound);
        Self::PlaySoundFunc command;
        command.soundTemplateName = iff.read_string();
        command.soundTemplate = ClientEffectExternals::hooks().fetchSoundTemplate(command.soundTemplateName.c_str());
        iff.exitChunk();
        into.push_back(command);
    }

    // the body shared by the versions 0001, 0002 and 0003: the commands in file order until the form ends
    void readVersionForm(Iff &iff, Tag versionTag, int version, Sinks const &sinks)
    {
        requireForm(iff, versionTag);
        while (!iff.atEndOfForm())
        {
            Tag const next = iff.getCurrentName();
            if (next == cs_cmdAppearance)
                readAppearance(iff, version, sinks.appearances);
            else if (next == cs_cmdShake)
                readShake(iff, sinks.shakes);
            else if (next == cs_cmdLight)
                readLight(iff, sinks.lights);
            else if (next == cs_cmdFeedback)
                readFeedback(iff, sinks.feedback);
            else if (next == cs_cmdSound)
                readSound(iff, sinks.sounds);
            else
                stepOver(iff);
        }
        iff.exitForm();
    }
}

// ---- the command records -----------------------------------------------------------------------------------------------------------------------

// no template, no duration, scale and playback rate 1
ClientEffectTemplate::CreateAppearanceFunc::CreateAppearanceFunc()
    : appearanceTemplate(nullptr), timeInSeconds(0.0f), softParticleTerminate(false),
      minScale(1.0f), maxScale(1.0f), minPlaybackRate(1.0f), maxPlaybackRate(1.0f)
{
}

ClientEffectTemplate::PlaySoundFunc::PlaySoundFunc()
    : soundTemplate(nullptr)
{
}

ClientEffectTemplate::CreateLightFunc::CreateLightFunc()
    : r(0), g(0), b(0), timeInSeconds(0.0f), constantAttenuation(0.0f), linearAttenuation(0.0f), quadraticAttenuation(0.0f), range(0.0f)
{
}

ClientEffectTemplate::CameraShakeFunc::CameraShakeFunc()
    : magnitudeInMeters(0.0f), frequencyInHz(0.0f), timeInSeconds(0.0f), falloffRadius(0.0f)
{
}

ClientEffectTemplate::ForceFeedbackFunc::ForceFeedbackFunc()
    : forceFeedbackTemplate(nullptr), iterations(0), range(0.0f)
{
}

// ---- the template ------------------------------------------------------------------------------------------------------------------------------

// unreferenced, named, empty lists, then the file
ClientEffectTemplate::ClientEffectTemplate(Iff &iff, CrcString const &effectName)
    : m_referenceCount(0),
      m_name(effectName)
{
    load(iff);
}

ClientEffectTemplate::~ClientEffectTemplate()
{
    clear();
}

// the name is emptied, every fetched template goes back to its list (appearances, sounds, force feedback) and
// the five lists are emptied
void ClientEffectTemplate::clear()
{
    m_name = CrcLowerString::getEmpty();

    ClientEffectExternals::Hooks &services = ClientEffectExternals::hooks();
    for (CreateAppearanceFunc const &command : m_cpaFuncs)
        if (command.appearanceTemplate != nullptr)
            services.releaseAppearanceTemplate(command.appearanceTemplate);
    m_cpaFuncs.clear();

    for (PlaySoundFunc const &command : m_psFuncs)
        if (command.soundTemplate != nullptr)
            services.releaseSoundTemplate(command.soundTemplate);
    m_psFuncs.clear();

    for (ForceFeedbackFunc const &command : m_ffbFuncs)
        if (command.forceFeedbackTemplate != nullptr)
            services.releaseForceFeedbackTemplate(command.forceFeedbackTemplate);
    m_ffbFuncs.clear();

    m_clFuncs.clear();
    m_csFuncs.clear();
}

// an effect at a position
ClientEffect *ClientEffectTemplate::createClientEffect(CellProperty const *cell, Vector const &position, Vector const &up) const
{
    return new PositionClientEffect(this, cell, position, up);
}

// an effect on an object's hardpoint
ClientEffect *ClientEffectTemplate::createClientEffect(Object *owner, CrcLowerString const &hardpoint) const
{
    return new ObjectClientEffect(this, owner, hardpoint);
}

// an effect on an object at a fixed transform
ClientEffect *ClientEffectTemplate::createClientEffect(Object *owner, Transform const &offset) const
{
    return new ObjectClientEffect(this, owner, offset);
}

void ClientEffectTemplate::fetch() const
{
    m_referenceCount += 1;
}

// the last release drops the template from the list and deletes it
void ClientEffectTemplate::release() const
{
    m_referenceCount -= 1;
    if (m_referenceCount >= 1)
        return;
    ClientEffectTemplateList::stopTracking(this);
    delete this;
}

// FORM CLEF holding one version form; an unknown version only formats the location (its DEBUG_FATAL is compiled out) and the exit of the
// CLEF form skips it
void ClientEffectTemplate::load(Iff &iff)
{
    requireForm(iff, cs_formClef);
    Tag const version = iff.getCurrentName();
    if (version == cs_version1)
        load_0001(iff);
    else if (version == cs_version2)
        load_0002(iff);
    else if (version == cs_version3)
        load_0003(iff);
    iff.exitForm();
}

void ClientEffectTemplate::load_0001(Iff &iff)
{
    readVersionForm(iff, cs_version1, 1, Sinks{ m_cpaFuncs, m_psFuncs, m_clFuncs, m_csFuncs, m_ffbFuncs });
}

// as 0001, with the soft particle terminate byte in CPAP
void ClientEffectTemplate::load_0002(Iff &iff)
{
    readVersionForm(iff, cs_version2, 2, Sinks{ m_cpaFuncs, m_psFuncs, m_clFuncs, m_csFuncs, m_ffbFuncs });
}

// as 0002, with the scale / playback rate ranges in CPAP
void ClientEffectTemplate::load_0003(Iff &iff)
{
    readVersionForm(iff, cs_version3, 3, Sinks{ m_cpaFuncs, m_psFuncs, m_clFuncs, m_csFuncs, m_ffbFuncs });
}
