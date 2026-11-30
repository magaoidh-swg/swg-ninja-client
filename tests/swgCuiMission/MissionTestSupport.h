// MissionTestSupport.h -- TEST-ONLY helpers of the mission terminal tests: a page loader with the real control widgets (UITable, UITabbedPane, UIButton, UIText, UIData...), a recording
// CuiMissionHost (message boxes, controller messages, viewer, game state), in-memory string tables, and a builder of ClientMissionObjects from baseline bytes.
#ifndef SWG_TESTS_SWGCUIMISSION_SUPPORT_H
#define SWG_TESTS_SWGCUIMISSION_SUPPORT_H

#include "AbstractFile.h"
#include "ClientMissionObject.h"
#include "ClientMissionObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ObjectSocialExternals.h"
#include "ObjectSocialInstall.h"
#include "IntangibleObject.h"
#include "Emitter.h"
#include "Receiver.h"
#include "UIMessage.h"
#include "ClientWaypointObject.h"
#include "CuiMissionHost.h"
#include "CuiMissionManager.h"
#include "GameMessageEnvelope.h"
#include "IffSource.h"
#include "ObjectTemplateSupport.h"
#include "CrcString.h"
#include "Location.h"
#include "UIImage.h"
#include <algorithm>
#include "LocalizationManager.h"
#include "LocationArchive.h"
#include "Message.h"
#include "MissionMessages.h"
#include "NetworkIdArchive.h"
#include "StringIdArchive.h"
#include "TreeFileFactory.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITable.h"
#include "UIText.h"
#include "UIUnknown.h"
#include "UIWidget.h"
#include "Archive.h"
#include "Unicode.h"
#include "WaypointArchive.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace MissionTest
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    // MSB-first CRC-32 (poly 0x04C11DB7, init and final xor 0xffffffff) over the lower case bytes: an independent implementation of CrcLowerString::calculateCrc
    inline uint32_t refCrc(const char *s)
    {
        uint32_t crc = 0xffffffffu;
        for (; *s; ++s)
        {
            unsigned c = static_cast<unsigned char>(*s);
            if (c >= 'A' && c <= 'Z')
                c += 32;
            crc ^= c << 24;
            for (int i = 0; i < 8; ++i)
                crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : (crc << 1);
        }
        return ~crc;
    }

    // ---- in-memory string tables (the localization manager reads string/en/<table>.stf from a memory file factory) -------------------------------------------------------
    inline void installLocalization(const std::map<std::string, std::map<std::string, std::string> > &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (std::map<std::string, std::map<std::string, std::string> >::const_iterator t = tables.begin(); t != tables.end(); ++t)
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

    // ---- a synthetic planet crc string table (misc/planet_crc_string_table.iff) for Location::getSceneId / getCrcBySceneName ------------------------------------------------
    namespace iffw
    {
        inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void cstr(std::string &s, const std::string &v) { s += v; s.push_back(static_cast<char>(0)); }
        inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
        inline std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
    }

    inline std::string crcStringTableFile(std::vector<std::string> names)
    {
        std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b) { return CrcString::rawCrc(a.c_str()) < CrcString::rawCrc(b.c_str()); });
        std::string strings, offsets, crcs;
        for (size_t i = 0; i < names.size(); ++i)
        {
            iffw::le32(offsets, static_cast<uint32_t>(strings.size()));
            iffw::le32(crcs, CrcString::rawCrc(names[i].c_str()));
            iffw::cstr(strings, names[i]);
        }
        std::string data;
        iffw::le32(data, static_cast<uint32_t>(names.size()));
        return iffw::form("CSTB", iffw::form("0000", iffw::chunk("DATA", data) + iffw::chunk("CRCT", crcs) + iffw::chunk("STRT", offsets) + iffw::chunk("STNG", strings)));
    }

    struct MapProvider : IffProvider
    {
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    inline MapProvider &planetProvider()
    {
        static MapProvider p;
        return p;
    }

    // installs the planet table with the given planets (the Location class reloads it on the next use)
    inline void installPlanets(const std::vector<std::string> &names)
    {
        planetProvider().files["misc/planet_crc_string_table.iff"] = crcStringTableFile(names);
        IffSource::setProvider(&planetProvider());
        ObjectTemplateSupport::setFileOpener([](const std::string &name, std::vector<uint8_t> &out) { return planetProvider().read(name, out); });
        Location::resetPlanetTable();
    }

    // ---- the page loader ---------------------------------------------------------------------------------------------------------------------------------------------
    class TestLoader : public UILoader
    {
    public:
        TestLoader()
        {
            AddToken("Data", &m_data);
            AddToken("DataSource", &m_dataSource);
            AddToken("Button", &m_button);
            AddToken("ButtonStyle", &m_buttonStyle);
            AddToken("Text", &m_text);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Table", &m_table);
            AddToken("Image", &m_image);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIButtonStyle> m_buttonStyle;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<UIImage> m_image;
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

    // the browser page: the CodeData names of the constructor
    inline std::string browserDoc()
    {
        return "<Page Name='top' Size='800,600'><Page Name='browser' Size='800,600'>"
               "<Data Name='CodeData' table='table' buttonExit='bExit' buttonRefresh='bRefresh' buttonAccept='bAccept' buttonDelete='bDelete' buttonDetails='bDetails' tabs='tabs'/>"
               "<Table Name='table' Size='600,300'/><Button Name='bExit'/><Button Name='bRefresh'/><Button Name='bAccept'/><Button Name='bDelete'/><Button Name='bDetails'/>"
               "<DataSource Name='tabData'/><TabbedPane Name='tabs' DataSource='tabData' Size='600,20'/></Page></Page>";
    }

    // the details page: the CodeData names of the constructor (a text widget stands for the viewer: it is a UIWidget)
    inline std::string detailsDoc()
    {
        std::string pages;
        const char *const names[8] = { "compDestroy", "compDeliver", "compBounty", "compSurvey", "compEntertainer", "compCrafting", "compHunting", "compAssassin" };
        std::string codeData = "<Data Name='CodeData' buttonExit='bExit' buttonAccept='bAccept' buttonDelete='bAbort' buttonWaypoint='bWaypoint' textDescription='tDesc' labelTitle='tTitle' viewer='viewer'";
        for (int i = 0; i < 8; ++i)
        {
            codeData += std::string(" ") + names[i] + "='" + names[i] + "'";
            pages += std::string("<Page Name='") + names[i] + "' Size='200,100'/>";
        }
        return "<Page Name='top' Size='800,600'><Page Name='details' Size='800,600'>" + codeData + "/>" + pages +
               "<Button Name='bExit'/><Button Name='bAccept'/><Button Name='bAbort'/><Button Name='bWaypoint'/><Text Name='tDesc'/><Text Name='tTitle'/><Image Name='viewer'/></Page></Page>";
    }

    // the object factory binding of ClientMissionObject and no-op neighbours (the type icon of a mission needs the appearance system)
    inline void fakeSetMissionAppearance(ClientMissionObject &, const std::string &) {}
    inline void initMissionObjects()
    {
        ClientObjectExternals::resetHooks();
        ObjectSocialExternals::resetHooks();
        ObjectSocialExternals::hooks().setMissionAppearance = &fakeSetMissionAppearance;
        ObjectSocialInstall::installObjectSocial();
    }

    // ---- ClientMissionObjects from baseline bytes ---------------------------------------------------------------------------------------------------------------------
    inline void putStringId(Archive::ByteStream &s, const char *table, const char *text)
    {
        Archive::put(s, std::string(table));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, std::string(text));
    }

    inline void putLocation(Archive::ByteStream &s, float x, float y, float z, int64_t cell, uint32_t crc)
    {
        Archive::put(s, x);
        Archive::put(s, y);
        Archive::put(s, z);
        Archive::put(s, NetworkId(cell));
        Archive::put(s, crc);
    }

    struct MissionSpec
    {
        MissionSpec() : type("destroy"), creator(), reward(0), difficulty(1), startX(0), startY(0), startZ(0), startCrc(0), endX(0), endY(0), endZ(0), endCrc(0), targetName("Target"),
                        targetCrc(0), descriptionKey("m_d"), titleKey("m_t"), status(0) {}
        std::string type;
        std::string creator;
        int reward;
        int difficulty;
        float startX, startY, startZ;
        uint32_t startCrc;
        float endX, endY, endZ;
        uint32_t endCrc;
        std::string targetName;
        uint32_t targetCrc;
        std::string descriptionKey, titleKey;
        int status;
    };

    // the shared package of ClientMissionObject in registration order: difficulty, end location, creator, reward, start location, target crc, description, title
    // status, type, target name, waypoint
    inline ClientMissionObject *makeMission(const MissionSpec &spec, int64_t id)
    {
        ClientObjectTemplate plain("object/test/shared_unit.iff");
        IntangibleObject intangible(&plain);
        ClientMissionObjectTemplate *const mt = new ClientMissionObjectTemplate("object/mission/shared_mission_object.iff");
        ClientMissionObject *const mission = dynamic_cast<ClientMissionObject *>(mt->createObject());
        if (!mission)
            return nullptr;
        Archive::ByteStream base;
        const Archive::AutoDeltaByteStream *const basePkg = intangible.getPackage(ClientObject::PI_shared);
        Archive::ByteStream tmp;
        basePkg->pack(tmp);
        base.put(tmp.getBuffer() + 2, tmp.getSize() - 2);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(basePkg->getVariableCount() + 12));
        pkg.put(base.getBuffer(), base.getSize());
        Archive::put(pkg, static_cast<int32_t>(spec.difficulty));
        putLocation(pkg, spec.endX, spec.endY, spec.endZ, 0, spec.endCrc);
        Archive::put(pkg, W(spec.creator));
        Archive::put(pkg, static_cast<int32_t>(spec.reward));
        putLocation(pkg, spec.startX, spec.startY, spec.startZ, 0, spec.startCrc);
        Archive::put(pkg, spec.targetCrc);
        putStringId(pkg, "mission/m", spec.descriptionKey.c_str());
        putStringId(pkg, "mission/m", spec.titleKey.c_str());
        Archive::put(pkg, static_cast<int32_t>(spec.status));
        Archive::put(pkg, refCrc(spec.type.c_str()));
        Archive::put(pkg, spec.targetName);
        Archive::put(pkg, Waypoint());

        mission->setNetworkId(NetworkId(id));
        mission->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        mission->applyBaselines(ClientObject::PI_shared, ri);
        mission->endBaselines();
        return mission;
    }

    // a delta of the status variable (the 9th variable of the shared package): a change away from 0 makes the mission announce EnteredMissionBag
    inline void setMissionStatus(ClientMissionObject &mission, int status)
    {
        ClientObjectTemplate plain("object/test/shared_unit.iff");
        IntangibleObject intangible(&plain);
        const size_t base = intangible.getPackage(ClientObject::PI_shared)->getVariableCount();
        Archive::ByteStream d;
        Archive::put(d, static_cast<uint16_t>(1));
        Archive::put(d, static_cast<uint16_t>(base + 8));
        Archive::put(d, static_cast<int32_t>(status));
        Archive::ReadIterator dit = d.begin();
        mission.applyDeltas(ClientObject::PI_shared, dit);
    }

    // ---- the recording host ---------------------------------------------------------------------------------------------------------------------------------------------
    struct TestViewer : CuiMissionViewer
    {
        TestViewer() : pitch(0.25f), paused(false), object(nullptr), clearCount(0), forceTarget(false) {}
        std::vector<std::string> calls;
        float pitch;
        bool paused;
        Object *object;
        int clearCount;
        bool forceTarget;
        virtual void setCameraLodBias(float b) { calls.push_back("lod:" + std::to_string(b)); }
        virtual float getCameraPitch() { calls.push_back("getPitch"); return pitch; }
        virtual void setLocalTooltip(const UStr &t) { calls.push_back("tooltip:" + N(t)); }
        virtual void setAutoZoomOutOnly(bool b) { calls.push_back(std::string("autoZoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraZoomInWhileTurn(bool b) { calls.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        virtual void setAlterObjects(bool b) { calls.push_back(std::string("alterObjects:") + (b ? "1" : "0")); }
        virtual void setCameraLookAtCenter(bool b) { calls.push_back(std::string("lookAtCenter:") + (b ? "1" : "0")); }
        virtual void setDragYawOk(bool b) { calls.push_back(std::string("dragYawOk:") + (b ? "1" : "0")); }
        virtual void setPaused(bool b) { paused = b; calls.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setDragable(bool b) { calls.push_back(std::string("dragable:") + (b ? "1" : "0")); }
        virtual void setContextCapable(bool a, bool b) { calls.push_back(std::string("contextCapable:") + (a ? "1" : "0") + (b ? "1" : "0")); }
        virtual void setRotateSpeed(float s) { calls.push_back("rotate:" + std::to_string(s)); }
        virtual void setCameraForceTarget(bool b) { forceTarget = b; calls.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setCameraTransformToObject(bool b) { calls.push_back(std::string("transformToObject:") + (b ? "1" : "0")); }
        virtual void setCameraLodBiasOverride(bool b) { calls.push_back(std::string("lodOverride:") + (b ? "1" : "0")); }
        virtual void clearObjects() { ++clearCount; calls.push_back("clearObjects"); }
        virtual void setObject(Object *o) { object = o; calls.push_back(o ? "setObject" : "setObject:null"); }
        virtual void recomputeZoom() { calls.push_back("recomputeZoom"); }
    };

    struct SentMessage
    {
        int message;
        uint32_t flags;
        std::string payload;      // a short description of the payload
        uint8_t sequence;
        int64_t terminal;
        int64_t mission;
        uint8_t byteFlags;
    };

    // a box message for the listener: the type name is the CuiMessageBox one, the host decodes it from this table
    struct BoxEvent
    {
        BoxEvent() : box(nullptr), kind(CuiMissionHost::BoxMessage::K_none), button(0) {}
        void *box;
        CuiMissionHost::BoxMessage::Kind kind;
        int button;
    };

    struct TestHost : CuiMissionHost
    {
        TestHost() : controller(true), nextBox(reinterpret_cast<void *>(0x1000)), sceneId("tatooine"), playerValid(true), targetFlag(false), nextTargetCrc(0), waypointObject(nullptr), inDatapad(false), hasContainer(true)
        {
            player.x = 0.0f; player.y = 0.0f; player.z = 0.0f;
        }
        bool controller;
        std::vector<SentMessage> sent;
        std::vector<void *> created;                    // handles in creation order
        std::map<void *, std::string> boxKind;          // "wait" / "confirm"
        std::map<void *, std::string> boxText;
        std::vector<void *> closed;
        std::vector<std::pair<void *, MessageDispatch::Receiver *> > connected;
        std::vector<std::string> infoBoxes;
        std::map<const MessageDispatch::MessageBase *, BoxEvent> events;
        std::vector<std::string> waypointCalls;
        void *nextBox;
        std::string sceneId;
        Vector player;
        bool playerValid;
        TestViewer viewer;
        bool targetFlag;
        uint32_t nextTargetCrc;
        std::vector<uint32_t> targetRequests;
        std::vector<Object *> destroyedTargets;
        ClientWaypointObject *waypointObject;
        bool inDatapad;
        bool hasContainer;
        std::map<std::string, StringId> regions;       // "scene:x,z" -> region

        virtual bool hasPlayerController() { return controller; }
        virtual bool appendPlayerMessage(int message, MessageQueue::Data *data, uint32_t flags)
        {
            SentMessage m;
            m.message = message;
            m.flags = flags;
            m.sequence = 0;
            m.terminal = 0;
            m.mission = 0;
            m.byteFlags = 0;
            if (const MessageQueueMissionListRequest *r = dynamic_cast<const MessageQueueMissionListRequest *>(data))
            {
                m.payload = "list";
                m.sequence = r->getSequenceId();
                m.terminal = r->getTerminalId().getValue();
                m.byteFlags = r->getFlags();
            }
            else if (const MessageQueueMissionDetailsRequest *r2 = dynamic_cast<const MessageQueueMissionDetailsRequest *>(data))
            {
                m.payload = "details";
                m.sequence = r2->getSequenceId();
                m.terminal = r2->getTerminalId().getValue();
                m.mission = r2->getMissionId().getValue();
            }
            else if (const MessageQueueMissionGenericRequest *r3 = dynamic_cast<const MessageQueueMissionGenericRequest *>(data))
            {
                m.payload = "generic";
                m.sequence = r3->getSequenceId();
                m.terminal = r3->getTerminalId().getValue();
                m.mission = r3->getMissionId().getValue();
            }
            else if (const MessageQueueNetworkId *r4 = dynamic_cast<const MessageQueueNetworkId *>(data))
            {
                m.payload = "id";
                m.mission = r4->getId().getValue();
            }
            delete data;
            if (!controller)
                return false;
            sent.push_back(m);
            return true;
        }
        virtual bool getPlayerPosition(Vector &out)
        {
            if (!playerValid)
                return false;
            out = player;
            return true;
        }
        virtual std::string getSceneId() { return sceneId; }
        virtual StringId getRegionAtPoint(const std::string &scene, const Vector &c)
        {
            char key[96];
            std::snprintf(key, sizeof(key), "%s:%g,%g", scene.c_str(), static_cast<double>(c.x), static_cast<double>(c.z));
            std::map<std::string, StringId>::const_iterator f = regions.find(key);
            return f == regions.end() ? StringId() : f->second;
        }
        virtual BoxHandle createWaitBox(const UStr &text)
        {
            void *h = nextBox;
            nextBox = static_cast<char *>(nextBox) + 0x10;
            created.push_back(h);
            boxKind[h] = "wait";
            boxText[h] = N(text);
            return h;
        }
        virtual BoxHandle createConfirmBox(const UStr &text)
        {
            void *h = nextBox;
            nextBox = static_cast<char *>(nextBox) + 0x10;
            created.push_back(h);
            boxKind[h] = "confirm";
            boxText[h] = N(text);
            return h;
        }
        virtual void closeBox(BoxHandle box) { closed.push_back(box); }
        virtual void connectBox(BoxHandle box, MessageDispatch::Receiver &r) { connected.push_back(std::make_pair(box, &r)); }
        virtual void createInfoBox(const UStr &text) { infoBoxes.push_back(N(text)); }
        virtual bool decodeBoxMessage(const MessageDispatch::MessageBase &message, BoxMessage &out)
        {
            std::map<const MessageDispatch::MessageBase *, BoxEvent>::const_iterator f = events.find(&message);
            if (f == events.end())
                return false;
            out.box = f->second.box;
            out.kind = f->second.kind;
            out.buttonType = f->second.button;
            return true;
        }
        virtual CuiMissionViewer &getViewer(UIWidget &) { return viewer; }
        virtual Object *createTargetObject(uint32_t crc)
        {
            targetRequests.push_back(crc);
            if (!targetFlag)
                return nullptr;
            return new Object;
        }
        virtual void destroyTargetObject(Object *o) { destroyedTargets.push_back(o); delete o; }
        virtual ClientWaypointObject *findMissionWaypoint(const ClientMissionObject &) { return waypointObject; }
        virtual bool isMissionInPlayerDatapad(const ClientMissionObject &) { return inDatapad; }
        virtual bool missionHasContainer(const ClientMissionObject &) { return hasContainer; }
        virtual void setWaypointActive(ClientWaypointObject &, bool active) { waypointCalls.push_back(active ? "on" : "off"); }
    };
}

#endif
