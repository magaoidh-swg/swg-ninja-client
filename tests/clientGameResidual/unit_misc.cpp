// unit_misc.cpp -- PreloadedAssetManager, DroidProgramSizeManager and OverheadMap known-answer tests.
#include "ResidualTest.h"

#include "DataTableManager.h"
#include "DroidProgramSizeManager.h"
#include "IffSource.h"
#include "LocalMachineOptionManager.h"
#include "OverheadMap.h"
#include "PreloadedAssetManager.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
    // ---- an in-memory IFF writer + DTII table builder (the layout of datatables) -------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    std::string chunk(const char *tag, const std::string &payload)
    {
        std::string s(tag, 4);
        be32(s, static_cast<uint32_t>(payload.size()));
        return s + payload;
    }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    // columns with the types "s" and "i"; rows of text values
    std::string table(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
    {
        std::string colsP, typeP, rowsP;
        le32(colsP, static_cast<uint32_t>(cols.size()));
        for (size_t i = 0; i < cols.size(); ++i) { colsP += cols[i]; colsP += '\0'; }
        for (size_t i = 0; i < types.size(); ++i) { typeP += types[i]; typeP += '\0'; }
        le32(rowsP, static_cast<uint32_t>(rows.size()));
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < cols.size(); ++c)
            {
                if (types[c][0] == 's') { rowsP += rows[r][c]; rowsP += '\0'; }
                else le32(rowsP, static_cast<uint32_t>(std::atoi(rows[r][c].c_str())));
            }
        return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        bool exists(const std::string &p) const override { return files.count(p) != 0; }
        bool read(const std::string &p, std::vector<uint8_t> &out) const override
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    // ---- PreloadedAssetManager mock host ------------------------------------------------------------------------------------------------------
    struct PreloadHost : PreloadedAssetManager::Host
    {
        std::map<std::string, std::vector<std::string> > config;     // key -> values
        std::set<std::string> files;
        bool asyncEnabled;
        std::vector<std::string> log;                                  // ordered events
        std::vector<std::pair<PreloadedAssetManager::List, intptr_t> > released;
        intptr_t next;
        std::map<intptr_t, std::string> names;

        PreloadHost() : asyncEnabled(true), next(0x1000) {}
        bool getKeyString(const char *section, const char *key, int index, std::string &result) override
        {
            if (std::strcmp(section, "PreloadedAssets") != 0)
                return false;
            std::map<std::string, std::vector<std::string> >::const_iterator it = config.find(key);
            if (it == config.end() || index < 0 || index >= static_cast<int>(it->second.size()))
                return false;
            result = it->second[static_cast<size_t>(index)];
            return true;
        }
        bool treeFileExists(const std::string &path) override { log.push_back("exists " + path); return files.count(path) != 0; }
        bool isAsynchronousLoaderEnabled() override { return asyncEnabled; }
        void disableAsynchronousLoader() override { log.push_back("async off"); }
        void enableAsynchronousLoader() override { log.push_back("async on"); }
        void *fetch(PreloadedAssetManager::Kind kind, const std::string &name) override
        {
            log.push_back(std::string("fetch ") + PreloadedAssetManager::getKeyName(kind) + " " + name);
            if (name.find("missing") != std::string::npos)
                return nullptr;
            intptr_t const handle = next += 0x10;
            names[handle] = name;
            return reinterpret_cast<void *>(handle);
        }
        void preloadAssets(PreloadedAssetManager::Kind kind, void *asset, bool heavy) override
        {
            log.push_back(std::string("preload ") + PreloadedAssetManager::getKeyName(kind) + (heavy ? " heavy " : " light ") + names[reinterpret_cast<intptr_t>(asset)]);
        }
        void release(PreloadedAssetManager::List list, void *asset) override
        {
            released.push_back(std::make_pair(list, reinterpret_cast<intptr_t>(asset)));
        }
    };

    bool contains(const std::vector<std::string> &log, const std::string &entry)
    {
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i] == entry)
                return true;
        return false;
    }
    int indexOf(const std::vector<std::string> &log, const std::string &entry)
    {
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i] == entry)
                return static_cast<int>(i);
        return -1;
    }
}

