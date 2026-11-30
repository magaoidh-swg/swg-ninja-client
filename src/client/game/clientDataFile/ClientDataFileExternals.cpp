// ClientDataFileExternals.cpp -- default implementations of the ClientDataFile seams (see ClientDataFileExternals.h).
#include "ClientDataFileExternals.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "CrcStrings.h"
#include "IffSource.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"

#include <cstdio>
#include <set>
#include <string>

namespace
{
    std::set<std::string> s_reported;
    int s_unimplementedCount = 0;

    bool defaultFileExists(const char *fileName)
    {
        return fileName && IffSource::isAvailable() && IffSource::exists(fileName);               // TreeFile::exists
    }

    const AppearanceTemplate *defaultFetchAppearanceTemplate(const char *fileName)
    {
        if (!AppearanceTemplateList::isInstalled())
        {
            ClientDataFileExternals::unimplemented("AppearanceTemplateList::fetch: AppearanceTemplateList is not installed, the appearance template stays NULL");
            return nullptr;
        }
        return AppearanceTemplateList::fetch(fileName);
    }
    void defaultReleaseAppearanceTemplate(const AppearanceTemplate *appearanceTemplate)
    {
        if (appearanceTemplate && AppearanceTemplateList::isInstalled())
            AppearanceTemplateList::release(appearanceTemplate);
    }
    Appearance *defaultCreateAppearanceFromFile(const char *fileName)
    {
        if (!AppearanceTemplateList::isInstalled())
        {
            ClientDataFileExternals::unimplemented("AppearanceTemplateList::createAppearance: AppearanceTemplateList is not installed, the object gets no appearance");
            return nullptr;
        }
        return AppearanceTemplateList::createAppearance(fileName);
    }

    const ObjectTemplate *defaultFetchObjectTemplate(const char *fileName)
    {
        return ObjectTemplateList::fetch(fileName);
    }
    void defaultReleaseObjectTemplate(const ObjectTemplate *objectTemplate)
    {
        if (objectTemplate)
            objectTemplate->releaseReference();
    }

    const SoundTemplate *defaultFetchSoundTemplate(const char *fileName)
    {
        if (!SoundTemplateList::isInstalled())
        {
            ClientDataFileExternals::unimplemented("SoundTemplateList::fetch: SoundTemplateList is not installed, the sound template stays NULL");
            return nullptr;
        }
        return SoundTemplateList::fetch(fileName, nullptr, nullptr);
    }
    void defaultReleaseSoundTemplate(const SoundTemplate *soundTemplate)
    {
        if (soundTemplate && SoundTemplateList::isInstalled())
            SoundTemplateList::release(soundTemplate);
    }

    const ClientEffectTemplate *defaultFetchClientEffectTemplate(const char *fileName)
    {
        if (!ClientEffectTemplateList::isInstalled())
        {
            ClientDataFileExternals::unimplemented("ClientEffectTemplateList::fetch: ClientEffectTemplateList is not installed, the client effect template stays NULL");
            return nullptr;
        }
        return ClientEffectTemplateList::fetch(CrcLowerString(fileName));
    }
    void defaultReleaseClientEffectTemplate(const ClientEffectTemplate *clientEffectTemplate)
    {
        if (clientEffectTemplate)
            clientEffectTemplate->release();
    }

    const ShaderTemplate *defaultFetchShaderTemplate(const char *fileName)
    {
        return ShaderTemplateList::fetch(fileName);
    }
    void defaultReleaseShaderTemplate(const ShaderTemplate *shaderTemplate)
    {
        if (shaderTemplate)
            shaderTemplate->release();
    }

    SoundId defaultAttachSound(const char *, Object &)
    {
        ClientDataFileExternals::unimplemented("Audio::attachSound(name, object) for an ambient sound of a client data file: no Object -> AudioObject adapter installed; the sound is not attached");
        return SoundId();
    }
    void defaultStopSound(const SoundId &, float)
    {
        ClientDataFileExternals::unimplemented("Audio::stopSound(soundId, fade) for an ambient sound of a client data file: no Object -> AudioObject adapter installed");
    }

