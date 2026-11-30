// W2303Support.h -- TEST-ONLY helpers of the space radar tests: the page loader with the real widget classes, a canvas the tests can inspect, an image that records its calls, a
// bit comparison of floats and the x87 precision switch.
#ifndef SWG_TESTS_W23_03_SUPPORT_H
#define SWG_TESTS_W23_03_SUPPORT_H

#include "CuiStringVariablesManager.h"
#include "LocalizationManager.h"
#include "ProsePackageManagerClient.h"
#include "TreeFileFactory.h"
#include "UIBaseObject.h"
#include "UICanvas.h"
#include "UIData.h"
#include "UIDataLoaders.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderSetup.h"
#include "UIManager.h"
#include "UIMenuSetup.h"
#include "UIPage.h"
#include "UIVolumePage.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cfloat>
#include <cstdint>
#include <cstring>
#include <float.h>
#include <map>
#include <string>
#include <vector>

namespace W2303Test
{
    inline Unicode::String W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    inline std::string NU(const UIString &s) { return Unicode::wideToNarrow(s); }

    inline uint32_t bitsOf(float f)
    {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        return u;
    }
    inline bool sameBits(float a, float b) { return bitsOf(a) == bitsOf(b); }

    // the retail client runs the x87 at 24 bits (Direct3D); the unit tests of the arithmetic run at both settings
    inline void setPrecision24(bool pc24)
    {
        unsigned int cw = 0;
        _controlfp_s(&cw, pc24 ? _PC_24 : _PC_53, _MCW_PC);
    }

