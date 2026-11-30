// ExamineTestSupport.h -- TEST-ONLY helpers shared by the examine tests: recording stand-ins for the 3D widgets (CuiWidget3dObjectListViewer and
// CuiWidget3dPaperdoll belong to another library), a page loader that knows them, a scripted ExamineHost and the localization set-up.
#ifndef SWG_TESTS_EXAMINE_SUPPORT_H
#define SWG_TESTS_EXAMINE_SUPPORT_H

#include "ExamineHost.h"
#include "CuiMediator.h"
#include "LocalizationManager.h"
#include "AbstractFile.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "PlayerObject.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIUnknown.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace ExamineTest
{
    inline UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    inline std::string f2s(float f)
    {
        char b[48];
        std::snprintf(b, sizeof(b), "%.9g", static_cast<double>(f));
        return b;
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------------
    // CuiWidget3dObjectListViewer: records the calls of SwgCuiInventoryInfo in order
    class FakeViewer : public UIPage, public ExamineHost::ObjectViewer
    {
    public:
        FakeViewer() : pitch(0.5f), object(nullptr), rotateSpeed(-1.0f), lodBias(-1.0f) {}
        virtual UIWidget &widget() { return *this; }
        virtual float getCameraPitch() const { return pitch; }
        virtual void setCameraLodBias(float b) { lodBias = b; calls.push_back("lodBias:" + f2s(b)); }
        virtual void setAutoZoomOutOnly(bool b) { calls.push_back(std::string("autoZoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraZoomInWhileTurn(bool b) { calls.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        virtual void setAlterObjects(bool b) { calls.push_back(std::string("alterObjects:") + (b ? "1" : "0")); }
        virtual void setCameraLookAtCenter(bool b) { calls.push_back(std::string("lookAtCenter:") + (b ? "1" : "0")); }
        virtual void setDragYawOk(bool b) { calls.push_back(std::string("dragYawOk:") + (b ? "1" : "0")); }
        virtual void setPaused(bool b) { calls.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setRotateSpeed(float s) { rotateSpeed = s; calls.push_back("rotateSpeed:" + f2s(s)); }
        virtual void setCameraForceTarget(bool b) { calls.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setCameraTransformToObj(bool b) { calls.push_back(std::string("transformToObj:") + (b ? "1" : "0")); }
        virtual void setCameraLodBiasOverride(bool b) { calls.push_back(std::string("lodBiasOverride:") + (b ? "1" : "0")); }
        virtual void setCameraPitch(float p) { calls.push_back("pitch:" + f2s(p)); }
        virtual void setObject(Object *o) { object = o; calls.push_back(o ? "setObject" : "setObject:null"); }
        virtual void recomputeZoom() { calls.push_back("recomputeZoom"); }

        virtual const char *GetTypeName() const { return "CuiWidget3dObjectListViewer"; }
        virtual UIBaseObject *Clone() const { return new FakeViewer; }

        float pitch;
        Object *object;
        float rotateSpeed, lodBias;
        std::vector<std::string> calls;
        std::string joined() const
        {
            std::string s;
            for (size_t i = 0; i < calls.size(); ++i)
                s += (i ? "," : "") + calls[i];
            return s;
        }
    };

    // CuiWidget3dPaperdoll (a CuiWidget3dObjectViewer): the state fields the button handler reads / writes, with the setters of the original
    // clamps to [0, 1], sets / clears the flag bits
    class FakePaperdoll : public UIPage, public ExamineHost::Paperdoll
    {
    public:
        enum { F_autoComputeView = 0x2, F_zoomInterpolating = 0x10, F_alterObject = 0x40, F_paused = 0x200 };
        FakePaperdoll() : yaw(0.0f), targetZoom(0.0f), rotateSpeed(7.0f), flags(0), object(nullptr), autoComputeByte(0), min(0, 0, 0), max(0, 0, 0) {}
        virtual UIWidget &widget() { return *this; }
        virtual float getObjectYaw() const { return yaw; }
        virtual float getTargetZoom() const { return targetZoom; }
        virtual void setPaused(bool b) { setFlag(F_paused, b); calls.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setAutoComputeMinimumVectorFromExtent(bool b) { setFlag(F_autoComputeView, b); autoComputeByte = 1; calls.push_back(std::string("autoCompute:") + (b ? "1" : "0")); }
        virtual void setAlterObject(bool b) { setFlag(F_alterObject, b); calls.push_back(std::string("alter:") + (b ? "1" : "0")); }
        virtual void setObject(ClientObject *o, const Vector &mn, const Vector &mx) { object = o; min = mn; max = mx; calls.push_back(o ? "setObject" : "setObject:null"); }
        virtual void setTargetZoom(float z)
        {
            const float zero = 0.0f;
            const float clamped = z <= zero ? zero : z;
            targetZoom = 1.0f < clamped ? 1.0f : clamped;
            calls.push_back("targetZoom:" + f2s(targetZoom));
        }
        virtual void setZoomInterpolating(bool b) { setFlag(F_zoomInterpolating, b); calls.push_back(std::string("zoomInterp:") + (b ? "1" : "0")); }
        virtual void setObjectYaw(float y) { yaw = y; calls.push_back("yaw:" + f2s(y)); }
        virtual void setRotateSpeed(float s) { rotateSpeed = s; calls.push_back("rotateSpeed:" + f2s(s)); }

        virtual const char *GetTypeName() const { return "CuiWidget3dPaperdoll"; }
        virtual UIBaseObject *Clone() const { return new FakePaperdoll; }

        float yaw, targetZoom, rotateSpeed;
        unsigned flags;
        ClientObject *object;
        int autoComputeByte;
        Vector min, max;
        std::vector<std::string> calls;

    private:
        void setFlag(unsigned mask, bool b)
        {
            if (b)
                flags |= mask;
            else
                flags &= ~mask;
        }
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("CuiWidget3dObjectListViewer", &m_viewer);
            AddToken("CuiWidget3dPaperdoll", &m_paperdoll);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<FakeViewer> m_viewer;
        UIStandardLoader<FakePaperdoll> m_paperdoll;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        TestLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------------------------------------
    // the world behind ExamineHost
    class ScriptHost : public ExamineHost::Host
    {
    public:
        ScriptHost() : profanity(false), typeName(W("Type")), draftResult(false), unloadedResult(false) {}

        bool profanity;
        Unicode::String typeName;
        std::map<const PlayerObject *, Unicode::String> biographies;
        std::vector<std::string> log;
        std::vector<int64_t> guildRequests;
        std::map<int, Unicode::String> badgeDescriptions;          // bit index -> description
        bool draftResult;
        Unicode::String draftName, draftDesc, draftAttribs;
        bool unloadedResult;
        Unicode::String unloadedHeader;
        Unicode::String debugInfo;

        virtual bool isProfanityFiltered() { return profanity; }
        virtual Unicode::String filterText(const Unicode::String &text)
        {
            log.push_back("filter");
            Unicode::String r = text;
            const Unicode::String bad = W("darn");
            for (size_t p = r.find(bad); p != Unicode::String::npos; p = r.find(bad, p))
                r.replace(p, bad.size(), W("****"));
            return r;
        }
        virtual void requestBiography(PlayerObject &) { log.push_back("requestBiography"); }
        virtual void requestBadges(PlayerObject &) { log.push_back("requestBadges"); }
        virtual Unicode::String getBiography(const PlayerObject &player)
        {
            std::map<const PlayerObject *, Unicode::String>::const_iterator i = biographies.find(&player);
            return i == biographies.end() ? Unicode::String() : i->second;
        }
        virtual void sendGuildRequest(const NetworkId &id) { guildRequests.push_back(id.getValue()); }
        virtual std::vector<Unicode::String> getBadgeDescriptions(const std::vector<uint32_t> &bitmasks)
        {
            std::vector<Unicode::String> r;
            if (bitmasks.size() != 15)
                return r;
            for (size_t w = 0; w < bitmasks.size(); ++w)
                for (int b = 0; b < 32; ++b)
                    if (bitmasks[w] & (1u << b))
                    {
                        std::map<int, Unicode::String>::const_iterator i = badgeDescriptions.find(static_cast<int>(w) * 32 + b);
                        if (i != badgeDescriptions.end())
                            r.push_back(i->second);
                    }
            return r;
        }
        virtual Unicode::String getGameObjectTypeName(const ClientObject &) { return typeName; }
        virtual bool formatDraftSchematic(ClientObject &, Unicode::String &name, Unicode::String &desc, Unicode::String &attribs, int &frame)
        {
            log.push_back("draft");
            if (!draftResult)
                return false;
            name = draftName;
            desc = draftDesc;
            attribs = draftAttribs;
            frame = 5;
            return true;
        }
        virtual bool formatUnloadedObject(const NetworkId &, Unicode::String &header)
        {
            log.push_back("unloaded");
            if (!unloadedResult)
                return false;
            header = unloadedHeader;
            return true;
        }
        virtual void formatDebugInfo(Object &, Unicode::String &out)
        {
            log.push_back("debugInfo");
            out = debugInfo;
        }
    };

    // every string table is missing, so StringId::localize gives "[table]:text"
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }
}

#endif
