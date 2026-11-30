// ClientWorldExternals.cpp -- default hooks of the ClientWorld seams (see ClientWorldExternals.h).
#include "ClientWorldExternals.h"

#include "Object.h"
#include "ObjectTemplate.h"
#include "SharedObjectTemplate.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace ClientWorldExternals
{
    namespace
    {
        Hooks &storage();

        std::set<std::string> &loggedTexts()
        {
            static std::set<std::string> s;
            return s;
        }
        std::vector<std::string> &registeredFlags()
        {
            static std::vector<std::string> v;
            return v;
        }

        Object *defaultGetPlayer() { return nullptr; }
        void defaultExecuteClientCommands() { unimplemented("ClientCommandQueue::executeClientCommands (the command queue is not reconstructed)"); }
        void defaultRegisterDebugFlag(bool *flag, const char *section, const char *name, void (*)())
        {
            (void)flag;
            registeredFlags().push_back(std::string(section) + "/" + name);
        }
        void defaultUnregisterDebugFlag(bool *) {}
        bool defaultHasTerrain() { return false; }
        bool defaultTerrainCollide(const float *, const float *, float *) { return false; }
        // reads the threshold through template vtable slot 9 (asSharedObjectTemplate) and SharedObjectTemplate
        // getScaleThresholdBeforeExtentTest; both are implemented, so the default is the real lookup (false only without a shared template)
        bool defaultScaleThreshold(const Object *object, float *outThreshold)
        {
            const ObjectTemplate *const objectTemplate = object ? object->getObjectTemplate() : nullptr;
            const SharedObjectTemplate *const sharedTemplate = objectTemplate ? objectTemplate->asSharedObjectTemplate() : nullptr;
            if (!sharedTemplate)
                return false;
            *outThreshold = sharedTemplate->getScaleThresholdBeforeExtentTest();
            return true;
        }
        bool defaultRenderCamera(Object *)
        {
            unimplemented("Camera::renderScene (ClientWorld::draw)");
            return false;
        }
        // register / unregister the hooks only when a terrain object exists (and is in the world): without terrain the original
        // does nothing either; with one the work is not done here, so it is logged
        void defaultAddTerrainRenderHooks(const Camera *)
        {
            if (storage().hasTerrain())
                unimplemented("ClientWorld::addRenderHookFunctions: terrain render hooks on the world cell (terrain package)");
        }
        void defaultRemoveTerrainRenderHooks()
        {
            if (storage().hasTerrain())
                unimplemented("ClientWorld::removeRenderHookFunctions: terrain render hooks on the world cell (terrain package)");
        }

        Hooks makeDefaults()
        {
            Hooks h;
            h.getPlayer = &defaultGetPlayer;
            h.executeClientCommands = &defaultExecuteClientCommands;
            h.registerDebugFlag = &defaultRegisterDebugFlag;
            h.unregisterDebugFlag = &defaultUnregisterDebugFlag;
            h.hasTerrain = &defaultHasTerrain;
            h.terrainCollide = &defaultTerrainCollide;
            h.terrainCollideObjects = &defaultTerrainCollide;
            h.getScaleThresholdBeforeExtentTest = &defaultScaleThreshold;
            h.renderCamera = &defaultRenderCamera;
            h.addTerrainRenderHooks = &defaultAddTerrainRenderHooks;
            h.removeTerrainRenderHooks = &defaultRemoveTerrainRenderHooks;
            return h;
        }

        Hooks &storage()
        {
            static Hooks h = makeDefaults();
            return h;
        }
    }

    Hooks &hooks() { return storage(); }
    void resetHooks()
    {
        storage() = makeDefaults();
        registeredFlags().clear();
    }

    void unimplemented(const char *what)
    {
        if (loggedTexts().insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }

    const char *const *getRegisteredFlags(int *count)
    {
        static std::vector<const char *> pointers;
        pointers.clear();
        for (size_t i = 0; i < registeredFlags().size(); ++i)
            pointers.push_back(registeredFlags()[i].c_str());
        if (count)
            *count = static_cast<int>(pointers.size());
        return pointers.empty() ? nullptr : &pointers[0];
    }
}
