// CuiOverlayHost.cpp -- the default host (a client without a game world) and the host registry.  See CuiOverlayHost.h.
#include "CuiOverlayHost.h"
#include "CuiConsentManager.h"
#include "GameNetwork.h"
#include "SurveyConsentMessages.h"

#include "CuiOverlayExternals.h"

namespace
{
    using namespace CuiOverlay;

    class DefaultHost : public CuiOverlayHost
    {
    public:
        ObjectHandle getPlayer() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getPlayer (Game::getPlayer): no player"); return nullptr; }
        ObjectHandle getPlayerCreature() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getPlayerCreature (Game::getPlayerCreature): no player"); return nullptr; }
        ObjectHandle getClientPlayer() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getClientPlayer (Game::getClientPlayer): no player"); return nullptr; }
        ObjectHandle getCamera() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getCamera (Game::getCamera): no camera"); return nullptr; }
        bool isViewFirstPerson() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::isViewFirstPerson (Game): third person"); return false; }
        bool getSinglePlayer() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getSinglePlayer: network mode"); return false; }
        float getElapsedTime() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getElapsedTime (Game::getElapsedTime): 0"); return 0.0f; }
        float getFrameTime() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getFrameTime (Clock::frameTime): 0"); return 0.0f; }
        void getRenderTargetSize(int &width, int &height) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::getRenderTargetSize (Graphics): 800 x 600");
            width = 800;
            height = 600;
        }
        bool hasScene() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::hasScene (Game scene): no scene"); return false; }
        ObjectHandle findObject(int64_t) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::findObject (CachedNetworkId::getObject): no object is found"); return nullptr; }
        bool describe(ObjectHandle, ObjectInfo &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::describe (Object / ClientObject / CreatureObject accessors): nothing known"); return false; }
        bool describeExtent(ObjectHandle, ObjectExtentInfo &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::describeExtent (Object::getTangibleExtent ...): no appearance"); return false; }
        int getNumberOfChildObjects(ObjectHandle) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getNumberOfChildObjects (Object): none"); return 0; }
        ObjectHandle getChildObject(ObjectHandle, int) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getChildObject (Object): none"); return nullptr; }
        Transform getTransformO2P(ObjectHandle) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getTransformO2P (Object +0x50): identity"); return Transform(); }
        bool describeAppearanceBox(ObjectHandle, AppearanceBox &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::describeAppearanceBox (Appearance::getExtent): no box"); return false; }
        void findObjectsInRange(const Vector &, float, std::vector<ObjectHandle> &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::findObjectsInRange (ClientWorld): none"); }
        ObjectHandle findObjectByLocalizedAbbrev(const Vector &, const Unicode::String &, float, bool) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::findObjectByLocalizedAbbrev (ClientWorld): none");
            return nullptr;
        }
        bool collide(ObjectHandle, const Vector &, const Vector &, ObjectHandle &hit) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::collide (ClientWorld::collide): nothing is hit");
            hit = nullptr;
            return false;
        }
        bool isAppearanceLoaded(ObjectHandle) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::isAppearanceLoaded (Appearance): not loaded"); return false; }
        UIColor findColorForObject(ObjectHandle, bool) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::findColorForObject (CuiGameColorManager): white");
            return UIColor::white;
        }
        void enqueueText(const Unicode::String &, const TextEnqueueInfo &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::enqueueText (CuiTextManager): the text is dropped"); }
        UITextStyle *getTextStyle(long) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getTextStyle (CuiTextManager): no style"); return nullptr; }
        Unicode::String getGuildAbbrev(int) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getGuildAbbrev (GuildObject): empty"); return Unicode::String(); }
        Unicode::String getLocalizedFactionRank(ObjectHandle) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getLocalizedFactionRank (CreatureObject): empty"); return Unicode::String(); }
        bool groupHasMember(int64_t, int64_t) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::groupHasMember (GroupObject::findMember): not a member"); return false; }
        bool projectInCameraSpace(ObjectHandle, const Vector &, float *, float *, float *, bool) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::projectInCameraSpace (Camera): off screen");
            return false;
        }
        NamePreferences getNamePreferences() override { CuiOverlayExternals::unimplemented("CuiOverlayHost::getNamePreferences (CuiPreferences): nothing is drawn"); return NamePreferences(); }
        bool getChatBubblesMinimized() override { return false; }
        bool getChatBubblesEnabled() override { return true; }
        bool getChatBubbleEmotesEnabled() override { return true; }
        float getChatBubbleDurationScale() override { return 0.08f; }
        float getChatBubbleDurationMin() override { return 3.0f; }
        float getChatBubbleDurationMax() override { return 10.0f; }
        float getChatBubbleFontSize() override { return 1.0f; }
        float getChatBubbleRangeFactor() override { return 1.0f; }
        int getChatBubblesMaxStackHeight() override { return 3; }
        void registerIntOption(int *, const char *, const char *) override {}
        void registerFloatOption(float *, const char *, const char *) override {}
        void faceTowards(ObjectHandle, const Vector &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::faceTowards (CreatureController::face): nothing happens"); }
        void playAnimationWithFaceTracking(ObjectHandle, const std::string &, ObjectHandle) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::playAnimationWithFaceTracking (CreatureController): nothing is played");
        }
        void playAction(ObjectHandle, const std::string &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::playAction (SkeletalAppearance2): nothing is played"); }
        void enqueueCommand(uint32_t, int64_t, const Unicode::String &) override { CuiOverlayExternals::unimplemented("CuiOverlayHost::enqueueCommand (ClientCommandQueue): nothing is sent"); }
        void sendConsentResponse(int64_t playerId, int32_t consentId, bool accepted) override
        {
            // ConsentResponseMessage through GameNetwork::send
            if (!GameNetwork::isInstalled())
            {
                CuiOverlayExternals::unimplemented("CuiOverlayHost::sendConsentResponse (GameNetwork): GameNetwork is not installed, nothing is sent");
                return;
            }
            GameNetwork::send(ConsentResponseMessage(playerId, consentId, accepted), true);
        }
        void sendConsentResponseLocal(int32_t consentId, bool accepted) override { CuiConsentManager::handleResponse(consentId, accepted); }
        void addFlyText(ObjectHandle, const Unicode::String &, float, const float *, float, bool, bool, bool) override
        {
            CuiOverlayExternals::unimplemented("CuiOverlayHost::addFlyText (ClientObject::addFlyText): nothing is shown");
        }
        DamageDisplaySettings getDamageDisplaySettings() override { return DamageDisplaySettings(); }
        void reportUnimplemented(const char *what) override { CuiOverlayExternals::unimplemented(what); }
    };

    CuiOverlayHost *s_host = nullptr;
}

CuiOverlay::CuiOverlayHost &CuiOverlay::CuiOverlayHost::get()
{
    static DefaultHost s_default;
    return s_host ? *s_host : static_cast<CuiOverlayHost &>(s_default);
}

void CuiOverlay::CuiOverlayHost::set(CuiOverlayHost *host)
{
    s_host = host;
}