    Object *defaultCreateSunTrackingObject(float)
    {
        ClientDataFileExternals::unimplemented("SunTrackingObject (not reconstructed): the sun tracking child object of a client data file is not created");
        return nullptr;
    }
    void defaultSunTrackingObjectSetBarrel(Object &, Object &, float, float, float)
    {
        ClientDataFileExternals::unimplemented("SunTrackingObject::setBarrel (not reconstructed)");
    }
    void defaultSunTrackingObjectSetState(Object &, bool)
    {
        // the caller's dynamic_cast<SunTrackingObject *>(child) cannot succeed while no SunTrackingObject is created (the default above): nothing to do (and nothing is reported)
    }
    Object *defaultCreateTurretObject(float)
    {
        ClientDataFileExternals::unimplemented("TurretObject (not reconstructed): the turret child object of a client data file is not created");
        return nullptr;
    }
    void defaultTurretObjectSetBarrel(Object &, Object &, float, float, float)
    {
        ClientDataFileExternals::unimplemented("TurretObject::setBarrel (not reconstructed)");
    }
    void defaultTurretObjectSetWeapon(Object &, const ObjectTemplate *, const Transform &, float, float)
    {
        ClientDataFileExternals::unimplemented("TurretObject::setWeapon (not reconstructed)");
    }
    Appearance *defaultCreateGlowAppearance(const GlowData &)
    {
        ClientDataFileExternals::unimplemented("GlowAppearance (not reconstructed): GlowData::createAppearance returns NULL, glow objects are not created");
        return nullptr;
    }
    const ObjectNotification *defaultGetClearNonCollidableFloraNotification()
    {
        ClientDataFileExternals::unimplemented("ClearNonCollidableFloraNotification::getInstance (not reconstructed): objects with clear flora entries get no notification");
        return nullptr;
    }
    Controller *defaultCreateFlagController(Object &, float, float)
    {
        ClientDataFileExternals::unimplemented("FlagController (not reconstructed): the flag object of a client data file gets no controller");
        return nullptr;
    }
    Controller *defaultCreateBannerController(Object &, float, float, float)
    {
        ClientDataFileExternals::unimplemented("BannerController (not reconstructed): the banner object of a client data file gets no controller");
        return nullptr;
    }

    ClientDataFileExternals::Hooks makeDefaults()
    {
        ClientDataFileExternals::Hooks h = {};
        h.fileExists = &defaultFileExists;
        h.fetchAppearanceTemplate = &defaultFetchAppearanceTemplate;
        h.releaseAppearanceTemplate = &defaultReleaseAppearanceTemplate;
        h.createAppearanceFromFile = &defaultCreateAppearanceFromFile;
        h.fetchObjectTemplate = &defaultFetchObjectTemplate;
        h.releaseObjectTemplate = &defaultReleaseObjectTemplate;
        h.fetchSoundTemplate = &defaultFetchSoundTemplate;
        h.releaseSoundTemplate = &defaultReleaseSoundTemplate;
        h.fetchClientEffectTemplate = &defaultFetchClientEffectTemplate;
        h.releaseClientEffectTemplate = &defaultReleaseClientEffectTemplate;
        h.fetchShaderTemplate = &defaultFetchShaderTemplate;
        h.releaseShaderTemplate = &defaultReleaseShaderTemplate;
        h.attachSound = &defaultAttachSound;
        h.stopSound = &defaultStopSound;
        h.createSunTrackingObject = &defaultCreateSunTrackingObject;
        h.sunTrackingObjectSetBarrel = &defaultSunTrackingObjectSetBarrel;
        h.sunTrackingObjectSetState = &defaultSunTrackingObjectSetState;
        h.createTurretObject = &defaultCreateTurretObject;
        h.turretObjectSetBarrel = &defaultTurretObjectSetBarrel;
        h.turretObjectSetWeapon = &defaultTurretObjectSetWeapon;
        h.createGlowAppearance = &defaultCreateGlowAppearance;
        h.getClearNonCollidableFloraNotification = &defaultGetClearNonCollidableFloraNotification;
        h.createFlagController = &defaultCreateFlagController;
        h.createBannerController = &defaultCreateBannerController;
        return h;
    }

    ClientDataFileExternals::Hooks s_hooks = makeDefaults();
}

ClientDataFileExternals::Hooks &ClientDataFileExternals::hooks() { return s_hooks; }
void ClientDataFileExternals::resetHooks() { s_hooks = makeDefaults(); }

void ClientDataFileExternals::unimplemented(const char *what)
{
    ++s_unimplementedCount;
    if (s_reported.insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

int ClientDataFileExternals::getUnimplementedCount() { return s_unimplementedCount; }

void ClientDataFileExternals::resetUnimplementedLog()
{
    s_reported.clear();
    s_unimplementedCount = 0;
}
