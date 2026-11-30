// outline_unit.inc -- behaviour tests of the structure outline objects (ClientPathObject, ClientBattlefieldMarkerOutlineObject, ClientStructureFootprintObject) and
// their notifications (part of structure_unit_test.cpp).  Expectations derive from the behaviour of the original and from the three data files of the
// client install, whose bytes are quoted below; the edge geometry is worked out by hand.

namespace outlineunit
{
    typedef std::vector<uint8_t> Bytes;

    Bytes bytes(std::initializer_list<int> v)
    {
        Bytes b;
        for (int x : v)
            b.push_back(static_cast<uint8_t>(x));
        return b;
    }
    void append(Bytes &b, const char *s) { while (*s) b.push_back(static_cast<uint8_t>(*s++)); }

    // object/client_path_object.iff (94 bytes): FORM CPO { chunk 0000: colour (0.5, 1, 1, 0), width 0.1, offset 0.5, "appearance/path_arrow.msh", "appearance/path_end.msh" }
    Bytes pathFile()
    {
        Bytes b = bytes({'F', 'O', 'R', 'M', 0, 0, 0, 0x56, 'C', 'P', 'O', ' ', '0', '0', '0', '0', 0, 0, 0, 0x4a, 0, 0, 0, 0x3f, 0, 0, 0x80, 0x3f, 0, 0, 0x80, 0x3f, 0, 0, 0, 0, 0xcd, 0xcc, 0xcc, 0x3d,
                         0, 0, 0, 0x3f});
        append(b, "appearance/path_arrow.msh");
        b.push_back(0);
        append(b, "appearance/path_end.msh");
        b.push_back(0);
        return b;
    }
    // object/client_battlefield_marker_outline_object.iff (86 bytes): FORM OUTL { 0000: (0.5, 0.6, 0.6, 1), width 2, offset 20, "appearance/thm_imprv_tato_antenna_s01.apt" }
    Bytes outlineFile()
    {
        Bytes b = bytes({'F', 'O', 'R', 'M', 0, 0, 0, 0x4e, 'O', 'U', 'T', 'L', '0', '0', '0', '0', 0, 0, 0, 0x42, 0, 0, 0, 0x3f, 0x9a, 0x99, 0x19, 0x3f, 0x9a, 0x99, 0x19, 0x3f, 0, 0, 0x80, 0x3f,
                         0, 0, 0, 0x40, 0, 0, 0xa0, 0x41});
        append(b, "appearance/thm_imprv_tato_antenna_s01.apt");
        b.push_back(0);
        return b;
    }
    // object/clientstructurefootprintobject.iff (87 bytes): FORM CSFO { 0000: (0.5, 1, 0, 0), width 0.2, offset 1, "appearance/ply_all_construction_beacon.apt" }
    Bytes footprintFile()
    {
        Bytes b = bytes({'F', 'O', 'R', 'M', 0, 0, 0, 0x4f, 'C', 'S', 'F', 'O', '0', '0', '0', '0', 0, 0, 0, 0x43, 0, 0, 0, 0x3f, 0, 0, 0x80, 0x3f, 0, 0, 0, 0, 0, 0, 0, 0, 0xcd, 0xcc, 0x4c, 0x3e,
                         0, 0, 0x80, 0x3f});
        append(b, "appearance/ply_all_construction_beacon.apt");
        b.push_back(0);
        return b;
    }

    struct MemoryProvider : public IffProvider
    {
        std::map<std::string, Bytes> files;
        virtual bool exists(const std::string &path) const { return files.find(path) != files.end(); }
        virtual bool read(const std::string &path, std::vector<uint8_t> &out) const
        {
            std::map<std::string, Bytes>::const_iterator i = files.find(path);
            if (i == files.end())
                return false;
            out = i->second;
            return true;
        }
    };

    // ---- the recording hooks --------------------------------------------------------------------------------------------------------------------------
    struct Recorder
    {
        std::vector<std::string> appearanceNames;
        int renderNotifications = 0;
        std::map<const Appearance *, std::vector<Vector> > ribbons;
        int ribbonsCreated = 0;
        int ribbonSets = 0;
        float lastWidth = 0.0f;
        float lastColor[4] = {0, 0, 0, 0};
        bool lastFlag = false;
        bool terrain = true;
        float chunkWidth = 8.0f;
    };
    Recorder g_rec;