void testPreloadedAssetManager()
{
    std::printf("-- PreloadedAssetManager\n");
    PreloadedAssetManager::resetForTest();

    // the key names and lists
    CHK(std::string(PreloadedAssetManager::getKeyName(PreloadedAssetManager::K_shaderTemplate)) == "shaderTemplate", "key shaderTemplate");
    CHK(std::string(PreloadedAssetManager::getKeyName(PreloadedAssetManager::K_soundTemplate)) == "soundTemplate", "key soundTemplate");
    CHK(PreloadedAssetManager::getList(PreloadedAssetManager::K_appearanceTemplateLight) == PreloadedAssetManager::L_appearanceTemplate, "light appearances share the list");
    CHK(PreloadedAssetManager::getList(PreloadedAssetManager::K_objectTemplateLight) == PreloadedAssetManager::L_objectTemplate, "light object templates share the list");
    CHK(PreloadedAssetManager::getList(PreloadedAssetManager::K_portalObject) == PreloadedAssetManager::L_object, "portal objects -> object list");

    PreloadHost host;
    host.config["shaderTemplate"].push_back("shader/default.sht");
    host.config["appearanceTemplate"].push_back("appearance/a_heavy.apt");
    host.config["appearanceTemplate"].push_back("appearance/gone.apt");           // not in the tree file
    host.config["appearanceTemplate"].push_back("appearance/missing_heavy.apt");  // in the tree file, fetch fails
    host.config["appearanceTemplate"].push_back("appearance/b_heavy.apt");        // still read after the two misses
    host.config["appearanceTemplateLight"].push_back("appearance/a_light.apt");
    host.config["objectTemplate"].push_back("object/o1.iff");
    host.config["objectTemplateLight"].push_back("object/o2_light.iff");
    host.config["skeletalAnimationTemplate"].push_back("sat/a.sat");
    host.config["clientEffectTemplate"].push_back("clienteffect/a.cef");
    host.config["portalObject"].push_back("appearance/pob/a.pob");
    host.config["animationStateHierarchyTemplate"].push_back("ash/a.ash");
    host.config["logicalAnimationTableTemplate"].push_back("lat/a.lat");
    host.config["meshGeneratorTemplate"].push_back("mgn/a.mgn");
    host.config["texture"].push_back("texture/t1.dds");
    host.config["texture"].push_back("texture/t2.dds");
    host.config["palette"].push_back("palette/p.pal");
    host.config["arrangementDescriptor"].push_back("arr/a.iff");
    host.config["slotDescriptor"].push_back("slot/a.iff");
    host.config["soundTemplate"].push_back("sound/a.snd");
    for (std::map<std::string, std::vector<std::string> >::const_iterator it = host.config.begin(); it != host.config.end(); ++it)
        for (size_t i = 0; i < it->second.size(); ++i)
            if (it->second[i].find("gone") == std::string::npos)
                host.files.insert(it->second[i]);

    PreloadedAssetManager::setHost(&host);
    CHK(!PreloadedAssetManager::isInstalled() && PreloadedAssetManager::getCount(PreloadedAssetManager::L_texture) == 0, "nothing before install");
    PreloadedAssetManager::install();
    CHK(PreloadedAssetManager::isInstalled(), "installed");

    // counts: 3 appearances (a_heavy, b_heavy, a_light), 2 object templates, ...
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_appearanceTemplate) == 3, "appearance list: two heavy + one light, misses skipped");
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_objectTemplate) == 2, "object template list: heavy + light");
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_shaderTemplate) == 1, "shader list");
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_texture) == 2, "two textures");
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_object) == 1, "one portal object");
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_soundTemplate) == 1, "one sound template");
    CHK(PreloadedAssetManager::get(PreloadedAssetManager::L_texture, 5) == nullptr, "out of range index");

    // the assets are stored in configuration order (b_heavy comes before a_light: the heavy loop runs first)
    {
        std::vector<std::string> order;
        for (int i = 0; i < PreloadedAssetManager::getCount(PreloadedAssetManager::L_appearanceTemplate); ++i)
            order.push_back(host.names[reinterpret_cast<intptr_t>(PreloadedAssetManager::get(PreloadedAssetManager::L_appearanceTemplate, i))]);
        CHK(order.size() == 3 && order[0] == "appearance/a_heavy.apt" && order[1] == "appearance/b_heavy.apt" && order[2] == "appearance/a_light.apt", "heavy appearances first, then the light ones");
    }

    // the existence test comes first; no fetch for a missing file; the failed fetch is still attempted
    CHK(contains(host.log, "exists appearance/gone.apt") && !contains(host.log, "fetch appearanceTemplate appearance/gone.apt"), "missing file: exists() false -> no fetch");
    CHK(contains(host.log, "fetch appearanceTemplate appearance/missing_heavy.apt"), "present file whose fetch fails is attempted");
    CHK(!contains(host.log, "preload appearanceTemplate heavy appearance/missing_heavy.apt"), "no preload without an asset");

    // preload calls: heavy appearance, light appearance, object template; none for the light object template
    CHK(contains(host.log, "preload appearanceTemplate heavy appearance/a_heavy.apt"), "heavy appearance preloaded (preloadAssets)");
    CHK(contains(host.log, "preload appearanceTemplateLight light appearance/a_light.apt"), "light appearance preloaded (preloadAssetsLight)");
    CHK(contains(host.log, "preload objectTemplate heavy object/o1.iff"), "object template preloaded");
    CHK(!contains(host.log, "preload objectTemplateLight heavy object/o2_light.iff") && !contains(host.log, "preload objectTemplateLight light object/o2_light.iff"), "light object template: no preload");

    // order of the loops and of the asynchronous loader switches
    CHK(host.log.size() > 2 && host.log.front() == "async off" && host.log.back() == "async on", "loader disabled first and re-enabled last");
    int previous = -1;
    bool ordered = true;
    for (int k = 0; k < PreloadedAssetManager::K_count; ++k)
    {
        std::string const prefix = std::string("fetch ") + PreloadedAssetManager::getKeyName(static_cast<PreloadedAssetManager::Kind>(k)) + " ";
        int first = -1;
        for (size_t i = 0; i < host.log.size() && first < 0; ++i)
            if (host.log[i].compare(0, prefix.size(), prefix) == 0)
                first = static_cast<int>(i);
        if (first < 0 || first < previous)
            ordered = false;
        previous = first;
    }
    CHK(ordered, "the sixteen loops run in the order of the original");

    // remove: releases in the documented order, every element once
    PreloadedAssetManager::remove();
    CHK(!PreloadedAssetManager::isInstalled(), "remove clears the installed flag");
    CHK(host.released.size() == 3 + 2 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 2 + 1 + 1 + 1 + 1, "every stored asset is released");
    {
        const PreloadedAssetManager::List expected[] = {
            PreloadedAssetManager::L_appearanceTemplate, PreloadedAssetManager::L_objectTemplate, PreloadedAssetManager::L_shaderTemplate,
            PreloadedAssetManager::L_logicalAnimationTableTemplate, PreloadedAssetManager::L_animationStateHierarchyTemplate,
            PreloadedAssetManager::L_skeletalAnimationTemplate, PreloadedAssetManager::L_clientEffectTemplate, PreloadedAssetManager::L_object,
            PreloadedAssetManager::L_meshGeneratorTemplate, PreloadedAssetManager::L_texture, PreloadedAssetManager::L_palette,
            PreloadedAssetManager::L_arrangementDescriptor, PreloadedAssetManager::L_slotDescriptor, PreloadedAssetManager::L_soundTemplate };
        std::vector<PreloadedAssetManager::List> seen;
        for (size_t i = 0; i < host.released.size(); ++i)
            if (seen.empty() || seen.back() != host.released[i].first)
                seen.push_back(host.released[i].first);
        bool same = seen.size() == sizeof(expected) / sizeof(expected[0]);
        for (size_t i = 0; same && i < seen.size(); ++i)
            same = seen[i] == expected[i];
        CHK(same, "release order: appearance, object, shader, LAT, ASH, SAT, effect, objects, MGN, texture, palette, arrangement, slot, sound");
    }
    CHK(PreloadedAssetManager::getCount(PreloadedAssetManager::L_texture) == 0, "lists are gone after remove");

    // a loader that was disabled before stays disabled
    {
        PreloadedAssetManager::resetForTest();
        PreloadHost quiet;
        quiet.asyncEnabled = false;
        quiet.config["texture"].push_back("texture/t.dds");
        quiet.files.insert("texture/t.dds");
        PreloadedAssetManager::setHost(&quiet);
        PreloadedAssetManager::install();
        CHK(contains(quiet.log, "async off") && !contains(quiet.log, "async on"), "no re-enable when the loader was disabled");
        CHK(indexOf(quiet.log, "async off") < indexOf(quiet.log, "exists texture/t.dds"), "disabled before the first existence test");
        PreloadedAssetManager::remove();
    }
    PreloadedAssetManager::resetForTest();
}