    // ---- in-memory string tables: string/en/<table>.stf from a memory file factory ---------------------------------------------------------------------------------------------
    typedef std::map<std::string, std::map<std::string, std::string> > StringTables;
    inline void installLocalization(const StringTables &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (StringTables::const_iterator t = tables.begin(); t != tables.end(); ++t)
        {
            std::vector<uint8_t> v;
            auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
            put32(0xabcd);
            v.push_back(1);
            put32(100);
            put32(static_cast<uint32_t>(t->second.size()));
            uint32_t id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(0);
                put32(static_cast<uint32_t>(i->second.size()));
                for (size_t k = 0; k < i->second.size(); ++k)
                {
                    v.push_back(static_cast<uint8_t>(i->second[k]));
                    v.push_back(0);
                }
            }
            id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(static_cast<uint32_t>(i->first.size()));
                for (size_t k = 0; k < i->first.size(); ++k)
                    v.push_back(static_cast<uint8_t>(i->first[k]));
            }
            f->add("string/en/" + t->first + ".stf", v);
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // the prose package manager's seams: the objects by id, no grammar table; the text is left alone and the digit variable of the package is recorded
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        ProseHost() : lastDigit(0), calls(0) {}
        virtual void *getObjectById(const NetworkId &) { return nullptr; }
        virtual bool getRawMessage(const StringId &, void *, void *, Unicode::String &) { return false; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &variables)
        {
            lastDigit = variables.digit_i;
            ++calls;
            return raw;
        }
        int lastDigit;
        int calls;
    };

    // the loader tokens of the real widgets (Page, Text, Image, Button, Composite, Ellipse, the effectors, Data, PopupMenu, VolumePage)
    inline void installLoaders()
    {
        static bool done = false;
        if (done)
            return;
        done = true;
        UIDataLoaders::registerAll();
        UIMenuSetup::install();
        UIMenuSetup::installDependencyStandIns();
        UIVolumePage::registerLoader();
    }

    // loads a document; returns the page at `pageName` (a path below the first top level object) or the first top level page
    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        installLoaders();
        UILoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *const root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // the page of a spherical radar ("radarSpherical" / "radarSpherical2"): the CodeData names are paths from the page (the real pages use the same names, the assets test proves it)
    inline std::string radarPageXml(const char *name, bool withGauges)
    {
        std::string doc = "<Page Name='";
        doc += name;
        doc += "' Size='200,100'><Data Name='CodeData' square='square' arrow='square.blips.arrow' arrowWaypoint='square.blips.arrowWaypoint' arrowBracket='square.blips.arrowBracket' "
               "arrowGroup='square.blips.arrowGroup' effectorWaypoint='effectorWaypoint' blipDefault='blipDefault' blipCorpse='blipCorpse' blipWaypoint='blipWaypoint' "
               "blipStructure='blipStructure' blipBracket='blipBracket' blipGroup='blipGroup' "
               "shieldsFrontLeft='shieldsFrontLeft' shieldsFrontRight='shieldsFrontRight' shieldsBackLeft='shieldsBackLeft' shieldsBackRight='shieldsBackRight' "
               "armorFrontLeft='armorFrontLeft' armorFrontRight='armorFrontRight' armorBackLeft='armorBackLeft' armorBackRight='armorBackRight' "
               "shieldOverDriveEffector='shieldOverDriveEffector' shieldPage='shieldPage'";
        if (withGauges)
            doc += " speedCurrent='speedCurrent' speedMax='speedMax' speedOverdrive='speedOverdrive' speedBoost='speedBoost' weaponCurrent='weaponCurrent'";
        doc += "/>"
               "<ColorEffector Name='effectorWaypoint'/><ColorEffector Name='shieldOverDriveEffector'/>"
               "<Page Name='square' Size='60,60'><Page Name='blips' Size='60,60' Location='0,0'>"
               "<Image Name='arrow' Size='8,8'/><Image Name='arrowWaypoint' Size='8,8'/><Image Name='arrowBracket' Size='8,8'/><Image Name='arrowGroup' Size='8,8'/>"
               "</Page></Page>"
               "<Image Name='blipDefault'/><Image Name='blipCorpse'/><Image Name='blipWaypoint'/><Image Name='blipStructure'/><Image Name='blipBracket'/><Image Name='blipGroup'/>"
               "<Ellipse Name='shieldsFrontLeft' Size='20,20'/><Ellipse Name='shieldsFrontRight' Size='20,20'/><Ellipse Name='shieldsBackLeft' Size='20,20'/>"
               "<Ellipse Name='shieldsBackRight' Size='20,20'/><Ellipse Name='armorFrontLeft' Size='20,20'/><Ellipse Name='armorFrontRight' Size='20,20'/>"
               "<Ellipse Name='armorBackLeft' Size='20,20'/><Ellipse Name='armorBackRight' Size='20,20'/>"
               "<Page Name='shieldPage' Size='20,20'/>";
        if (withGauges)
            doc += "<Ellipse Name='speedCurrent' Size='20,20' ArcEnd='0.5'/><Ellipse Name='speedMax' Size='20,20'/><Ellipse Name='speedOverdrive' Size='20,20' ArcEnd='0.8'/>"
                   "<Ellipse Name='speedBoost' Size='20,20'/><Ellipse Name='weaponCurrent' Size='20,20'/>";
        doc += "</Page>";
        return doc;
    }

    // the page of the planar radar ("radarPlanar")
    inline std::string planarPageXml()
    {
        return "<Page Name='radarPlanar' Size='200,100'><Data Name='CodeData' blipHead='blipHead' blipTail='blipTail'/><Image Name='blipHead' Size='6,6'/><Image Name='blipTail' Size='1,10'/></Page>";
    }

    // a canvas without a back end: the unit tests read its state
    class TestCanvas : public UICanvas
    {
    public:
        explicit TestCanvas(const UISize &size = UISize(512, 512)) : UICanvas(size) {}
        virtual ~TestCanvas() {}
        virtual UIBaseObject *Clone() const { return nullptr; }
        const UICanvasState &state() const { return GetCurrentState(); }
    };

    // an image that records the calls the radars make: the size it is given and the canvas translation / colour it is drawn under
    class RecordingImage : public UIImage
    {
    public:
        struct Draw
        {
            UISize size;
            int translationX, translationY;
            unsigned char r, g, b, a;
            float matrix[9];
        };
        RecordingImage() : UIImage(), draws(), sizes() {}
        static std::vector<const RecordingImage *> &renderLog()      // every Render in order, across all instances
        {
            static std::vector<const RecordingImage *> log;
            return log;
        }
        virtual ~RecordingImage() {}
        virtual void SetSize(const UISize &s)
        {
            sizes.push_back(s);
            UIImage::SetSize(s);
        }
        virtual void Render(UICanvas &canvas) const
        {
            const UICanvasState &s = canvas.GetCurrentState();
            Draw d;
            d.size = GetSize();
            d.translationX = s.Translation.x;
            d.translationY = s.Translation.y;
            d.r = s.Color.r;
            d.g = s.Color.g;
            d.b = s.Color.b;
            d.a = s.Color.a;
            for (int i = 0; i < 9; ++i)
                d.matrix[i] = s.TransformationMatrix[i / 3][i % 3];
            const_cast<RecordingImage *>(this)->draws.push_back(d);
            renderLog().push_back(this);
        }
        std::vector<Draw> draws;
        std::vector<UISize> sizes;
    };
}

#endif