    Appearance *recCreateAppearance(const char *name)
    {
        g_rec.appearanceNames.push_back(name);
        return new NoRenderAppearance(0);
    }
    void recRenderNotifications(Object &) { ++g_rec.renderNotifications; }
    Appearance *recCreateRibbon(const std::vector<Vector> &points, float width, const float argb[4], bool flag)
    {
        Appearance *const a = new NoRenderAppearance(0);
        g_rec.ribbons[a] = points;
        ++g_rec.ribbonsCreated;
        g_rec.lastWidth = width;
        for (int i = 0; i < 4; ++i)
            g_rec.lastColor[i] = argb[i];
        g_rec.lastFlag = flag;
        return a;
    }
    void recGetRibbon(const Appearance &a, std::vector<Vector> &out) { out = g_rec.ribbons[&a]; }
    void recSetRibbon(Appearance &a, const std::vector<Vector> &points)
    {
        g_rec.ribbons[&a] = points;
        ++g_rec.ribbonSets;
    }
    bool recTerrainAvailable() { return g_rec.terrain; }
    float recChunkWidth() { return g_rec.chunkWidth; }
    float terrainHeightAt(float x) { return 5.0f + 0.5f * x; }
    bool recTerrainHeight(const Vector &p, float &h)
    {
        if (p.z > 1000.0f)
            return false;   // no height there: the y stays
        h = terrainHeightAt(p.x);
        return true;
    }

    void installHooks()
    {
        StructureVisualExternals::Hooks &h = StructureVisualExternals::hooks();
        h.createAppearance = &recCreateAppearance;
        h.renderWorldAddObjectNotifications = &recRenderNotifications;
        h.createRibbonAppearance = &recCreateRibbon;
        h.getRibbonPoints = &recGetRibbon;
        h.setRibbonPoints = &recSetRibbon;
        h.terrainIsAvailable = &recTerrainAvailable;
        h.terrainGetChunkWidth = &recChunkWidth;
        h.terrainGetHeight = &recTerrainHeight;
        g_rec = Recorder();
    }

    bool near3(const Vector &a, float x, float y, float z, float eps = 1e-4f) { return std::fabs(a.x - x) <= eps && std::fabs(a.y - y) <= eps && std::fabs(a.z - z) <= eps; }

    // ---- tests -----------------------------------------------------------------------------------------------------------------------------------------
    void testInstall()
    {
        std::printf("-- the install functions: the data files\n");
        MemoryProvider provider;
        provider.files["object/client_path_object.iff"] = pathFile();
        provider.files["object/client_battlefield_marker_outline_object.iff"] = outlineFile();
        provider.files["object/clientstructurefootprintobject.iff"] = footprintFile();

        // without the files the statics keep their image values
        IffSource::setProvider(0);
        ClientPathObject::install();
        CHECK_EQ(ClientPathObject::getSettings().width, 0.1f);
        CHECK_EQ(ClientPathObject::getSettings().heightOffset, 0.5f);
        CHECK_EQ(ClientBattlefieldMarkerOutlineObject::getSettings().width, 0.025f);
        CHECK_EQ(ClientStructureFootprintObject::getSettings().heightOffset, 1.0f);

        IffSource::setProvider(&provider);
        ClientPathObject::install();
        ClientBattlefieldMarkerOutlineObject::install();
        ClientStructureFootprintObject::install();
        const StructureVisualSettings &p = ClientPathObject::getSettings();
        CHECK(p.color[0] == 0.5f && p.color[1] == 1.0f && p.color[2] == 1.0f && p.color[3] == 0.0f);
        CHECK_EQ(p.width, 0.1f);
        CHECK_EQ(p.heightOffset, 0.5f);
        CHECK(p.nodeAppearance == "appearance/path_arrow.msh");
        CHECK(p.endAppearance == "appearance/path_end.msh");
        const StructureVisualSettings &o = ClientBattlefieldMarkerOutlineObject::getSettings();
        CHECK(o.color[0] == 0.5f && o.color[1] == 0.6f && o.color[2] == 0.6f && o.color[3] == 1.0f);
        CHECK_EQ(o.width, 2.0f);
        CHECK_EQ(o.heightOffset, 20.0f);
        CHECK(o.nodeAppearance == "appearance/thm_imprv_tato_antenna_s01.apt");
        const StructureVisualSettings &f = ClientStructureFootprintObject::getSettings();
        CHECK(f.color[0] == 0.5f && f.color[1] == 1.0f && f.color[2] == 0.0f && f.color[3] == 0.0f);
        CHECK_EQ(f.width, 0.2f);
        CHECK_EQ(f.heightOffset, 1.0f);
        CHECK(f.nodeAppearance == "appearance/ply_all_construction_beacon.apt");
        IffSource::setProvider(0);
    }

