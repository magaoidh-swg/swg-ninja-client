// ClientDataFileExternals.h -- the seams between ClientDataFile (this package) and the neighbouring packages / classes that are NOT part of it.
//
#ifndef SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILEEXTERNALS_H
#define SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILEEXTERNALS_H

#include "AudioTypes.h"
#include "Colors.h"
#include "Transform.h"
#include "Vector.h"

#include <string>

class Appearance;
class AppearanceTemplate;
class ClientEffectTemplate;
class Controller;
class CrcString;
class GlowData;
class ObjectNotification;
class Object;
class ObjectTemplate;
class ShaderTemplate;
class SoundTemplate;

namespace ClientDataFileExternals
{
    struct Hooks
    {
        // ---- file system ------------------------------------------------------------------------------------------------------------
        // TreeFile::exists(name) (ClientDataFile::attachSound).  Default: IffSource::exists (the global file provider of the shared utilities).
        bool (*fileExists)(const char *fileName);

        // ---- asset lists (defaults: the reconstructed lists) --------------------------------------------------------------------------
        // AppearanceTemplateList::fetch(const char *) / release
        const AppearanceTemplate *(*fetchAppearanceTemplate)(const char *fileName);
        void (*releaseAppearanceTemplate)(const AppearanceTemplate *appearanceTemplate);
        // AppearanceTemplateList::createAppearance(const char *) (Banner / Flag without a preloaded template)
        Appearance *(*createAppearanceFromFile)(const char *fileName);
        // ObjectTemplateList::fetch(const char *) (the thunk of the loaders) / ObjectTemplate::releaseReference
        const ObjectTemplate *(*fetchObjectTemplate)(const char *fileName);
        void (*releaseObjectTemplate)(const ObjectTemplate *objectTemplate);
        // SoundTemplateList::fetch(name, NULL, NULL) / release
        const SoundTemplate *(*fetchSoundTemplate)(const char *fileName);
        void (*releaseSoundTemplate)(const SoundTemplate *soundTemplate);
        // ClientEffectTemplateList::fetch(CrcLowerString(name)) / ClientEffectTemplate::release
        const ClientEffectTemplate *(*fetchClientEffectTemplate)(const char *fileName);
        void (*releaseClientEffectTemplate)(const ClientEffectTemplate *clientEffectTemplate);
        // ShaderTemplateList::fetch(const char *) / ShaderTemplate::release (GlowData shader templates)
        const ShaderTemplate *(*fetchShaderTemplate)(const char *fileName);
        void (*releaseShaderTemplate)(const ShaderTemplate *shaderTemplate);

        // ---- audio --------------------------------------------------------------------------------------------------------------------
        // Audio::attachSound(name, object, NULL) (AudioBindings installs it with the Object -> AudioObject adapter).  Default: UNIMPLEMENTED log
        // returns the invalid SoundId.
        SoundId (*attachSound)(const char *soundTemplateName, Object &object);
        // Audio::stopSound(soundId, fadeOutTime).  Default: UNIMPLEMENTED log.
        void (*stopSound)(const SoundId &soundId, float fadeOutTime);

        // ---- classes of other libraries -----------------------------------------------------------------------------------------------
        // new SunTrackingObject(yawMaximumRadiansPerSecond) (the object has a 0xb8 byte layout of its own); NULL = not available
        Object *(*createSunTrackingObject)(float yawMaximumRadiansPerSecond);
        // SunTrackingObject::setBarrel(barrel, pitchMin, pitchMax, pitchMaxPerSecond)
        void (*sunTrackingObjectSetBarrel)(Object &sunTrackingObject, Object &barrel, float pitchMinimumRadians, float pitchMaximumRadians, float pitchMaximumRadiansPerSecond);
        // SunTrackingObject::setState(on) -- called for every child object of the object (a child that is not a SunTrackingObject is ignored)
        void (*sunTrackingObjectSetState)(Object &childObject, bool on);
        // new TurretObject(yawMaximumRadiansPerSecond); NULL = not available
        Object *(*createTurretObject)(float yawMaximumRadiansPerSecond);
        // TurretObject::setBarrel
        void (*turretObjectSetBarrel)(Object &turretObject, Object &barrel, float pitchMinimumRadians, float pitchMaximumRadians, float pitchMaximumRadiansPerSecond);
        // TurretObject::setWeapon(weaponObjectTemplate, muzzleTransform, speed, expirationTime)
        void (*turretObjectSetWeapon)(Object &turretObject, const ObjectTemplate *weaponObjectTemplate, const Transform &muzzleTransform, float speed, float expirationTime);
        // new GlowAppearance(front, back, color, scaleMin, scaleMaxFront, scaleMaxBack) (GlowData::createAppearance)
        Appearance *(*createGlowAppearance)(const GlowData &glowData);
        // ClearNonCollidableFloraNotification::getInstance (added with Object::addNotification when the data file lists clear flora entries)
        const ObjectNotification *(*getClearNonCollidableFloraNotification)();
        // new FlagController(object, windSpeedScale, maxAnimationSpeed) / new BannerController(object, windSpeedScale, lift, maxAnimationSpeed)
        Controller *(*createFlagController)(Object &flagObject, float windSpeedScale, float maxAnimationSpeed);
        Controller *(*createBannerController)(Object &bannerObject, float windSpeedScale, float liftRadiansPerUnitSpeed, float maxAnimationSpeed);
    };

    Hooks &hooks();             // the process wide table
    void resetHooks();          // restore the defaults
    // logs "UNIMPLEMENTED: <what>" once per distinct text (and counts the call)
    void unimplemented(const char *what);
    int  getUnimplementedCount();
    void resetUnimplementedLog();
}

#endif