// ======================================================================================================================================================

void testDroidProgramSizeManager()
{
    std::printf("-- DroidProgramSizeManager\n");
    DataTableManager::install(true);
    MapProvider provider;
    {
        std::vector<std::string> cols;
        cols.push_back("program_name");
        cols.push_back("program_size");
        std::vector<std::string> types;
        types.push_back("s");
        types.push_back("i");
        std::vector<std::vector<std::string> > rows;
        const char *data[][2] = { { "droid_attack", "40" }, { "droid_defend", "25" }, { "droid_repair", "80" }, { "droid_attack", "45" } };
        for (int i = 0; i < 4; ++i)
        {
            std::vector<std::string> row;
            row.push_back(data[i][0]);
            row.push_back(data[i][1]);
            rows.push_back(row);
        }
        provider.files["datatables/space_command/droid_program_size.iff"] = table(cols, types, rows);

        std::vector<std::string> cols2;
        cols2.push_back("object_template");
        std::vector<std::string> types2;
        types2.push_back("s");
        std::vector<std::vector<std::string> > rows2;
        const char *names[] = { "object/tangible/droid/shared_r2.iff", "object/tangible/droid/shared_r3.iff", "object/tangible/droid/shared_r2.iff" };
        for (int i = 0; i < 3; ++i)
            rows2.push_back(std::vector<std::string>(1, names[i]));
        provider.files["datatables/space_command/programmable_droids.iff"] = table(cols2, types2, rows2);
    }
    IffSource::setProvider(&provider);

    CHK(DroidProgramSizeManager::getDroidProgramSize("droid_attack") == 0, "unknown before install");
    CHK(std::string(DroidProgramSizeManager::getProgramSizeFileName()) == "datatables/space_command/droid_program_size.iff", "size file name");
    CHK(std::string(DroidProgramSizeManager::getProgrammableDroidsFileName()) == "datatables/space_command/programmable_droids.iff", "programmable droids file name");

    DroidProgramSizeManager::install();
    CHK(DroidProgramSizeManager::isInstalled(), "installed");
    CHK(DroidProgramSizeManager::getNumberOfPrograms() == 3, "three distinct programs");
    CHK(DroidProgramSizeManager::getDroidProgramSize("droid_attack") == 45, "a repeated program name keeps the last row");
    CHK(DroidProgramSizeManager::getDroidProgramSize("droid_defend") == 25 && DroidProgramSizeManager::getDroidProgramSize("droid_repair") == 80, "sizes");
    CHK(DroidProgramSizeManager::getDroidProgramSize("nothing") == 0 && DroidProgramSizeManager::getDroidProgramSize("") == 0, "unknown program -> 0");
    CHK(DroidProgramSizeManager::getNumberOfProgrammableDroids() == 2, "two distinct droids");
    CHK(DroidProgramSizeManager::isDroidProgrammable("object/tangible/droid/shared_r2.iff"), "r2 is programmable");
    CHK(!DroidProgramSizeManager::isDroidProgrammable("object/tangible/droid/shared_r4.iff"), "r4 is not");
    CHK(!DataTableManager::isOpen("datatables/space_command/droid_program_size.iff") && !DataTableManager::isOpen("datatables/space_command/programmable_droids.iff"), "both tables are closed again");

    DroidProgramSizeManager::remove();
    CHK(!DroidProgramSizeManager::isInstalled() && DroidProgramSizeManager::getNumberOfPrograms() == 0 && DroidProgramSizeManager::getNumberOfProgrammableDroids() == 0, "remove empties the containers");
    CHK(DroidProgramSizeManager::getDroidProgramSize("droid_attack") == 0, "size 0 after remove");

    // a missing table leaves the container empty (and clears what was there)
    provider.files.erase("datatables/space_command/droid_program_size.iff");
    DroidProgramSizeManager::install();
    CHK(DroidProgramSizeManager::getNumberOfPrograms() == 0 && DroidProgramSizeManager::getNumberOfProgrammableDroids() == 2, "missing size table -> no programs, droids still loaded");
    DroidProgramSizeManager::remove();

    IffSource::setProvider(nullptr);
    DataTableManager::remove();
}