    void loadFootprint(StructureFootprint &fp, int w, int h, int px, int pz, const std::vector<std::string> &rows)
    {
        Iff iff(lotunit::makeFile(w, h, px, pz, 1.0f, 1.0f, rows));
        fp.load(iff);
    }

    void testEdgeGeometry()
    {
        std::printf("-- structure footprint outline geometry\n");
        // the 3 x 3 base: one structure cell with four hard neighbours: a square of +-4 m (chunk 8, pivot (1,1))
        StructureFootprint base;
        loadFootprint(base, 3, 3, 1, 1, std::vector<std::string>({"HHH", "HFH", "HHH"}));
        std::vector<ClientStructureFootprintObject::Edge> edges;
        ClientStructureFootprintObject::addBorderEdges(edges, base, 1, 1, 8.0f);
        CHECK_EQ(edges.size(), static_cast<size_t>(4));
        const ClientStructureFootprintObject::Edge top = {4, -4, -4, -4}, bottom = {-4, 4, 4, 4}, left = {-4, -4, -4, 4}, right = {4, 4, 4, -4};
        CHECK(edges[0] == top && edges[1] == bottom && edges[2] == left && edges[3] == right);
        ClientStructureFootprintObject::addEdge(edges, top);   // duplicates are ignored
        CHECK_EQ(edges.size(), static_cast<size_t>(4));
        ClientStructureFootprintObject::addBorderEdges(edges, base, 1, 1, 8.0f);
        CHECK_EQ(edges.size(), static_cast<size_t>(4));
        // cells without structure have no border
        std::vector<ClientStructureFootprintObject::Edge> none;
        ClientStructureFootprintObject::addBorderEdges(none, base, 0, 0, 8.0f);
        CHECK(none.empty());

        std::vector<Vector> points;
        ClientStructureFootprintObject::getOutlinePoints(base, 8.0f, points);
        CHECK_EQ(points.size(), static_cast<size_t>(4));
        CHECK(near3(points[0], 4, 0, -4, 0.0f) && near3(points[1], -4, 0, -4, 0.0f) && near3(points[2], -4, 0, 4, 0.0f) && near3(points[3], 4, 0, 4, 0.0f));

        // two structure cells side by side: the walk of the chain, worked out by hand:
        //   [top0 (4,-4)->(-4,-4), bottom0 (-4,4)->(4,4), left0 (-4,-4)->(-4,4), top1 (12,-4)->(4,-4), bottom1 (4,4)->(12,4), right1 (12,4)->(12,-4)]
        StructureFootprint two;
        loadFootprint(two, 2, 1, 0, 0, std::vector<std::string>({"FF"}));
        points.clear();
        ClientStructureFootprintObject::getOutlinePoints(two, 8.0f, points);
        CHECK_EQ(points.size(), static_cast<size_t>(6));
        const float expected[6][2] = {{4, -4}, {-4, -4}, {-4, 4}, {4, 4}, {12, 4}, {12, -4}};
        for (size_t i = 0; i < 6 && i < points.size(); ++i)
            CHECK(near3(points[i], expected[i][0], 0.0f, expected[i][1], 0.0f));

        // the chain breaks right after the last element was taken: re-reads the stale slot past the end (still the edge taken last) and drops the
        // remaining edges from the back, pushing that edge's start once per dropped edge.  The original copies nothing for a
        // negative count, then does end -= 16:  [A (0,0)->(1,0), B (5,5)->(6,5), C (1,0)->(2,0)]  ->  A, C (last), stale C (B dropped)
        {
            typedef ClientStructureFootprintObject::Edge E;
            std::vector<E> tailEdges;
            const E a = {0, 0, 1, 0}, b = {5, 5, 6, 5}, c = {1, 0, 2, 0};
            tailEdges.push_back(a);
            tailEdges.push_back(b);
            tailEdges.push_back(c);
            std::vector<Vector> chained;
            ClientStructureFootprintObject::chainEdges(tailEdges, chained);
            CHECK(tailEdges.empty());
            CHECK_EQ(chained.size(), static_cast<size_t>(3));
            if (chained.size() == 3)
                CHECK(near3(chained[0], 0, 0, 0, 0.0f) && near3(chained[1], 1, 0, 0, 0.0f) && near3(chained[2], 1, 0, 0, 0.0f));
        }

        // a chunk width of 6.5: the edges are truncated to whole meters ((i - pivot) * 6.5 - 3.25)
        points.clear();
        ClientStructureFootprintObject::getOutlinePoints(base, 6.5f, points);
        CHECK_EQ(points.size(), static_cast<size_t>(4));
        CHECK(near3(points[0], 3, 0, -3, 0.0f));   // vA1 = 6.5 - 3.25 = 3.25 -> 3, vA = -3.25 -> -3
    }

