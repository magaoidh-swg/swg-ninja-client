// VariantsTestSupport.h -- test doubles of variants_unit_test.
//
//   ScriptedAnimation / ScriptedTemplate : a SkeletalAnimation / SkeletalAnimationTemplate whose answers are plain configurable numbers and which records the calls it
//     receives.  The SkeletalAnimation virtual table has the slot order of the original (alterSingleCycle .. resolveSkeletalAnimation, then the destructor).
//   NameListMap : a TransformNameMap over explicit names (vtable order of the original: destructor, find, get index, count, name).
#ifndef SWG_TESTS_VARIANTSTESTSUPPORT_H
#define SWG_TESTS_VARIANTSTESTSUPPORT_H

#include "AnimationVariantsCommon.h"
#include "SkeletalAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include "SyntheticAnimations.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace VariantsTest
{
    struct Params
    {
        int   transformCount = 1;
        int   transformPriority = 0;
        std::vector<int> transformPriorities;    // when not empty: transformPriorities[index % size]
        int   locomotionPriority = 0;
        float cycleDistance = 0.0f;
        int   frameCount = 30;
        float recordedFps = 30.0f;
        float playbackFps = 30.0f;
        Quaternion rotation;                 // evaluateTransformComponents / getScaledLocomotion output
        Vector     translation;
        Quaternion locoRotation;
        Vector     locoTranslation;
        int   messageCount = 0;
        float remainingTime = 0.0f;          // written by alterSingleCycle to deltaTimeRemaining
        bool  keepAlive = true;              // alterSingleCycle result
        int   dieAfterAlters = -1;           // when >= 0 alterSingleCycle returns false from that call on (with the replacement below)
        SkeletalAnimation *replacement = nullptr;
        int   id = 0;
    };

    class ScriptedAnimation : public SkeletalAnimation
    {
    public:
        ScriptedAnimation(const SkeletalAnimationTemplate *t, const Params &p) : SkeletalAnimation(t), params(p) {}

        virtual bool alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
        {
            ++alterCalls;
            lastDeltaTime = deltaTime;
            totalDeltaTime += deltaTime;
            deltaTimeRemaining = params.remainingTime;
            replacementAnimation = nullptr;
            if (params.dieAfterAlters >= 0 && alterCalls > params.dieAfterAlters)
            {
                replacementAnimation = params.replacement;
                return false;
            }
            return params.keepAlive;
        }
        virtual void startNewCycle() { ++startNewCycleCalls; }
        virtual int getTransformCount() const { return params.transformCount; }
        virtual void evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation) { lastIndex = index; rotation = params.rotation; translation = params.translation; }
        virtual int getTransformPriority(int index) const
        {
            return params.transformPriorities.empty() ? params.transformPriority : params.transformPriorities[static_cast<size_t>(index) % params.transformPriorities.size()];
        }
        virtual int getLocomotionPriority() const { return params.locomotionPriority; }
        virtual void getScaledLocomotion(Quaternion &rotation, Vector &translation) const { rotation = params.locoRotation; translation = params.locoTranslation; }
        virtual float getCycleScaledLocomotionDistance() const { return params.cycleDistance; }
        virtual int getFrameCount() const { return params.frameCount; }
        virtual float getRecordedFramesPerSecond() const { return params.recordedFps; }
        virtual void setPlaybackFramesPerSecond(float fps) { lastPlaybackFpsSet = fps; params.playbackFps = fps; }
        virtual float getPlaybackFramesPerSecond() const { return params.playbackFps; }
        virtual int getMessageCount() const { return params.messageCount; }
        virtual const CrcLowerString &getMessageName(int) const { return CrcLowerString::getEmpty(); }
        virtual void getSignaledMessages(std::vector<int> &indices, std::vector<float> &elapsed) const
        {
            for (int i = 0; i < params.messageCount; ++i)
            {
                indices.push_back(i);
                elapsed.push_back(static_cast<float>(params.id));
            }
        }
        virtual SkeletalAnimation *resolveSkeletalAnimation() { return this; }

        Params params;
        int   alterCalls = 0;
        int   startNewCycleCalls = 0;
        float lastDeltaTime = 0.0f;
        float totalDeltaTime = 0.0f;
        int   lastIndex = -1;
        float lastPlaybackFpsSet = -1.0f;

    protected:
        virtual ~ScriptedAnimation() {}
    };

    class ScriptedTemplate : public SkeletalAnimationTemplate
    {
    public:
        explicit ScriptedTemplate(const Params &p, const char *name = "") : SkeletalAnimationTemplate(CrcLowerString(name)), params(p) {}
        virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &, const TransformNameMap &) const
        {
            ScriptedAnimation *const a = new ScriptedAnimation(this, params);
            a->fetch();
            lastCreated = a;
            ++createCount;
            if (keepCreated)
            {
                a->fetch();                      // the test keeps its own reference to every created animation (released by releaseCreated)
                created.push_back(a);
            }
            return a;
        }
        void releaseCreated() { for (size_t i = 0; i < created.size(); ++i) created[i]->release(); created.clear(); }
        Params params;
        bool keepCreated = false;
        mutable std::vector<ScriptedAnimation *> created;
        mutable ScriptedAnimation *lastCreated = nullptr;
        mutable int createCount = 0;
    protected:
        virtual ~ScriptedTemplate() {}
    };

    // FORM TEST { INFO { int32 id } } -> a ScriptedTemplate whose parameters come from the global table
    inline std::map<int, Params> &testParams() { static std::map<int, Params> m; return m; }
    inline std::map<int, ScriptedTemplate *> &createdTemplates() { static std::map<int, ScriptedTemplate *> m; return m; }
    inline SkeletalAnimationTemplate *createTestTemplate(const CrcLowerString &name, Iff &iff)
    {
        SkelIff::enterForm(iff, TAG_STR("TEST"));
        SkelIff::enterChunk(iff, TAG_STR("INFO"));
        const int id = static_cast<int>(iff.read_int32());
        SkelIff::exitChunk(iff);
        SkelIff::exitForm(iff);
        Params p = testParams()[id];
        p.id = id;
        ScriptedTemplate *t = new ScriptedTemplate(p, name.getString());
        createdTemplates()[id] = t;
        return t;
    }
    inline void writeTestTemplate(Synth::IffBuilder &w, int id)
    {
        w.beginForm("TEST");
        w.beginChunk("INFO"); w.i32(id); w.endChunk();
        w.endForm();
    }

    struct NameListMap : public TransformNameMap
    {
        std::vector<PersistentCrcString *> names;
        explicit NameListMap(int count = 0) { for (int i = 0; i < count; ++i) add("joint" + std::to_string(i)); }
        ~NameListMap() { for (size_t i = 0; i < names.size(); ++i) delete names[i]; }
        void add(const std::string &n) { names.push_back(new PersistentCrcString(n.c_str(), true)); }
        virtual void findTransformIndex(CrcString const &name, int *idx, bool *found) const
        {
            for (size_t i = 0; i < names.size(); ++i) if (*names[i] == name) { *idx = static_cast<int>(i); *found = true; return; }
            *found = false;
        }
        virtual int getTransformIndex(CrcString const &name) const { int i = 0; bool f = false; findTransformIndex(name, &i, &f); return i; }
        virtual int getTransformCount() const { return static_cast<int>(names.size()); }
        virtual CrcString const &getTransformName(int index) const { return *names[static_cast<size_t>(index)]; }
    };

    inline Quaternion yRotation(float degrees)
    {
        const float half = degrees * 0.5f * 3.14159265358979f / 180.0f;
        return Quaternion(std::cos(half), 0.0f, std::sin(half), 0.0f);
    }
}

#endif
