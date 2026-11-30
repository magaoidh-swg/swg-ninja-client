#pragma once
#include "CuiOverlayHost.h"
#include <string>
#include <vector>
namespace CuiOverlay
{
struct TestHostBase : CuiOverlayHost
{
// generated from CuiOverlayHost.h: every method answers with a neutral default; tests derive and override what they exercise
    ObjectHandle getPlayer() override { return nullptr; }
    ObjectHandle getPlayerCreature() override { return nullptr; }
    ObjectHandle getClientPlayer() override { return nullptr; }
    ObjectHandle getCamera() override { return nullptr; }
    bool isViewFirstPerson() override { return false; }
    bool getSinglePlayer() override { return false; }
    float getElapsedTime() override { return 0.0f; }
    float getFrameTime() override { return 0.0f; }
    void getRenderTargetSize(int &, int &) override {}
    bool hasScene() override { return false; }
    ObjectHandle findObject(int64_t) override { return nullptr; }
    bool describe(ObjectHandle, ObjectInfo &) override { return false; }
    bool describeExtent(ObjectHandle, ObjectExtentInfo &) override { return false; }
    int getNumberOfChildObjects(ObjectHandle) override { return 0; }
    ObjectHandle getChildObject(ObjectHandle, int) override { return nullptr; }
    Transform getTransformO2P(ObjectHandle) override { return Transform(); }
    bool describeAppearanceBox(ObjectHandle, AppearanceBox &) override { return false; }
    void findObjectsInRange(const Vector &, float, std::vector<ObjectHandle> &) override {}
    ObjectHandle findObjectByLocalizedAbbrev(const Vector &, const Unicode::String &, float, bool) override { return nullptr; }
    bool collide(ObjectHandle, const Vector &, const Vector &, ObjectHandle &) override { return false; }
    bool isAppearanceLoaded(ObjectHandle) override { return false; }
    UIColor findColorForObject(ObjectHandle, bool) override { return UIColor(); }
    void enqueueText(const Unicode::String &, const TextEnqueueInfo &) override {}
    UITextStyle * getTextStyle(long) override { return nullptr; }
    Unicode::String getGuildAbbrev(int) override { return Unicode::String(); }
    Unicode::String getLocalizedFactionRank(ObjectHandle) override { return Unicode::String(); }
    bool groupHasMember(int64_t, int64_t) override { return false; }
    bool projectInCameraSpace(ObjectHandle, const Vector &, float *, float *, float *, bool) override { return false; }
    NamePreferences getNamePreferences() override { return NamePreferences(); }
    bool getChatBubblesMinimized() override { return false; }
    bool getChatBubblesEnabled() override { return false; }
    bool getChatBubbleEmotesEnabled() override { return false; }
    float getChatBubbleDurationScale() override { return 0.0f; }
    float getChatBubbleDurationMin() override { return 0.0f; }
    float getChatBubbleDurationMax() override { return 0.0f; }
    float getChatBubbleFontSize() override { return 0.0f; }
    float getChatBubbleRangeFactor() override { return 0.0f; }
    int getChatBubblesMaxStackHeight() override { return 0; }
    void registerIntOption(int *, const char *, const char *) override {}
    void registerFloatOption(float *, const char *, const char *) override {}
    void faceTowards(ObjectHandle, const Vector &) override {}
    void playAnimationWithFaceTracking(ObjectHandle, const std::string &, ObjectHandle) override {}
    void playAction(ObjectHandle, const std::string &) override {}
    void enqueueCommand(uint32_t, int64_t, const Unicode::String &) override {}
    void sendConsentResponse(int64_t, int32_t, bool) override {}
    void sendConsentResponseLocal(int32_t, bool) override {}
    void addFlyText(ObjectHandle, const Unicode::String &, float, const float*, float, bool, bool, bool) override {}
    DamageDisplaySettings getDamageDisplaySettings() override { return DamageDisplaySettings(); }
    void reportUnimplemented(const char *) override {}
};
}