    void testFootprintObject()
    {
        std::printf("-- ClientStructureFootprintObject\n");
        installHooks();
        MemoryProvider provider;
        provider.files["object/clientstructurefootprintobject.iff"] = footprintFile();
        IffSource::setProvider(&provider);
        ClientStructureFootprintObject::install();
        IffSource::setProvider(0);

        StructureFootprint base;
        loadFootprint(base, 3, 3, 1, 1, std::vector<std::string>({"HHH", "HFH", "HHH"}));
        ClientStructureFootprintObject *object = new ClientStructureFootprintObject(&base);
        CHECK_EQ(g_rec.appearanceNames.size(), static_cast<size_t>(4));
        CHECK(g_rec.appearanceNames[0] == "appearance/ply_all_construction_beacon.apt");
        CHECK_EQ(g_rec.ribbonsCreated, 1);
        CHECK(g_rec.lastFlag);
        CHECK_EQ(g_rec.lastWidth, 0.2f);
        CHECK(g_rec.lastColor[0] == 0.5f && g_rec.lastColor[1] == 1.0f);
        CHECK_EQ(g_rec.renderNotifications, 1 + 4 + 1);   // the object, four nodes, the ribbon object
        CHECK_EQ(object->getNumberOfChildObjects(), 5);
        CHECK_EQ(object->getObjectList()->getNumberOfObjects(), 4);
        CHECK(near3(object->getChildObject(0)->getPosition_p(), 4, 0, -4, 0.0f));
        CHECK(near3(object->getChildObject(3)->getPosition_p(), 4, 0, 4, 0.0f));
        CHECK(object->getRibbonObject() == object->getChildObject(4) && object->getRibbonObject()->getAppearance() != 0);

        // the boundary follows the terrain: the object is at (100, 0, 200): ribbon point (4, 0, -4) is at world (104, 0, 196), height 5 + 52 = 57
        object->setPosition_p(Vector(100.0f, 0.0f, 200.0f));
        const int setsBefore = g_rec.ribbonSets;
        object->resetBoundary();
        CHECK_EQ(g_rec.ribbonSets, setsBefore + 1);
        const std::vector<Vector> &ribbon = g_rec.ribbons[object->getRibbonObject()->getAppearance()];
        CHECK_EQ(ribbon.size(), static_cast<size_t>(4));
        // local y = height - object y (0) = 57; the ribbon rises by the height offset 1.0
        CHECK(near3(ribbon[0], 4, 58.0f, -4, 1e-3f));
        CHECK(near3(ribbon[1], -4, 5.0f + 0.5f * 96.0f + 1.0f, -4, 1e-3f));
        CHECK(near3(object->getChildObject(0)->getPosition_p(), 4, 57.0f, -4, 1e-3f));

        // without a terrain nothing moves
        g_rec.terrain = false;
        const int sets2 = g_rec.ribbonSets;
        object->resetBoundary();
        CHECK_EQ(g_rec.ribbonSets, sets2);
        g_rec.terrain = true;

        delete object;
        // a position without terrain height keeps its y: a fresh object moved to z = 5000 (the stub has no height beyond z = 1000)
        object = new ClientStructureFootprintObject(&base);
        object->setPosition_p(Vector(0.0f, 0.0f, 5000.0f));
        object->resetBoundary();   // (objects that are not in the world get no notification calls)
        CHECK(near3(g_rec.ribbons[object->getRibbonObject()->getAppearance()][0], 4, 1.0f, -4, 1e-3f));   // y 0 + offset 1
        CHECK(near3(object->getChildObject(0)->getPosition_p(), 4, 0.0f, -4, 1e-3f));

        delete object;
        // a null footprint builds nothing
        const size_t created = g_rec.appearanceNames.size();
        ClientStructureFootprintObject *empty = new ClientStructureFootprintObject(0);
        CHECK_EQ(g_rec.appearanceNames.size(), created);
        CHECK(empty->getRibbonObject() == 0);
        delete empty;
    }

