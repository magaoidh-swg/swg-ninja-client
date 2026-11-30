// ControllerTestSupport.h -- the test doubles of controller_unit_test.
//
//   CycleAnimation : a SkeletalAnimation that plays cycles of a configurable length (alterSingleCycle consumes at most the rest of the cycle and reports the unused time
//     in deltaTimeRemaining like the real animations do), optionally dies after a number of cycles (returning false with a replacement), and answers every query
//     from plain numbers.  It records the calls it receives.
//   NamesMap : a TransformNameMap over explicit names (vtable order of the original: destructor, find, get index, count, name).
#ifndef SWG_TESTS_CONTROLLERTESTSUPPORT_H
#define SWG_TESTS_CONTROLLERTESTSUPPORT_H

#include "SkeletalAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include <cstdint>
#include <string>
#include <vector>

namespace ControllerTest
{
    struct Params
    {
        int   transformCount = 4;
        int   transformPriority = 0;
        int   locomotionPriority = 0;
        float cycleDistance = 1.0f;
        float cycleLength = 1.0f;            // time of one cycle; <= 0: alterSingleCycle consumes nothing (a misbehaving animation)
        int   cyclesBeforeDeath = -1;        // >= 0: after that many completed cycles alterSingleCycle returns false
        SkeletalAnimation *replacement = nullptr;
        bool  keepAliveWithoutProgress = true;
        Quaternion rotation;                 // evaluateTransformComponents: rotation = this rotated by the transform index
        Vector     translation;
        Quaternion locoRotation;
        Vector     locoTranslation;
        std::vector<std::string> messageNames;     // getMessageCount / getMessageName
        int   signalEveryAlter = -1;               // >= 0: every alterSingleCycle call signals message (alterCalls % messageCount) with elapsed time = alterCalls
        int   id = 0;
    };

    class CycleAnimation : public SkeletalAnimation
    {
    public:
        explicit CycleAnimation(const Params &p) : SkeletalAnimation(nullptr), params(p)
        {
            for (size_t i = 0; i < p.messageNames.size(); ++i)
                names.push_back(new CrcLowerString(p.messageNames[i].c_str()));
        }

        virtual bool alterSingleCycle(float deltaTime, SkeletalAnimation *&replacementAnimation, float &deltaTimeRemaining)
        {
            ++alterCalls;
            lastDeltaTime = deltaTime;
            totalDeltaTime += deltaTime;
            replacementAnimation = nullptr;
            if (params.cycleLength <= 0.0f)
            {
                deltaTimeRemaining = deltaTime;
                return params.keepAliveWithoutProgress;
            }
            const float left = params.cycleLength - position;
            if (deltaTime < left)
            {
                position += deltaTime;
                deltaTimeRemaining = 0.0f;
            }
            else
            {
                deltaTimeRemaining = deltaTime - left;
                position = params.cycleLength;
                if (!cycleCounted)
                {
                    ++completedCycles;
                    cycleCounted = true;
                }
            }
            if (params.cyclesBeforeDeath >= 0 && completedCycles > params.cyclesBeforeDeath)
            {
                replacementAnimation = params.replacement;
                return false;
            }
            return true;
        }
        virtual void startNewCycle() { ++startNewCycleCalls; position = 0.0f; cycleCounted = false; }
        virtual int getTransformCount() const { return params.transformCount; }
        virtual void evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation)
        {
            ++evaluateCalls;
            lastIndex = index;
            rotation = Quaternion(params.rotation.w, params.rotation.x + 0.01f * static_cast<float>(index), params.rotation.y, params.rotation.z);
            translation = Vector(params.translation.x + static_cast<float>(index), params.translation.y, params.translation.z + 0.5f * position);
        }
        virtual int getTransformPriority(int index) const { return params.transformPriority + (index & 1); }
        virtual int getLocomotionPriority() const { return params.locomotionPriority; }
        virtual void getScaledLocomotion(Quaternion &rotation, Vector &translation) const
        {
            rotation = params.locoRotation;
            translation = Vector(params.locoTranslation.x, params.locoTranslation.y, params.locoTranslation.z + position);
        }
        virtual float getCycleScaledLocomotionDistance() const { return params.cycleDistance; }
        virtual int getFrameCount() const { return 30; }
        virtual float getRecordedFramesPerSecond() const { return 30.0f; }
        virtual void setPlaybackFramesPerSecond(float) {}
        virtual float getPlaybackFramesPerSecond() const { return 30.0f; }
        virtual int getMessageCount() const { return static_cast<int>(names.size()); }
        virtual const CrcLowerString &getMessageName(int index) const { return *names[static_cast<size_t>(index)]; }
        virtual void getSignaledMessages(std::vector<int> &indices, std::vector<float> &elapsed) const
        {
            if (params.signalEveryAlter >= 0 && !names.empty())
            {
                indices.push_back(alterCalls % static_cast<int>(names.size()));
                elapsed.push_back(static_cast<float>(alterCalls));
                if (params.signalEveryAlter > 0)
                {
                    indices.push_back((alterCalls + 1) % static_cast<int>(names.size()));
                    elapsed.push_back(0.5f * static_cast<float>(alterCalls));
                }
            }
        }
        virtual SkeletalAnimation *resolveSkeletalAnimation() { return this; }

        Params params;
        float position = 0.0f;
        bool  cycleCounted = false;
        int   completedCycles = 0;
        int   alterCalls = 0;
        int   startNewCycleCalls = 0;
        int   evaluateCalls = 0;
        float lastDeltaTime = 0.0f;
        float totalDeltaTime = 0.0f;
        int   lastIndex = -1;
        std::vector<CrcLowerString *> names;

    protected:
        virtual ~CycleAnimation()
        {
            for (size_t i = 0; i < names.size(); ++i)
                delete names[i];
        }
    };

    struct NamesMap : public TransformNameMap
    {
        std::vector<PersistentCrcString *> names;
        explicit NamesMap(int count = 0) { for (int i = 0; i < count; ++i) add("joint" + std::to_string(i)); }
        ~NamesMap() { for (size_t i = 0; i < names.size(); ++i) delete names[i]; }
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
}

#endif
