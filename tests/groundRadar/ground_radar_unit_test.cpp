// ground_radar_unit_test -- behaviour of CuiWidgetGroundRadar, SwgCuiGroundRadar, SwgCuiGroundRadar::BlipPane and ::WaypointPane.
// Every expected value is derived by hand from the behaviour of the original; the x87 expressions are exact
// for the inputs chosen here (powers of two, integers).
#include "TestHarness.h"
#include "../ui/RecordingCanvas.h"
#include "CuiCoreTestSupport.h"
#include "GroundRadarTestSupport.h"

#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiWidgetGroundRadar.h"
#include "CuiWidgetGroundRadarHost.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SwgCuiGroundRadar.h"
#include "SwgCuiGroundRadarBlipPane.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiGroundRadarWaypointPane.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIImage.h"
#include "UIMessage.h"
#include "UIText.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace GroundRadarTest;

namespace
{
    bool near(double a, double b, double eps = 1e-5) { return std::fabs(a - b) <= eps; }

    struct RecordingCanvasHolder
    {
        RecordingCanvasHolder() : canvas(UISize(256, 256)) {}
        RecordingCanvas canvas;
    };

    // ---- the widget ----------------------------------------------------------------------------------------------------------------------------------
    struct WidgetLog
    {
        int generateCalls = 0;
        float lastRadius = 0.0f;
        int lastSize = 0;
        bool lastRadar = false;
        bool lastDrawCells = false;
        float lastColor[4] = { 0, 0, 0, 0 };
        float originX = -100.0f, originZ = -100.0f;
        int flushes = 0;
        int draws = 0;
        CuiWidgetGroundRadarHost::RadarQuad quad;
    };
    WidgetLog g_log;

    void installWidgetHooks()
    {
        CuiWidgetGroundRadarHost::reset();
        g_log = WidgetLog();
        CuiWidgetGroundRadarHost::Services &s = CuiWidgetGroundRadarHost::services();
        s.generateRadarMap = [](ClientProceduralTerrainAppearance &, const Vector &center, float radius, int size, CuiWidgetGroundRadarHost::RadarMapResult &result, bool radar,
                                const float color[4], bool drawCells) {
            ++g_log.generateCalls;
            g_log.lastRadius = radius;
            g_log.lastSize = size;
            g_log.lastRadar = radar;
            g_log.lastDrawCells = drawCells;
            for (int i = 0; i < 4; ++i)
                g_log.lastColor[i] = color[i];
            result.shader = new TestShader;
            result.x = center.x - radius;
            result.y = center.y;
            result.z = center.z - radius;
        };
        s.flushRenderQueue = [] { ++g_log.flushes; };
        s.drawRadarQuad = [](Shader &, const CuiWidgetGroundRadarHost::RadarQuad &q) { ++g_log.draws; g_log.quad = q; };
    }

    ClientProceduralTerrainAppearance *fakeAppearance()
    {
        static char storage[16];
        return reinterpret_cast<ClientProceduralTerrainAppearance *>(storage);        // never dereferenced: the generateRadarMap hook intercepts
    }

    CuiWidgetGroundRadar *makeWidget(int w, int h)
    {
        CuiWidgetGroundRadar *widget = new CuiWidgetGroundRadar;
        widget->Attach(nullptr);
        widget->SetSize(UISize(w, h));
        return widget;
    }

    void testWidgetBasics()
    {
        std::printf("-- CuiWidgetGroundRadar: construction, type, compass letters\n");
        CuiWidgetGroundRadar *w = makeWidget(128, 128);
        CHECK_STR(w->GetTypeName(), "CuiWidgetGroundRadar");
        CHECK(N(w->getCompassText(CuiWidgetGroundRadar::CP_N)) == "N");    // the constructor stores 0x4e 0x45 0x53 0x57
        CHECK(N(w->getCompassText(CuiWidgetGroundRadar::CP_E)) == "E");
        CHECK(N(w->getCompassText(CuiWidgetGroundRadar::CP_S)) == "S");
        CHECK(N(w->getCompassText(CuiWidgetGroundRadar::CP_W)) == "W");
        CHECK(w->getClipToCircle());                                       // +0x144 = 1
        CHECK(w->getRadarRange() == 0.0f);
        CHECK(w->getPixelsToWorldRatio() == 0.0);                          // range 0 gives 0
        CHECK(w->GetStyle() == nullptr);
        UIBaseObject *clone = w->Clone();                                  // a bare new
        CHECK(clone && dynamic_cast<CuiWidgetGroundRadar *>(clone) != nullptr && clone != w);
        if (clone)
        {
            clone->Attach(nullptr);
            clone->Detach(nullptr);
        }
        UIBaseObject::UIPropertyNameVector names;
        w->GetPropertyNames(names, false);                                 // TextStyle first
        CHECK(std::find(names.begin(), names.end(), CuiWidgetGroundRadar::PropertyName::TextStyle) != names.end());
        w->setClipToCircle(false);
        CHECK(!w->getClipToCircle());
        w->Detach(nullptr);
    }