    void testOutlineObject()
    {
        std::printf("-- ClientBattlefieldMarkerOutlineObject\n");
        installHooks();
        MemoryProvider provider;
        provider.files["object/client_battlefield_marker_outline_object.iff"] = outlineFile();
        IffSource::setProvider(&provider);
        ClientBattlefieldMarkerOutlineObject::install();
        IffSource::setProvider(0);

        ClientBattlefieldMarkerOutlineObject *none = new ClientBattlefieldMarkerOutlineObject(0, 10.0f);
        CHECK(none->getRibbonObject() == 0 && g_rec.ribbonsCreated == 0);
        delete none;

        ClientBattlefieldMarkerOutlineObject *object = new ClientBattlefieldMarkerOutlineObject(4, 10.0f);
        CHECK_EQ(g_rec.ribbonsCreated, 1);
        CHECK(g_rec.lastFlag);
        CHECK_EQ(g_rec.lastWidth, 2.0f);
        CHECK_EQ(object->getObjectList()->getNumberOfObjects(), 4);
        CHECK_EQ(g_rec.appearanceNames.size(), static_cast<size_t>(4));
        // the circle: the step is 2 pi / 4 about y, accumulated, starting from +z: (r sin t, 0, r cos t) for t = 90, 180, 270, 360 degrees
        const float r = 10.0f;
        CHECK(near3(object->getChildObject(0)->getPosition_p(), r, 0, 0, 1e-3f));
        CHECK(near3(object->getChildObject(1)->getPosition_p(), 0, 0, -r, 1e-3f));
        CHECK(near3(object->getChildObject(2)->getPosition_p(), -r, 0, 0, 1e-3f));
        CHECK(near3(object->getChildObject(3)->getPosition_p(), 0, 0, r, 1e-3f));
        const std::vector<Vector> &ribbon = g_rec.ribbons[object->getRibbonObject()->getAppearance()];
        CHECK_EQ(ribbon.size(), static_cast<size_t>(4));
        CHECK(near3(ribbon[1], 0, 0, -r, 1e-3f));

        // a 36 point circle: every point is at the radius from the centre and the points are 10 degrees apart
        g_rec = Recorder();
        installHooks();
        ClientBattlefieldMarkerOutlineObject *ring = new ClientBattlefieldMarkerOutlineObject(36, 25.0f);
        const std::vector<Vector> &points = g_rec.ribbons[ring->getRibbonObject()->getAppearance()];
        CHECK_EQ(points.size(), static_cast<size_t>(36));
        for (size_t i = 0; i < points.size(); ++i)
        {
            CHECK(std::fabs(std::sqrt(points[i].x * points[i].x + points[i].z * points[i].z) - 25.0f) < 1e-3f);
            const float angle = static_cast<float>(i + 1) * 3.14159265f / 18.0f;
            CHECK(std::fabs(points[i].x - 25.0f * std::sin(angle)) < 1e-3f && std::fabs(points[i].z - 25.0f * std::cos(angle)) < 1e-3f);
        }
        delete ring;
        delete object;
    }

    void testPathObject()
    {
        std::printf("-- ClientPathObject\n");
        installHooks();
        MemoryProvider provider;
        provider.files["object/client_path_object.iff"] = pathFile();
        IffSource::setProvider(&provider);
        ClientPathObject::install();
        IffSource::setProvider(0);

        std::vector<Vector> none;
        ClientPathObject *empty = new ClientPathObject(none);
        CHECK(empty->getRibbonObject() == 0 && g_rec.ribbonsCreated == 0);
        delete empty;

        const int notificationsBefore = g_rec.renderNotifications;
        std::vector<Vector> path;
        path.push_back(Vector(0.0f, 0.0f, 0.0f));
        path.push_back(Vector(10.0f, 0.0f, 0.0f));     // toward +x
        path.push_back(Vector(10.0f, 0.0f, 10.0f));    // toward +z
        ClientPathObject *object = new ClientPathObject(path);
        CHECK_EQ(object->getObjectList()->getNumberOfObjects(), 3);
        CHECK_EQ(g_rec.appearanceNames.size(), static_cast<size_t>(3));
        CHECK(g_rec.appearanceNames[0] == "appearance/path_arrow.msh" && g_rec.appearanceNames[1] == "appearance/path_arrow.msh" && g_rec.appearanceNames[2] == "appearance/path_end.msh");
        CHECK(!g_rec.lastFlag);   // the path ribbon is created with false
        CHECK_EQ(g_rec.lastWidth, 0.1f);
        // the arrows face the next point: yaw = atan2(dx, dz) -> the local z axis points along the segment
        const Vector k0 = object->getChildObject(0)->getObjectFrameK_w();
        CHECK(near3(k0, 1.0f, 0.0f, 0.0f, 1e-4f));
        const Vector k1 = object->getChildObject(1)->getObjectFrameK_w();
        CHECK(near3(k1, 0.0f, 0.0f, 1.0f, 1e-4f));
        // the last node (the end marker) is not turned
        const Vector k2 = object->getChildObject(2)->getObjectFrameK_w();
        CHECK(near3(k2, 0.0f, 0.0f, 1.0f, 1e-6f));
        CHECK(near3(object->getChildObject(1)->getPosition_p(), 10, 0, 0, 0.0f));
        CHECK_EQ(g_rec.renderNotifications - notificationsBefore, 1 + 3 + 1);   // the object, three nodes, the ribbon object

        delete object;
    }