// ======================================================================================================================================================

namespace
{
    struct MapHost : OverheadMap::Host
    {
        int camerasCreated, camerasDestroyed, requests, refreshes;
        std::vector<OverheadMap::ZoomSound> sounds;
        MapHost() : camerasCreated(0), camerasDestroyed(0), requests(0), refreshes(0) {}
        void *createRadarCamera() override { ++camerasCreated; return reinterpret_cast<void *>(0x5000); }
        void destroyRadarCamera(void *) override { ++camerasDestroyed; }
        void requestEntries() override { ++requests; }
        void playZoomSound(OverheadMap::ZoomSound s) override { sounds.push_back(s); }
        void refreshLocationList(OverheadMap &) override { ++refreshes; }
    };
}

void testOverheadMap()
{
    std::printf("-- OverheadMap\n");
    LocalMachineOptionManager::install();
    MapHost host;
    OverheadMap::setHost(&host);

    {
        OverheadMap map;
        CHK(host.camerasCreated == 1 && map.getRadarCamera() == reinterpret_cast<void *>(0x5000), "radar camera created");
        CHK(!map.getRenderMap() && map.getRadarZoomSetting() == 5 && map.getNormalizedRadarZoom() == 0.75f && map.getRadarZoom() == 581.25f, "initial state (0x44115000 = 581.25)");
        CHK(map.getTimerMaximum() == 15.0f && map.getTimer() == 0.0f, "15 second timer");
        CHK(map.getLastPlayerPosition_w().x == 0.0f && map.getLastPlayerPosition_w().y == 0.0f && map.getLastPlayerPosition_w().z == 0.0f, "last player position");

        // the two marker triangles
        const IndexedTriangleList *creature = map.getCreatureIndexedTriangleList();
        CHK(creature && creature->getVertices().size() == 3 && creature->getIndices().size() == 3, "creature triangle");
        CHK(creature->getVertices()[0].z == 1.0f && creature->getVertices()[1].x == 0.5f && creature->getVertices()[1].z == -1.0f && creature->getVertices()[2].x == -0.5f, "creature vertices");
        const IndexedTriangleList *waypoint = map.getWaypointIndexedTriangleList();
        CHK(waypoint && waypoint->getVertices().size() == 3 && waypoint->getVertices()[0].z == 2.0f && waypoint->getVertices()[1].x == 2.0f && waypoint->getVertices()[2].x == -2.0f && waypoint->getVertices()[2].z == -2.0f, "waypoint vertices");
        CHK(waypoint->getIndices()[0] == 0 && waypoint->getIndices()[1] == 1 && waypoint->getIndices()[2] == 2, "waypoint indices");
        CHK(OverheadMap::getAllowRotate() == false, "allowRotate defaults to false");

        // zoom does nothing while the map is hidden
        map.zoom(true);
        CHK(map.getRadarZoomSetting() == 5 && host.sounds.empty(), "zoom is ignored while hidden");

        // toggle: the entries are requested when the map is shown, not when it is hidden
        map.toggle();
        CHK(map.getRenderMap() && host.requests == 1, "shown -> requestEntries");
        map.toggle();
        CHK(!map.getRenderMap() && host.requests == 1, "hidden -> no request");
        map.toggle();
        CHK(host.requests == 2, "shown again -> request");

        // zoom in: setting 4, 3, ... 0, then stays
        host.sounds.clear();
        map.zoom(true);
        CHK(map.getRadarZoomSetting() == 4 && host.sounds.size() == 1 && host.sounds[0] == OverheadMap::ZS_zoomIn, "zoom in plays the in sound");
        CHK(map.getNormalizedRadarZoom() == static_cast<float>(4.0 * static_cast<double>(0.1f)) && map.getRadarZoom() == static_cast<float>(725.0 * (4.0 * static_cast<double>(0.1f)) + 25.0), "zoom values for setting 4");
        for (int i = 0; i < 6; ++i)
            map.zoom(true);
        CHK(map.getRadarZoomSetting() == 0 && map.getNormalizedRadarZoom() == 0.0f && map.getRadarZoom() == 25.0f, "setting 0 -> radarZoom 25");
        CHK(host.sounds.size() == 5, "no sound when the setting does not change");
        // zoom out up to 10
        host.sounds.clear();
        for (int i = 0; i < 12; ++i)
            map.zoom(false);
        CHK(map.getRadarZoomSetting() == 10 && map.getNormalizedRadarZoom() == static_cast<float>(10.0 * static_cast<double>(0.1f)), "setting 10");
        CHK(map.getNormalizedRadarZoom() == 1.0f || map.getNormalizedRadarZoom() == 1.00000001490116f, "10 * 0.1f is 1.0f at float precision");
        CHK(map.getRadarZoom() > 749.99f && map.getRadarZoom() < 750.01f, "radarZoom ~ 750");
        CHK(host.sounds.size() == 10 && host.sounds[0] == OverheadMap::ZS_zoomOut, "ten zoom-out sounds");

        // update: the location list is refreshed every 15 seconds
        map.update(7.5f);
        CHK(host.refreshes == 0 && map.getTimer() == 7.5f, "7.5 s");
        map.update(7.0f);
        CHK(host.refreshes == 0 && map.getTimer() == 14.5f, "14.5 s");
        map.update(0.5f);
        CHK(host.refreshes == 1 && map.getTimer() == 0.0f, "15 s -> refresh, timer reset");
        map.update(40.0f);
        CHK(host.refreshes == 2 && map.getTimer() == 0.0f, "a long frame refreshes once");

        // client path
        OverheadMap::PointList path;
        path.push_back(Vector(1.0f, 2.0f, 3.0f));
        path.push_back(Vector(4.0f, 5.0f, 6.0f));
        map.setClientPath(path);
        CHK(map.getClientPath().size() == 2 && map.getClientPath()[1].z == 6.0f, "client path copied");
        map.setClientPath(map.getClientPath());
        CHK(map.getClientPath().size() == 2, "self assignment keeps the path");
        map.clearClientPath();
        CHK(map.getClientPath().empty(), "client path cleared");

        // label placement
        {
            Vector a(100.0f, 200.0f, 0.0f);
            map.avoidScreenOverlap(a);
            CHK(a.y == 200.0f && map.getScreenOverlapLocations().size() == 1, "first label stays");
            Vector b(110.0f, 197.0f, 7.0f);              // |dx| = 10 < 25 and |(197 - 200) + 3| = 0 < 5: pushed down by 10 -> |207 - 200 + 3| = 10
            map.avoidScreenOverlap(b);
            CHK(b.y == 207.0f && b.x == 110.0f && b.z == 7.0f && map.getScreenOverlapLocations().size() == 2, "overlapping label moves 10 down");
            Vector c(105.0f, 205.0f, 0.0f);             // overlaps b (|205 - 207 + 3| = 1) -> 215 ; then a: |215 - 200 + 3| = 18 ok ; b: |215 - 207 + 3| = 11 ok
            map.avoidScreenOverlap(c);
            CHK(c.y == 215.0f, "cascade: 205 -> 215");
            Vector d(160.0f, 200.0f, 0.0f);             // |dx| to a = 60 >= 25: stays
            map.avoidScreenOverlap(d);
            CHK(d.y == 200.0f && map.getScreenOverlapLocations().size() == 4, "far label stays");
            Vector e(100.0f, 196.99f, 0.0f);            // dy = (196.99 - 200) + 3 = -0.01 -> overlaps a
            map.avoidScreenOverlap(e);
            CHK(e.y > 206.0f, "just inside the window overlaps");
            Vector f(100.0f, 192.0f, 0.0f);             // dy = -5 -> not < 5: stays
            map.avoidScreenOverlap(f);
            CHK(f.y == 192.0f, "dy of exactly -5 does not overlap");
        }

        OverheadMap::setAllowRotate(true);
        CHK(OverheadMap::getAllowRotate(), "allowRotate switch");
        OverheadMap::setAllowRotate(false);
    }
    CHK(host.camerasDestroyed == 1, "destructor destroys the camera");

    OverheadMap::setHost(nullptr);
    LocalMachineOptionManager::remove();
}