    void testWidgetAngle()
    {
        std::printf("-- CuiWidgetGroundRadar::setAngle\n");
        CuiWidgetGroundRadar *w = makeWidget(128, 128);
        w->setAngle(0.0f, true);
        // radius = min(128 / 2, 128 / 2) = 64, c = cos(-0) = 1, s = sin(-0) = -0 -> rs = 0, rc = 64
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_N).x == 0 && w->getCompassPoint(CuiWidgetGroundRadar::CP_N).y == -64);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_E).x == 64 && w->getCompassPoint(CuiWidgetGroundRadar::CP_E).y == 0);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_S).x == 0 && w->getCompassPoint(CuiWidgetGroundRadar::CP_S).y == 64);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_W).x == -64 && w->getCompassPoint(CuiWidgetGroundRadar::CP_W).y == 0);
        // quad: x = (-m c) - (-m s) = -64, y = (-m s) + (-m c) = -64
        CHECK(w->getQuadPoint(0).x == -64.0f && w->getQuadPoint(0).y == -64.0f);
        CHECK(w->getQuadPoint(1).x == 64.0f && w->getQuadPoint(1).y == -64.0f);
        CHECK(w->getQuadPoint(2).x == 64.0f && w->getQuadPoint(2).y == 64.0f);
        CHECK(w->getQuadPoint(3).x == -64.0f && w->getQuadPoint(3).y == 64.0f);

        // a quarter turn: cos(-pi/2) ~ 0 (truncates to 0), sin(-pi/2) = -1 -> rs = -64, rc = 0
        const float quarter = 1.57079637f;
        w->setAngle(quarter, false);
        CHECK(w->getAngle() == quarter);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_N).x == -64 && w->getCompassPoint(CuiWidgetGroundRadar::CP_N).y == 0);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_E).x == 0 && w->getCompassPoint(CuiWidgetGroundRadar::CP_E).y == -64);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_S).x == 64 && w->getCompassPoint(CuiWidgetGroundRadar::CP_S).y == 0);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_W).x == 0 && w->getCompassPoint(CuiWidgetGroundRadar::CP_W).y == 64);
        CHECK(near(w->getQuadPoint(0).x, -64.0, 1e-4) && near(w->getQuadPoint(0).y, 64.0, 1e-4));       // x = (-m c) - (-m s) = ~0 - 64, y = (-m s) + (-m c) = 64 + ~0
        // the same angle again without force changes nothing
        w->setAngle(quarter, false);
        CHECK(w->getAngle() == quarter);

        // a non-square widget uses the smaller half
        w->SetSize(UISize(200, 100));
        w->setAngle(0.0f, true);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_N).y == -50);
        CHECK(w->getCompassPoint(CuiWidgetGroundRadar::CP_E).x == 50);
        w->Detach(nullptr);
    }

    void testWidgetShader()
    {
        std::printf("-- CuiWidgetGroundRadar::updateRadarShader / RadarShaderInfo\n");
        installWidgetHooks();
        CuiWidgetGroundRadar *w = makeWidget(128, 128);
        w->SetEnabled(true);
        const int shadersBefore = TestShader::alive();

        // the first request: always a new texture; range 64 -> requested radius 64 * 1.1 = 70.4f, world size twice that
        bool changed = w->updateRadarShader(Vector(1000.0f, 5.0f, 2000.0f), 64.0f, fakeAppearance(), false);
        CHECK(changed);
        CHECK(g_log.generateCalls == 1);
        CHECK(g_log.lastRadius == static_cast<float>(64.0 * 1.1));
        CHECK(g_log.lastSize == 0x80);                                   // the constructor stores 0x80
        CHECK(g_log.lastRadar && g_log.lastDrawCells);                   // clip to circle on, drawTerrain true
        CHECK(N(w->getRadarShaderInfo().m_rangeString) == "64 m");       // "%2.0f m"
        CHECK(w->getRadarRange() == 64.0f);
        CHECK(w->getRadarShaderInfo().m_worldSize == g_log.lastRadius + g_log.lastRadius);
        CHECK(w->getRadarShaderInfo().m_origin.x == 1000.0f - g_log.lastRadius);
        CHECK(w->getPixelsToWorldRatio() == 1.0);                        // 128 / (2 * 64)
        CHECK(TestShader::alive() == shadersBefore + 1);
        // the clear colour is the palette entry "back2" or magenta when the palette has none: either way four values in 0 .. 1
        for (int i = 0; i < 4; ++i)
            CHECK(g_log.lastColor[i] >= 0.0f && g_log.lastColor[i] <= 1.0f);

        // the UVs: the square [center - range, center + range] in the texture: (cx - ox - r) / size ...
        const CuiWidgetGroundRadar::RadarShaderInfo &info = w->getRadarShaderInfo();
        const double inv = 1.0 / info.m_worldSize;
        CHECK(near(info.m_quadUVs[0].x, (1000.0 - info.m_origin.x - 64.0) * inv, 1e-4));
        CHECK(near(info.m_quadUVs[0].y, (2000.0 - info.m_origin.z + 64.0) * inv, 1e-4));       // the texture is flipped vertically
        CHECK(near(info.m_quadUVs[2].x, (1000.0 - info.m_origin.x + 64.0) * inv, 1e-4));
        CHECK(near(info.m_quadUVs[2].y, (2000.0 - info.m_origin.z - 64.0) * inv, 1e-4));
        CHECK(info.m_quadUVs[0].x == info.m_quadUVs[3].x && info.m_quadUVs[1].x == info.m_quadUVs[2].x);
        CHECK(info.m_quadUVs[0].y == info.m_quadUVs[1].y && info.m_quadUVs[2].y == info.m_quadUVs[3].y);

        // the same request again: no new texture, nothing generated
        CHECK(!w->updateRadarShader(Vector(1000.0f, 5.0f, 2000.0f), 64.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == 1);
        // a small move inside the valid square: the center follows and the UVs shift, still no texture
        const float u0 = info.m_quadUVs[0].x;
        CHECK(!w->updateRadarShader(Vector(1004.0f, 5.0f, 2000.0f), 64.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == 1);
        CHECK(w->getRadarWorldCenter().x == 1004.0f);
        CHECK(info.m_quadUVs[0].x > u0);
        // a move beyond the margin of 6.4 m (70.4 - 64): a new texture
        CHECK(w->updateRadarShader(Vector(1010.0f, 5.0f, 2000.0f), 64.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == 2);
        CHECK(TestShader::alive() == shadersBefore + 1);                 // the previous shader was released
        // force always regenerates; a new range always does
        CHECK(w->updateRadarShader(Vector(1010.0f, 5.0f, 2000.0f), 64.0f, fakeAppearance(), true));
        CHECK(g_log.generateCalls == 3);
        CHECK(w->updateRadarShader(Vector(1010.0f, 5.0f, 2000.0f), 128.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == 4);
        CHECK(N(w->getRadarShaderInfo().m_rangeString) == "128 m");
        CHECK(w->getPixelsToWorldRatio() == 0.5);

        // Render: flushes the queue, then draws one quad around the world center of the widget with the UVs and the mask UVs
        w->SetLocation(UIPoint(10, 20));
        w->setAngle(0.0f, true);
        RecordingCanvasHolder holder;
        w->Render(holder.canvas);
        CHECK(g_log.flushes >= 1 && g_log.draws == 1);
        // world center of the widget = (10 + 64, 20 + 64) when the parent is at the origin
        const UIPoint world = w->GetWorldLocation();
        CHECK(near(g_log.quad.x[0], world.x + 64 - 64.0) && near(g_log.quad.y[0], world.y + 64 - 64.0));
        CHECK(near(g_log.quad.x[2], world.x + 64 + 64.0) && near(g_log.quad.y[2], world.y + 64 + 64.0));
        CHECK(g_log.quad.u1[0] == 0.0f && g_log.quad.v1[0] == 0.0f && g_log.quad.u1[2] == 1.0f && g_log.quad.v1[2] == 1.0f);
        CHECK(g_log.quad.u0[0] == w->getRadarShaderInfo().m_quadUVs[0].x && g_log.quad.v0[2] == w->getRadarShaderInfo().m_quadUVs[2].y);
        CHECK(g_log.quad.color == 0xffffffffu);

        // a disabled radar clears the texture once (drawTerrain false), then only follows the center
        w->SetEnabled(false);
        const int calls = g_log.generateCalls;
        CHECK(w->updateRadarShader(Vector(0.0f, 0.0f, 0.0f), 64.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == calls + 1 && !g_log.lastDrawCells);
        CHECK(w->isShaderCleared());
        CHECK(!w->updateRadarShader(Vector(300.0f, 0.0f, 400.0f), 64.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == calls + 1);
        CHECK(w->getRadarWorldCenter().x == 300.0f && w->getRadarWorldCenter().z == 400.0f);
        CHECK(w->getRadarShaderInfo().m_origin.x == 300.0f - 64.0f && w->getRadarShaderInfo().m_origin.z == 400.0f - 64.0f);
        // enabled again without force: the cleared texture still covers [236, 376.8] x [336, 476.8] around the same center, so the widget keeps it (only
        // SwgCuiGroundRadar::updateRadar forces a new texture when the widget becomes enabled)
        w->SetEnabled(true);
        CHECK(!w->updateRadarShader(Vector(300.0f, 0.0f, 400.0f), 64.0f, fakeAppearance(), false));
        CHECK(g_log.generateCalls == calls + 1);
        CHECK(!w->isShaderCleared());
        // forced: drawn again with the terrain
        CHECK(w->updateRadarShader(Vector(300.0f, 0.0f, 400.0f), 64.0f, fakeAppearance(), true));
        CHECK(g_log.generateCalls == calls + 2 && g_log.lastDrawCells);

        // the requested radius is range * 1.1f: `fmul dword ptr` (0x3f8ccccd), a float operand.  For range 3 the exact product 3 * 1.10000002f
        // rounds to 3.30000019f; the double 1.1 would give 3.29999995f
        CHECK(w->updateRadarShader(Vector(300.0f, 0.0f, 400.0f), 3.0f, fakeAppearance(), false));
        CHECK(g_log.lastRadius == 3.30000019f);
        CHECK(w->getRadarShaderInfo().m_worldSize == 6.60000038f);
        CHECK(N(w->getRadarShaderInfo().m_rangeString) == " 3 m");                // "%2.0f m": padded to two characters
        // the 2005 CRT rounds the "%2.0f" tie half up (the UCRT would print "2" / "2160")
        CHECK(w->updateRadarShader(Vector(300.0f, 0.0f, 400.0f), 2.5f, fakeAppearance(), false));
        CHECK(N(w->getRadarShaderInfo().m_rangeString) == " 3 m");
        CHECK(w->updateRadarShader(Vector(300.0f, 0.0f, 400.0f), 2160.5f, fakeAppearance(), false));
        CHECK(N(w->getRadarShaderInfo().m_rangeString) == "2161 m");

        w->Detach(nullptr);
        CHECK(TestShader::alive() == shadersBefore);                     // the destructor of RadarShaderInfo releases the shader
        CuiWidgetGroundRadarHost::reset();
    }

    // ---- the loader tag ------------------------------------------------------------------------------------------------------------------------------
    void testWidgetLoader()
    {
        std::printf("-- CuiWidgetGroundRadar: the UIStandardLoader tag\n");
        UIPage *page = loadPage("<Page Name='top' Size='300,300'><CuiWidgetGroundRadar Name='r' Size='100,100' Location='5,6'/></Page>", "top");
        CHECK(page != nullptr);
        if (!page)
            return;
        UIBaseObject *o = page->GetChild("r");
        CHECK(o && dynamic_cast<CuiWidgetGroundRadar *>(o) != nullptr);
        if (o)
        {
            CHECK(static_cast<UIWidget *>(o)->GetSize().x == 100);
            CHECK(static_cast<UIWidget *>(o)->GetLocation().y == 6);
        }
    }

    // ---- the mediator -------------------------------------------------------------------------------------------------------------------------------
    const char *const kRadarDoc =
        "<Page Name='top' Size='300,300'>"
        " <Page Name='radar' Size='200,200' Visible='true'>"
        "  <Data Name='CodeData' RadarWidget='square.rw' RadarCompass='square.compass' RadarCompassTop='square.compassTop' RangeIndicator='range' RegionIndicator='region'"
        "        ZoomTop='zt' ZoomBottom='zb' textLat='lat' textHeight='hgt' textLong='lon' square='square' conMode='con' iconImage='square.icon' arrow='square.blips.arrow'"
        "        arrowWaypoint='square.blips.arrowWaypoint' arrowBracket='square.blips.arrowBracket' arrowGroup='square.blips.arrowGroup' blipDefault='square.blips.blip'"
        "        blipCorpse='square.blips.blipCorpse' blipWaypoint='square.blips.blipWaypoint' blipStructure='square.blips.blipStructure'"
        "        blipBracket='square.blips.blipBracket' blipGroup='square.blips.blipGroup' blipRing='square.blips.blipRing'/>"
        "  <Page Name='square' Size='128,128' Location='0,0'>"
        "   <CuiWidgetGroundRadar Name='rw' Size='128,128'/>"
        "   <Image Name='compass' Size='128,128'/>"
        "   <Image Name='compassTop' Size='128,128'/>"
        "   <Image Name='icon' Size='16,16'/>"
        "   <Page Name='blips' Size='128,128'>"
        "    <Image Name='arrow'/><Image Name='arrowWaypoint'/><Image Name='arrowBracket'/><Image Name='arrowGroup'/>"
        "    <Image Name='blip'/><Image Name='blipCorpse'/><Image Name='blipWaypoint'/><Image Name='blipStructure'/><Image Name='blipBracket'/><Image Name='blipGroup'/><Image Name='blipRing'/>"
        "   </Page>"
        "  </Page>"
        "  <Text Name='range'/><Text Name='region'/><Text Name='lat'/><Text Name='hgt'/><Text Name='lon'/>"
        "  <Button Name='zt'/><Button Name='zb'/><Checkbox Name='con'/>"
        " </Page>"
        "</Page>";

    struct MediatorLog
    {
        std::vector<std::string> sounds;
        std::vector<std::string> actions;
        std::vector<std::pair<std::string, int> > savedInts;
        std::vector<std::pair<std::string, bool> > savedBools;
        std::vector<std::string> removed;
        int loadedRange = -1;
        bool haveRange = false;
        bool loadedConMode = false;
        bool haveConMode = false;
        bool terrain = true;
        StringId region;
        bool tooltipSet = false;
        float now = 10.0f;
        SwgCuiGroundRadarHost::ActionHandler *registered = nullptr;
        std::vector<std::string> registeredNames;
    };
    MediatorLog g_med;

    void installMediatorHooks()
    {
        SwgCuiGroundRadarHost::reset();
        CuiMediatorHost::reset();
        CuiWidgetGroundRadarHost::reset();
        g_med = MediatorLog();
        g_log = WidgetLog();
        SwgCuiGroundRadarHost::Services &s = SwgCuiGroundRadarHost::services();
        s.getElapsedTime = [] { return g_med.now; };
        s.getGroundRadarTerrainEnabled = [] { return g_med.terrain; };
        s.settingsSaveInteger = [](const std::string &, const char *name, int v) { g_med.savedInts.push_back(std::make_pair(std::string(name), v)); };
        s.settingsSaveBoolean = [](const std::string &, const char *name, bool v) { g_med.savedBools.push_back(std::make_pair(std::string(name), v)); };
        s.settingsLoadInteger = [](const std::string &, const char *, int &v) { if (g_med.haveRange) v = g_med.loadedRange; return g_med.haveRange; };
        s.settingsLoadBoolean = [](const std::string &, const char *, bool &v) { if (g_med.haveConMode) v = g_med.loadedConMode; return g_med.haveConMode; };
        s.playSound = [](const char *name) { g_med.sounds.push_back(name); };
        s.addAction = [](const char *name, SwgCuiGroundRadarHost::ActionHandler *a, bool) { g_med.registered = a; g_med.registeredNames.push_back(name); };
        s.removeAction = [](SwgCuiGroundRadarHost::ActionHandler *a) { if (a == g_med.registered) g_med.removed.push_back("removed"); };
        s.performAction = [](const char *name, const UIString &params) {
            g_med.actions.push_back(std::string(name) + "=" + N(params));
            return g_med.registered ? g_med.registered->performAction(name, params) : false;
        };
        s.setTooltipCallback = [](UIPage &, SwgCuiGroundRadarHost::TooltipProvider *p) { g_med.tooltipSet = p != nullptr; };
        s.getLastCurrentRegion = [](StringId &out) { out = g_med.region; };
        s.getTerrainAppearance = [] { return fakeAppearance(); };
        CuiWidgetGroundRadarHost::Services &w = CuiWidgetGroundRadarHost::services();
        w.generateRadarMap = [](ClientProceduralTerrainAppearance &, const Vector &center, float radius, int, CuiWidgetGroundRadarHost::RadarMapResult &result, bool,
                                const float[4], bool) {
            ++g_log.generateCalls;
            result.shader = new TestShader;
            result.x = center.x - radius;
            result.y = center.y;
            result.z = center.z - radius;
        };
        w.flushRenderQueue = [] {};
        w.drawRadarQuad = [](Shader &, const CuiWidgetGroundRadarHost::RadarQuad &) {};
    }


    // datatables/radar/radar_range.iff: Planet (s), MinRadarRange (i), MaxRadarRange (i)
    struct RangeRow { const char *planet; int minRange; int maxRange; };
    void installRangeTable(LayeredProvider &prov, const std::vector<RangeRow> &rows)
    {
        std::string cols;
        iffw::le32(cols, 3);
        iffw::cstr(cols, "Planet");
        iffw::cstr(cols, "MinRadarRange");
        iffw::cstr(cols, "MaxRadarRange");
        std::string types;
        iffw::cstr(types, "s");
        iffw::cstr(types, "i");
        iffw::cstr(types, "i");
        std::string data;
        iffw::le32(data, static_cast<uint32_t>(rows.size()));
        for (size_t i = 0; i < rows.size(); ++i)
        {
            iffw::cstr(data, rows[i].planet);
            iffw::le32(data, static_cast<uint32_t>(rows[i].minRange));
            iffw::le32(data, static_cast<uint32_t>(rows[i].maxRange));
        }
        prov.files["datatables/radar/radar_range.iff"] = iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", data)));
    }

    void testRangeTable()
    {
        std::printf("-- SwgCuiGroundRadar: the per planet range table\n");
        LayeredProvider prov;
        IffSource::setProvider(&prov);
        DataTableManager::install(false);
        // the current scene id is empty here, so the row with the empty planet name is the scene's row
        installRangeTable(prov, std::vector<RangeRow>{ { "tatooine", 8, 2048 }, { "", 16, 512 } });
        SwgCuiGroundRadar::resetRadarRangeListForTest();
        SwgCuiGroundRadar::loadRadarMinMaxRangeList();
        SwgCuiGroundRadar::updateRadarMinMaxRange();
        CHECK(SwgCuiGroundRadar::getCurrentMinRadarRange() == 16 && SwgCuiGroundRadar::getCurrentMaxRadarRange() == 512);
        CHECK(!DataTableManager::isOpen("datatables/radar/radar_range.iff"));          // closed again after the copy
        // -1 stands for the defaults (32 / 1024)
        installRangeTable(prov, std::vector<RangeRow>{ { "", -1, -1 } });
        SwgCuiGroundRadar::resetRadarRangeListForTest();
        SwgCuiGroundRadar::loadRadarMinMaxRangeList();
        SwgCuiGroundRadar::updateRadarMinMaxRange();
        CHECK(SwgCuiGroundRadar::getCurrentMinRadarRange() == 32 && SwgCuiGroundRadar::getCurrentMaxRadarRange() == 1024);
        // a scene without a row falls back to the defaults
        installRangeTable(prov, std::vector<RangeRow>{ { "tatooine", 8, 2048 } });
        SwgCuiGroundRadar::resetRadarRangeListForTest();
        SwgCuiGroundRadar::loadRadarMinMaxRangeList();
        SwgCuiGroundRadar::updateRadarMinMaxRange();
        CHECK(SwgCuiGroundRadar::getCurrentMinRadarRange() == 32 && SwgCuiGroundRadar::getCurrentMaxRadarRange() == 1024);
        DataTableManager::remove();
        IffSource::setProvider(nullptr);
        SwgCuiGroundRadar::resetRadarRangeListForTest();
    }

    void testMediator()
    {
        std::printf("-- SwgCuiGroundRadar: construction, zoom, actions, settings, update\n");
        installMediatorHooks();
        LayeredProvider prov;
        IffSource::setProvider(&prov);
        DataTableManager::install(false);
        installRangeTable(prov, std::vector<RangeRow>{ { "tatooine", 8, 2048 } });         // no row for the (empty) scene: the defaults 32 / 1024
        SwgCuiGroundRadar::resetRadarRangeListForTest();
        UIPage *top = loadPage(kRadarDoc, "top");
        CHECK(top != nullptr);
        if (!top)
            return;
        UIPage *page = dynamic_cast<UIPage *>(top->GetChild("radar"));
        CHECK(page != nullptr);
        if (!page)
            return;

        SwgCuiGroundRadar *radar = SwgCuiGroundRadar::createForHud(*page);
        CHECK(radar != nullptr);
        if (!radar)
            return;
        CHECK(radar->getGroundRadar() != nullptr && radar->getBlipPane() != nullptr && radar->getWaypointPane() != nullptr);
        CHECK(radar->getRadarRange() == 64);                                      // 0x40
        CHECK(radar->isRadarDirty());                                             // 1.0
        CHECK(radar->getLastCoord().x == -99999 && radar->getLastCoord().y == -99999);
        CHECK(!radar->getConMode());
        CHECK(g_med.registeredNames.size() == 3);                                 // radarRangeDecrease, radarRangeIncrease, radarConMode
        CHECK(g_med.registeredNames.size() == 3 && g_med.registeredNames[0] == "radarRangeDecrease" && g_med.registeredNames[1] == "radarRangeIncrease" &&
              g_med.registeredNames[2] == "radarConMode");
        CHECK(g_med.tooltipSet);                                                  // performActivate
        CHECK(radar->isActive());
        // the arrow / blip templates are hidden, the pane parent too; the waypoint pane sits before the blip pane in the square
        CHECK(!top->GetObjectFromPath("radar.square.blips.arrow") || !static_cast<UIWidget *>(top->GetObjectFromPath("radar.square.blips.arrow"))->IsVisible());
        CHECK(!static_cast<UIWidget *>(page->GetObjectFromPath("square.blips"))->IsVisible());
        UIText *lon = radar->getTextLong();
        CHECK(lon != nullptr);

        // zoom: 64 -> 32 (the minimum), then no further; 32 -> 64 -> ... -> 1024 (the maximum), then no further
        SwgCuiGroundRadar::updateRadarMinMaxRange();
        CHECK(SwgCuiGroundRadar::getCurrentMinRadarRange() == 32 && SwgCuiGroundRadar::getCurrentMaxRadarRange() == 1024);
        radar->setRadarDirty(false);
        radar->zoomIn();
        CHECK(radar->getRadarRange() == 32 && radar->isRadarDirty());
        CHECK(g_med.sounds.size() == 1 && g_med.sounds[0] == "item_zoom_in_st");
        CHECK(!g_med.savedInts.empty() && g_med.savedInts.back().first == "range" && g_med.savedInts.back().second == 32);
        radar->zoomIn();                                                          // already at the minimum: nothing happens
        CHECK(radar->getRadarRange() == 32 && g_med.sounds.size() == 1);
        for (int i = 0; i < 5; ++i)
            radar->zoomOut();
        CHECK(radar->getRadarRange() == 1024);
        CHECK(g_med.sounds.size() == 6 && g_med.sounds.back() == "item_zoom_out_st");
        radar->zoomOut();
        CHECK(radar->getRadarRange() == 1024 && g_med.sounds.size() == 6);

        // the actions through the registered object
        g_med.sounds.clear();
        CHECK(g_med.registered->performAction("radarRangeDecrease", W("")));
        CHECK(radar->getRadarRange() == 512);
        CHECK(g_med.registered->performAction("radarRangeIncrease", W("")));
        CHECK(radar->getRadarRange() == 1024);
        CHECK(g_med.registered->performAction("radarConMode", W("1")));
        CHECK(radar->getConMode());
        CHECK(!g_med.savedBools.empty() && g_med.savedBools.back().first == "conMode" && g_med.savedBools.back().second);
        CHECK(g_med.registered->performAction("radarConMode", W("0")));
        CHECK(!radar->getConMode());
        CHECK(!g_med.registered->performAction("somethingElse", W("")));

        // the check box drives the con mode through the action manager
        g_med.actions.clear();
        radar->OnCheckboxSet(radar->getConModeCheckbox());
        CHECK(g_med.actions.size() == 1 && g_med.actions[0] == "radarConMode=1");
        CHECK(radar->getConMode());
        radar->OnCheckboxUnset(radar->getConModeCheckbox());
        CHECK(g_med.actions.size() == 2 && g_med.actions[1] == "radarConMode=0");
        radar->OnCheckboxSet(nullptr);                                            // another widget: ignored
        CHECK(g_med.actions.size() == 2);

        // ctrl + wheel zooms; the message is consumed (false) only then
        radar->setRadarRange(64);
        UIMessage wheel;
        wheel.Type = UIMessage::MouseWheel;
        wheel.Data = 1;
        wheel.Modifiers.LeftControl = true;
        CHECK(!radar->OnMessage(&radar->getPage(), wheel));
        CHECK(radar->getRadarRange() == 32);
        wheel.Data = -1;
        CHECK(!radar->OnMessage(&radar->getPage(), wheel));
        CHECK(radar->getRadarRange() == 64);
        wheel.Modifiers.LeftControl = false;
        CHECK(radar->OnMessage(&radar->getPage(), wheel));
        CHECK(radar->getRadarRange() == 64);

        // settings: loading clamps into [min, max]
        g_med.haveRange = true;
        g_med.loadedRange = 5000;
        radar->setRadarDirty(false);
        radar->loadSettings();
        CHECK(radar->getRadarRange() == 1024 && radar->isRadarDirty());
        g_med.loadedRange = 1;
        radar->loadSettings();
        CHECK(radar->getRadarRange() == 32);
        g_med.haveRange = false;
        g_med.haveConMode = true;
        g_med.loadedConMode = true;
        radar->loadSettings();
        CHECK(radar->getConMode() && radar->getConModeCheckbox()->IsChecked());
        radar->setConMode(false);

        // the angle: the compass skins and the icon turn by -theta / 2 pi
        radar->setAngle(1.57079637f, true);
        CHECK(near(radar->getRadarCompass()->GetRotation(), -0.25, 1e-6));
        CHECK(radar->getRadarCompassTop()->GetRotation() == radar->getRadarCompass()->GetRotation());
        CHECK(radar->getIconImage()->GetRotation() == radar->getRadarCompass()->GetRotation());
        CHECK(radar->getGroundRadar()->getAngle() == 1.57079637f);

        // updateRadar: texts, the first texture, the dirty flag; nothing while the page is hidden
        radar->setRadarRange(64);
        radar->setRadarDirty(true);
        g_med.now = 20.0f;
        radar->updateRadar(Vector(1234.7f, 56.2f, -987.9f), fakeAppearance(), false);
        CHECK(g_log.generateCalls == 1);
        CHECK(radar->getLastRadarUpdate() == 20.0f);
        CHECK(!radar->isRadarDirty());
        CHECK(N(radar->getRangeIndicatorText()->GetLocalText()) == "64 m");       // "%1.0f m"
        CHECK(N(radar->getTextLong()->GetLocalText()) == "1234");                  // __ftol truncates
        CHECK(N(radar->getTextHeight()->GetLocalText()) == "56");
        CHECK(N(radar->getTextLat()->GetLocalText()) == "-987");
        CHECK(radar->getLastCoord().x == 1234 && radar->getLastCoord().y == -987);
        CHECK(radar->getGroundRadar()->IsEnabled());
        // unchanged world: no new texture, no dirty
        radar->updateRadar(Vector(1234.7f, 56.2f, -987.9f), fakeAppearance(), false);
        CHECK(g_log.generateCalls == 1);
        // the preference turns the terrain off: the widget is disabled and clears its texture once
        g_med.terrain = false;
        radar->updateRadar(Vector(1234.7f, 56.2f, -987.9f), fakeAppearance(), false);
        CHECK(!radar->getGroundRadar()->IsEnabled() && radar->getGroundRadar()->isShaderCleared());
        g_med.terrain = true;
        radar->updateRadar(Vector(1234.7f, 56.2f, -987.9f), fakeAppearance(), false);
        CHECK(radar->getGroundRadar()->IsEnabled());
        // hidden page: nothing at all
        radar->getPage().SetVisible(false);
        const int calls = g_log.generateCalls;
        radar->setRadarDirty(true);
        radar->updateRadar(Vector(0.0f, 0.0f, 0.0f), fakeAppearance(), true);
        CHECK(g_log.generateCalls == calls && radar->isRadarDirty());
        radar->getPage().SetVisible(true);

        // the blip pane's coordinate transform: range 64 across 128 pixels = 1 pixel per meter
        radar->setRadarRange(64);
        radar->updateRadar(Vector(0.0f, 0.0f, 0.0f), fakeAppearance(), true);
        SwgCuiGroundRadar::BlipPane *blips = radar->getBlipPane();
        blips->setAngleTerms(1.0f, 0.0f);
        float x = 32.0f, y = 0.0f;
        CHECK(blips->convertToWidgetSpace(Vector(0.0f, 0.0f, 0.0f), x, y, true));
        CHECK(x == 32.0f && y == 0.0f);                                          // x = 32 * 1 - 0 * 0, y = -(32 * 0) - 0 * 1
        x = 100.0f;
        y = 0.0f;
        CHECK(!blips->convertToWidgetSpace(Vector(0.0f, 0.0f, 0.0f), x, y, true));       // outside 64^2 - 128^2 * 0.05: the offset stays
        CHECK(x == 100.0f && y == 0.0f);
        x = 100.0f;
        y = 0.0f;
        CHECK(blips->convertToWidgetSpace(Vector(0.0f, 0.0f, 0.0f), x, y, false));       // pulled to 90% of the range: 57.6
        CHECK(near(x, 57.6, 1e-4) && near(y, 0.0));
        blips->setAngleTerms(0.0f, 1.0f);                                         // a quarter turn: (a, b) -> (-b, -a)
        x = 32.0f;
        y = 0.0f;
        CHECK(blips->convertToWidgetSpace(Vector(0.0f, 0.0f, 0.0f), x, y, true));
        CHECK(near(x, 0.0) && near(y, -32.0));
        CHECK(blips->getConMode() == radar->getConMode());

        // the tooltip with nothing under the cursor is empty
        CHECK(radar->getTooltip(UIPoint(10, 10)).empty());

        // onSceneChanged clamps the range to the limits of the scene (defaults 32 .. 1024 here)
        radar->setRadarRange(4096);
        radar->onSceneChanged();
        CHECK(radar->getRadarRange() == 1024 && radar->isRadarDirty());
        radar->setRadarRange(8);
        radar->onSceneChanged();
        CHECK(radar->getRadarRange() == 32);

        // deactivation drops the tooltip callback and the updating flag.  The mediator itself stays alive here: its workspace icon holds a reference (the destructor
        // that removes the action is not exercised by this test).
        radar->deactivate();
        CHECK(!g_med.tooltipSet);
        CHECK(!radar->isActive());
        radar->release();
        SwgCuiGroundRadarHost::reset();
        CuiWidgetGroundRadarHost::reset();
        DataTableManager::remove();
        IffSource::setProvider(nullptr);
    }

    void testHostDefaults()
    {
        std::printf("-- SwgCuiGroundRadarHost: absent hooks log UNIMPLEMENTED, never fake success\n");
        SwgCuiGroundRadarHost::reset();
        CuiMediatorHost::reset();
        CHECK(SwgCuiGroundRadarHost::getTerrainAppearance() == nullptr);
        CHECK(!SwgCuiGroundRadarHost::unimplementedReports().empty());
        CHECK(SwgCuiGroundRadarHost::getGroundRadarTerrainEnabled());             // CuiPreferences defaults: true
        CHECK(SwgCuiGroundRadarHost::getShowRadarNPCs());
        CHECK(SwgCuiGroundRadarHost::getShowGameObjectArrowsOnRadar());
        std::vector<const ClientWaypointObject *> wp;
        SwgCuiGroundRadarHost::getActiveWaypoints(wp);
        CHECK(wp.empty());
        SwgCuiGroundRadarHost::reset();
        CHECK(SwgCuiGroundRadarHost::unimplementedReports().empty());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    Random::install(1);                                                                // BlipPane::resetSearchCache draws a random search interval
    try
    {
        testWidgetBasics();
        testWidgetAngle();
        testWidgetShader();
        testWidgetLoader();
        testRangeTable();
        testMediator();
        testHostDefaults();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("ground_radar_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