    void testNotifications()
    {
        std::printf("-- the outline notifications\n");
        installHooks();
        MemoryProvider provider;
        provider.files["object/client_battlefield_marker_outline_object.iff"] = outlineFile();
        IffSource::setProvider(&provider);
        ClientBattlefieldMarkerOutlineObject::install();
        IffSource::setProvider(0);

        ClientBattlefieldMarkerOutlineObject *object = new ClientBattlefieldMarkerOutlineObject(8, 5.0f);
        object->setPosition_p(Vector(100.0f, 0.0f, 100.0f));
        ClientBattlefieldMarkerOutlineObjectNotification &notification = ClientBattlefieldMarkerOutlineObjectNotification::getInstance();
        const int sets0 = g_rec.ribbonSets;
        const int listed0 = ClientBattlefieldMarkerOutlineObjectNotification::getListedObjects().getNumberOfObjects();

        notification.addToWorld(*object);
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getListedObjects().getNumberOfObjects(), listed0 + 1);
        CHECK_EQ(g_rec.ribbonSets, sets0 + 1);   // addToWorld lists the object and resets the boundary

        // a move (or a move and a turn) of an object in the world resets the boundary (the Object only calls its notifications while it is in the world: called here)
        const int sets1 = g_rec.ribbonSets;
        object->setPosition_p(Vector(120.0f, 0.0f, 100.0f));
        CHECK(notification.positionChanged(*object, false, Vector::zero));
        CHECK(notification.positionAndRotationChanged(*object, false, Vector::zero));
        CHECK_EQ(g_rec.ribbonSets, sets1 + 2);

        // terrainChanged: only the extents within 128 m of the object reset it
        const int terrain0 = ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfTerrainChanged();
        const int resets0 = ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfBoundaryResets();
        const int sets2 = g_rec.ribbonSets;
        ClientBattlefieldMarkerOutlineObjectNotification::terrainChanged(Rectangle2d(1000.0f, 1000.0f, 1100.0f, 1100.0f));
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfTerrainChanged(), terrain0 + 1);
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfBoundaryResets(), resets0);
        CHECK_EQ(g_rec.ribbonSets, sets2);
        ClientBattlefieldMarkerOutlineObjectNotification::terrainChanged(Rectangle2d(240.0f, 100.0f, 300.0f, 110.0f));   // 120 + 128 = 248 >= 240
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfBoundaryResets(), resets0 + 1);
        CHECK_EQ(g_rec.ribbonSets, sets2 + 1);
        ClientBattlefieldMarkerOutlineObjectNotification::terrainChanged(Rectangle2d(249.0f, 100.0f, 300.0f, 110.0f));   // just out of reach
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfBoundaryResets(), resets0 + 1);
        ClientBattlefieldMarkerOutlineObjectNotification::terrainChanged(Rectangle2d(100.0f, -50.0f, 110.0f, -8.0f));   // z: 100 - 128 = -28 > -8? no: -28 <= -8 and -50 <= 228
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getNumberOfBoundaryResets(), resets0 + 2);

        notification.removeFromWorld(*object);
        CHECK_EQ(ClientBattlefieldMarkerOutlineObjectNotification::getListedObjects().getNumberOfObjects(), listed0);
        delete object;
    }
}
