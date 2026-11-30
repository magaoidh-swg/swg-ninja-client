// mount_unit_test -- behaviour of the client mount layer: SaddleManager (tables, lookups, mount dressing), RiderSpineTransformModifier and
// WanderController.  No client assets are needed.  Expectations derive from the behaviour of the original client,
// from the raw synthetic table rows and from geometric facts, never from the implementation under test.
#include "MountTestSupport.h"

#include "AnimationControllerHooks.h"
#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "CellProperty.h"
#include "ConfigFile.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectTerrainModificationNotification.h"
#include "ClientObjectFactory.h"
#include "ClientObjectExternals.h"
#include "DataTableManager.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "RenderWorld.h"
#include "RiderSpineTransformModifier.h"
#include "SetupSharedUtility.h"
#include "SlotIdManager.h"
#include "Transform.h"
#include "WanderController.h"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace SaddleManagerNamespace;
using namespace mounttest;

namespace
{
    MemoryProvider s_provider;

    const char *const kLogicalFile = "datatables/mount/logical_saddle_name_map.iff";
    const char *const kSaddleFile = "datatables/mount/saddle_appearance_map.iff";
    const char *const kRiderFile = "datatables/mount/rider_pose_map.iff";

    std::vector<LogicalRow> logicalRows()
    {
        std::vector<LogicalRow> r;
        LogicalRow a;
        a.satOrSktName = "appearance/mnt_bantha.sat";                 a.logicalSaddleName = "bantha";       r.push_back(a);
        a.satOrSktName = "appearance/mnt_dewback.sat";                a.logicalSaddleName = "dewback";      r.push_back(a);
        a.satOrSktName = "skeleton/mnt_eopie.skt";                    a.logicalSaddleName = "eopie";        r.push_back(a);
        a.satOrSktName = "APPEARANCE\\Mnt_Falumpaset.SAT";            a.logicalSaddleName = "Falumpaset";   r.push_back(a);   // normalised to lower case with '/'
        a.satOrSktName = "appearance/mnt_kaadu.sat";                  a.logicalSaddleName = "kaadu";        r.push_back(a);
        return r;
    }
    std::vector<SaddleRow> saddleRows()
    {
        std::vector<SaddleRow> r;
        SaddleRow a;
        a.logicalSaddleName = "bantha";   a.capacity = 1; a.saddleAppearanceName = "appearance/saddle_bantha_1.apt"; a.clientDataFilename = "clientdata/mount/bantha_1.cdf"; r.push_back(a);
        a.logicalSaddleName = "bantha";   a.capacity = 2; a.saddleAppearanceName = "appearance/saddle_bantha_2.apt"; a.clientDataFilename = "clientdata/mount/bantha_2.cdf"; r.push_back(a);
        a.logicalSaddleName = "dewback";  a.capacity = 1; a.saddleAppearanceName = "appearance/saddle_dewback.apt";  a.clientDataFilename = "";                              r.push_back(a);
        a.logicalSaddleName = "eopie";    a.capacity = 1; a.saddleAppearanceName = "appearance/saddle_eopie.apt";    a.clientDataFilename = "clientdata/mount/eopie.cdf";    r.push_back(a);
        a.logicalSaddleName = "FALUMPASET"; a.capacity = 3; a.saddleAppearanceName = "Appearance\\Saddle_Falumpaset_3.apt"; a.clientDataFilename = "ClientData\\Mount\\Falumpaset.cdf"; r.push_back(a);
        return r;
    }
    std::vector<RiderRow> riderRows()
    {
        std::vector<RiderRow> r;
        RiderRow a;
        a.saddleAppearanceName = "appearance/saddle_bantha_1.apt"; a.seatIndex = 0; a.riderPose = "ride_bantha_driver";  r.push_back(a);
        a.saddleAppearanceName = "appearance/saddle_bantha_2.apt"; a.seatIndex = 0; a.riderPose = "ride_bantha2_driver"; r.push_back(a);
        a.saddleAppearanceName = "appearance/saddle_bantha_2.apt"; a.seatIndex = 1; a.riderPose = "ride_bantha2_pass";   r.push_back(a);
        a.saddleAppearanceName = "appearance/saddle_dewback.apt";  a.seatIndex = 0; a.riderPose = "ride_dewback";        r.push_back(a);
        a.saddleAppearanceName = "appearance/saddle_eopie.apt";    a.seatIndex = 0; a.riderPose = "ride_eopie";          r.push_back(a);
        return r;
    }

    void installSyntheticTables()
    {
        s_provider.files[kLogicalFile] = logicalTable(logicalRows());
        s_provider.files[kSaddleFile] = saddleTable(saddleRows());
        s_provider.files[kRiderFile] = riderTable(riderRows());
        DataTableManager::remove();
        DataTableManager::install(true);
        SaddleManager::install(kLogicalFile, kSaddleFile, kRiderFile);
    }

    std::string normalised(const char *s) { return TemporaryCrcString(s, true).getString(); }
    uint32_t crcOf(const char *s) { return TemporaryCrcString(s, true).getCrc(); }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testEntryClasses()
    {
        std::printf("-- entry classes (vtables, getters)\n");
        const PersistentLogicalSaddleMapEntry logical("Appearance\\A/B.SAT", "Logical");
        MCHECK(std::strcmp(logical.getAppearanceTemplateName().getString(), normalised("Appearance\\A/B.SAT").c_str()) == 0);   // normalises (PersistentCrcString(.., true))
        MCHECK(std::strcmp(logical.getLogicalSaddleName()->getString(), "logical") == 0);
        MCHECK(logical.getAppearanceTemplateName().getCrc() == crcOf("appearance/a/b.sat") && logical.getLogicalSaddleName()->getCrc() == crcOf("logical"));

        const PersistentSaddleAppearanceMapEntry saddle("Wookiee", 7, "saddle.APT", "cdf/File.cdf");
        MCHECK(std::strcmp(saddle.getLogicalSaddleName().getString(), "wookiee") == 0 && saddle.getSeatingCapacity() == 7);
        MCHECK(std::strcmp(saddle.getSaddleAppearanceName()->getString(), "saddle.apt") == 0 && std::strcmp(saddle.getClientDataFilename()->getString(), "cdf/file.cdf") == 0);

        const PersistentRiderPoseMapEntry rider("saddle.APT", 3, "Pose_A");
        MCHECK(std::strcmp(rider.getSaddleAppearanceName().getString(), "saddle.apt") == 0 && rider.getRiderSeatIndex() == 3 && std::strcmp(rider.getRiderPoseName()->getString(), "pose_a") == 0);

        // the temporary key entries hold references and answer NULL for the payload
        const TemporaryCrcString key("x/y.sat", true);
        const TemporaryLogicalSaddleMapEntry tl(key);
        MCHECK(&tl.getAppearanceTemplateName() == &key && tl.getLogicalSaddleName() == 0);
        const TemporarySaddleAppearanceMapEntry ts(key, 9);
        MCHECK(&ts.getLogicalSaddleName() == &key && ts.getSeatingCapacity() == 9 && ts.getSaddleAppearanceName() == 0 && ts.getClientDataFilename() == 0);
        const TemporaryRiderPoseMapEntry tr(key, 4);
        MCHECK(&tr.getSaddleAppearanceName() == &key && tr.getRiderSeatIndex() == 4 && tr.getRiderPoseName() == 0);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testTables()
    {
        std::printf("-- tables: install, loaders, lookups, remove\n");
        MCHECK(!SaddleManager::isInstalled());
        installSyntheticTables();
        MCHECK(SaddleManager::isInstalled());
        MCHECK(SaddleManager::getLogicalSaddleEntryCount() == 5 && SaddleManager::getSaddleAppearanceEntryCount() == 5 && SaddleManager::getRiderPoseEntryCount() == 5);

        // logical map: by the normalised mount appearance template name
        const std::vector<LogicalRow> lrows = logicalRows();
        for (size_t i = 0; i < lrows.size(); ++i)
        {
            const TemporaryCrcString key(lrows[i].satOrSktName.c_str(), true);
            const CrcString *const found = SaddleManager::getLogicalSaddleNameForMountAppearance(key);
            MCHECK_MSG(found && std::strcmp(found->getString(), normalised(lrows[i].logicalSaddleName.c_str()).c_str()) == 0, "logical %s", lrows[i].satOrSktName.c_str());
        }
        MCHECK(SaddleManager::getLogicalSaddleNameForMountAppearance(TemporaryCrcString("appearance/mnt_none.sat", true)) == 0);
        MCHECK(SaddleManager::getLogicalSaddleNameForMountAppearance(TemporaryCrcString("", true)) == 0);
        // the name is matched case and separator insensitively through the normalisation of the key
        const CrcString *const viaBackslash = SaddleManager::getLogicalSaddleNameForMountAppearance(TemporaryCrcString("Appearance\\MNT_BANTHA.sat", true));
        MCHECK(viaBackslash && std::strcmp(viaBackslash->getString(), "bantha") == 0);

        // saddle appearance map: keyed by (logical saddle name, seating capacity)
        const std::vector<SaddleRow> srows = saddleRows();
        for (size_t i = 0; i < srows.size(); ++i)
        {
            const TemporaryCrcString key(srows[i].logicalSaddleName.c_str(), true);
            const CrcString *const appearance = SaddleManager::getSaddleAppearanceForLogicalSaddleName(key, srows[i].capacity);
            const CrcString *const cdf = SaddleManager::getClientDataFilenameForLogicalSaddleName(key, srows[i].capacity);
            MCHECK_MSG(appearance && std::strcmp(appearance->getString(), normalised(srows[i].saddleAppearanceName.c_str()).c_str()) == 0, "saddle %s/%d", srows[i].logicalSaddleName.c_str(), srows[i].capacity);
            MCHECK_MSG(cdf && std::strcmp(cdf->getString(), normalised(srows[i].clientDataFilename.c_str()).c_str()) == 0, "cdf %s/%d", srows[i].logicalSaddleName.c_str(), srows[i].capacity);
            // any other capacity of the same logical saddle that has no row finds nothing
            MCHECK(SaddleManager::getSaddleAppearanceForLogicalSaddleName(key, srows[i].capacity + 100) == 0);
            MCHECK(SaddleManager::getClientDataFilenameForLogicalSaddleName(key, -srows[i].capacity - 1) == 0);
        }
        MCHECK(SaddleManager::getSaddleAppearanceForLogicalSaddleName(TemporaryCrcString("nosuch", true), 1) == 0);
        // the empty client data filename of "dewback" is stored (an empty PersistentCrcString), not NULL
        const CrcString *const emptyCdf = SaddleManager::getClientDataFilenameForLogicalSaddleName(TemporaryCrcString("dewback", true), 1);
        MCHECK(emptyCdf && emptyCdf->getString()[0] == 0);

        // rider pose map: keyed by (saddle appearance name, seat index)
        const std::vector<RiderRow> rrows = riderRows();
        for (size_t i = 0; i < rrows.size(); ++i)
        {
            const CrcString *const pose = SaddleManager::getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(TemporaryCrcString(rrows[i].saddleAppearanceName.c_str(), true), rrows[i].seatIndex);
            MCHECK_MSG(pose && std::strcmp(pose->getString(), rrows[i].riderPose.c_str()) == 0, "rider %s/%d", rrows[i].saddleAppearanceName.c_str(), rrows[i].seatIndex);
        }
        MCHECK(SaddleManager::getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(TemporaryCrcString("appearance/saddle_bantha_1.apt", true), 1) == 0);
        MCHECK(SaddleManager::getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(TemporaryCrcString("appearance/saddle_none.apt", true), 0) == 0);

        // the vectors are sorted by their keys (CRC then bytes / name then capacity or seat): checked with an independent model
        for (int i = 0; i + 1 < SaddleManager::getLogicalSaddleEntryCount(); ++i)
            MCHECK(compareCrcStrings(SaddleManager::getLogicalSaddleEntry(i)->getAppearanceTemplateName(), SaddleManager::getLogicalSaddleEntry(i + 1)->getAppearanceTemplateName()) < 0);
        for (int i = 0; i + 1 < SaddleManager::getSaddleAppearanceEntryCount(); ++i)
        {
            const SaddleAppearanceMapEntry *a = SaddleManager::getSaddleAppearanceEntry(i), *b = SaddleManager::getSaddleAppearanceEntry(i + 1);
            const int c = compareCrcStrings(a->getLogicalSaddleName(), b->getLogicalSaddleName());
            MCHECK(c < 0 || (c == 0 && a->getSeatingCapacity() < b->getSeatingCapacity()));
        }
        for (int i = 0; i + 1 < SaddleManager::getRiderPoseEntryCount(); ++i)
        {
            const RiderPoseMapEntry *a = SaddleManager::getRiderPoseEntry(i), *b = SaddleManager::getRiderPoseEntry(i + 1);
            const int c = compareCrcStrings(a->getSaddleAppearanceName(), b->getSaddleAppearanceName());
            MCHECK(c < 0 || (c == 0 && a->getRiderSeatIndex() < b->getRiderSeatIndex()));
        }

        // the static names
        MCHECK(std::strcmp(SaddleManager::getSaddleHardpointName().getString(), "saddle") == 0 && SaddleManager::getSaddleHardpointName().getCrc() == CrcString::rawCrc("saddle"));
        MCHECK(std::strcmp(SaddleManager::getDefaultCoveringLogicalAppearanceName().getString(), "lookup/mnt_wr_default_covering") == 0);

        // remove: all entries gone, the installed flag cleared
        SaddleManager::remove();
        MCHECK(!SaddleManager::isInstalled() && SaddleManager::getLogicalSaddleEntryCount() == 0 && SaddleManager::getSaddleAppearanceEntryCount() == 0 && SaddleManager::getRiderPoseEntryCount() == 0);
        MCHECK(SaddleManager::getLogicalSaddleNameForMountAppearance(TemporaryCrcString("appearance/mnt_bantha.sat", true)) == 0);

        // an empty table installs (0 rows) and every lookup misses
        s_provider.files[kLogicalFile] = logicalTable(std::vector<LogicalRow>());
        s_provider.files[kSaddleFile] = saddleTable(std::vector<SaddleRow>());
        s_provider.files[kRiderFile] = riderTable(std::vector<RiderRow>());
        DataTableManager::remove();
        DataTableManager::install(true);
        SaddleManager::install(kLogicalFile, kSaddleFile, kRiderFile);
        MCHECK(SaddleManager::isInstalled() && SaddleManager::getLogicalSaddleEntryCount() == 0);
        MCHECK(SaddleManager::getLogicalSaddleNameForMountAppearance(TemporaryCrcString("a", true)) == 0);
        SaddleManager::remove();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    std::string fatalMessageOf(void (*fn)())
    {
        try
        {
            fn();
        }
        catch (const FatalException &e)
        {
            return e.what();
        }
        return std::string();
    }
    void installMissingTable() { SaddleManager::install("datatables/mount/not_there.iff", kSaddleFile, kRiderFile); }
    void installOldLogicalColumn()
    {
        s_provider.files["old_logical.iff"] = logicalTable(logicalRows(), "sat_name", "logical_saddle_name");
        SaddleManager::install("old_logical.iff", kSaddleFile, kRiderFile);
    }
    void installMissingRiderColumn()
    {
        std::vector<std::string> cols, types;
        cols.push_back("saddle_appearance_name"); cols.push_back("seat_index"); cols.push_back("pose");
        types.push_back("s"); types.push_back("i"); types.push_back("s");
        s_provider.files["old_rider.iff"] = dataTable(cols, types, std::vector<std::vector<std::string> >());
        SaddleManager::install(kLogicalFile, kSaddleFile, "old_rider.iff");
    }

    void testFatalPaths()
    {
        std::printf("-- fatal paths (strings)\n");
        s_provider.files[kLogicalFile] = logicalTable(logicalRows());
        s_provider.files[kSaddleFile] = saddleTable(saddleRows());
        s_provider.files[kRiderFile] = riderTable(riderRows());
        DataTableManager::remove();
        DataTableManager::install(true);
        const bool oldThrow = true;
        FoundationDebug::setThrowOnFatal(oldThrow);

        std::string text = fatalMessageOf(&installMissingTable);
        MCHECK_MSG(text.find("SaddleManager: failed to open data file [datatables/mount/not_there.iff].") != std::string::npos, "%s", text.c_str());
        text = fatalMessageOf(&installOldLogicalColumn);
        MCHECK_MSG(text.find("failed to find column name [sat_or_skt_name] in file [old_logical.iff].") != std::string::npos, "%s", text.c_str());
        text = fatalMessageOf(&installMissingRiderColumn);
        MCHECK_MSG(text.find("failed to find column name [rider_pose] in file [old_rider.iff].") != std::string::npos, "%s", text.c_str());
        // the tables loaded before the failing one are in memory, the installed flag stays clear
        MCHECK(!SaddleManager::isInstalled());
        SaddleManager::remove();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // mounts: a CreatureObject with a NoRender appearance named like the mount appearance
    CreatureObject *makeMount(ClientCreatureObjectTemplate *&t, const char *appearanceName, const AppearanceTemplate *&appearanceTemplate)
    {
        t = new ClientCreatureObjectTemplate("object/creature/test/shared_mount.iff");
        Object *const o = t->createObject();
        CreatureObject *const c = dynamic_cast<CreatureObject *>(o);
        if (c && appearanceName)
        {
            appearanceTemplate = makeNoRenderTemplate(appearanceName);
            c->setAppearance(appearanceTemplate->createAppearance());
        }
        return c;
    }

    void testMountSide()
    {
        std::printf("-- mount side: getSaddleAppearanceNameForMount, getRiderPose, getSaddleObjectFromMount, addRiderSaddleToMount\n");
        installSyntheticTables();
        SaddleExternals::resetHooks();
        SaddleExternals::resetUnimplementedLog();

        ClientCreatureObjectTemplate *ct = 0;
        const AppearanceTemplate *at = 0;
        CreatureObject *mount = makeMount(ct, "appearance/mnt_bantha.sat", at);
        MCHECK(mount != 0);
        if (mount)
        {
            // capacity 1 / 2 resolve to different saddle appearances and client data files; the client data filename is copied into the out parameter
            PersistentCrcString cdf;
            const CrcString *a = SaddleManager::getSaddleAppearanceNameForMount(*mount, 1, cdf);
            MCHECK(a && std::strcmp(a->getString(), "appearance/saddle_bantha_1.apt") == 0 && std::strcmp(cdf.getString(), "clientdata/mount/bantha_1.cdf") == 0);
            a = SaddleManager::getSaddleAppearanceNameForMount(*mount, 2, cdf);
            MCHECK(a && std::strcmp(a->getString(), "appearance/saddle_bantha_2.apt") == 0 && std::strcmp(cdf.getString(), "clientdata/mount/bantha_2.cdf") == 0);
            PersistentCrcString untouched("unchanged", false);
            MCHECK(SaddleManager::getSaddleAppearanceNameForMount(*mount, 5, untouched) == 0 && std::strcmp(untouched.getString(), "unchanged") == 0);   // no row: out parameter not written

            // rider poses by seat
            const CrcString *pose = SaddleManager::getRiderPoseNameForMountSeatingCapacityAndSeatIndex(*mount, 2, 1);
            MCHECK(pose && std::strcmp(pose->getString(), "ride_bantha2_pass") == 0);
            MCHECK(SaddleManager::getRiderPoseNameForMountSeatingCapacityAndSeatIndex(*mount, 1, 1) == 0);
            MCHECK(SaddleManager::getRiderPoseNameForMountSeatingCapacityAndSeatIndex(*mount, 7, 0) == 0);

            // a mount without an appearance template mapping and not skeletal: nothing (the skeleton fallback needs a SkeletalAppearanceTemplate)
            delete mount;
            delete at;
            mount = makeMount(ct, "appearance/mnt_unknown.sat", at);
            MCHECK(SaddleManager::getSaddleAppearanceNameForMount(*mount, 1, cdf) == 0);
            // the rows keyed by a skeleton template name ("skeleton/mnt_eopie.skt") match the appearance template name directly as well (the first lookup is by
            // the crc name of the appearance template whatever its class); the SkeletalAppearanceTemplate fallback needs real .sat files and is not exercised here
            delete mount;
            delete at;
            mount = makeMount(ct, "skeleton/mnt_eopie.skt", at);
            const CrcString *const eopie = SaddleManager::getSaddleAppearanceNameForMount(*mount, 1, cdf);
            MCHECK(eopie && std::strcmp(eopie->getString(), "appearance/saddle_eopie.apt") == 0 && std::strcmp(cdf.getString(), "clientdata/mount/eopie.cdf") == 0);
            // no appearance at all
            mount->setAppearance(0);
            MCHECK(mount->getAppearance() == 0 && SaddleManager::getSaddleAppearanceNameForMount(*mount, 1, cdf) == 0);
            delete mount;
            delete at;
            mount = 0;
        }
        delete ct;

        // getSaddleObjectFromMount
        installFakeHardpointHooks();
        {
            Object parent;
            MCHECK(SaddleManager::getSaddleObjectFromMount(parent) == 0);                       // no children
            FakeHardpointObject *player = new FakeHardpointObject(TemporaryCrcString("player", true));
            player->attachToObject_p(&parent, true);
            MCHECK(SaddleManager::getSaddleObjectFromMount(parent) == 0);                       // a hardpoint object with another name is not the saddle
            FakeHardpointObject *saddle = new FakeHardpointObject(TemporaryCrcString("saddle", true));
            saddle->attachToObject_p(&parent, true);
            MCHECK(SaddleManager::getSaddleObjectFromMount(parent) == saddle);
            const Object &constParent = parent;
            MCHECK(SaddleManager::getSaddleObjectFromMount(constParent) == saddle);
        }
        {
            Object parent;
            Object *plain = new Object();
            plain->attachToObject_p(&parent, true);
            MCHECK(SaddleManager::getSaddleObjectFromMount(parent) == 0);                       // a plain child object is neither
            SaddleNonHardpointObject *nonHardpoint = new SaddleNonHardpointObject();
            nonHardpoint->attachToObject_p(&parent, true);
            MCHECK(SaddleManager::getSaddleObjectFromMount(parent) == nonHardpoint);            // the vehicle saddle has no hardpoint name
        }

        // addRiderSaddleToMount on a creature that is not a vehicle: the saddle is a hardpoint object named "saddle"
        {
            const AppearanceTemplate *mountTemplate = 0;
            ClientCreatureObjectTemplate *mt = 0;
            CreatureObject *m = makeMount(mt, "appearance/mnt_bantha.sat", mountTemplate);
            fakeHardpointCreations() = 0;
            Object *const saddleObject = SaddleManager::addRiderSaddleToMount(*m);
            MCHECK(saddleObject != 0 && fakeHardpointCreations() == 1);
            if (saddleObject)
            {
                const FakeHardpointObject *const hp = dynamic_cast<const FakeHardpointObject *>(saddleObject);
                MCHECK(hp && std::strcmp(hp->getHardpointName().getString(), "saddle") == 0);
                MCHECK(saddleObject->getAppearance() && saddleObject->getAppearance()->getAppearanceTemplate());
                if (saddleObject->getAppearance() && saddleObject->getAppearance()->getAppearanceTemplate())
                    MCHECK_MSG(std::strcmp(saddleObject->getAppearance()->getAppearanceTemplate()->getCrcName().getString(), "appearance/saddle_bantha_1.msh") == 0, "[%s]", saddleObject->getAppearance()->getAppearanceTemplate()->getCrcName().getString());
                // the saddle is scaled by the reverse of the mount's scale factor (1 / 1.0), notified for rendering, and a child object of the mount
                MCHECK(saddleObject->getScale().x == 1.0f && saddleObject->getScale().y == 1.0f && saddleObject->getScale().z == 1.0f);
                MCHECK(saddleObject->hasNotification(RenderWorld::getOcclusionNotification()));
                MCHECK(m->getNumberOfChildObjects() == 1 && m->getChildObject(0) == saddleObject);
                MCHECK(SaddleManager::getSaddleObjectFromMount(*m) == saddleObject);
            }
            delete m;
            delete mountTemplate;
            delete mt;
        }
        {
            // a scaled mount: the saddle gets 1 / scale
            const AppearanceTemplate *mountTemplate = 0;
            ClientCreatureObjectTemplate *mt = 0;
            CreatureObject *m = makeMount(mt, "appearance/mnt_dewback.sat", mountTemplate);
            m->setScaleFactor(2.0f);
            Object *const saddleObject = SaddleManager::addRiderSaddleToMount(*m);
            MCHECK(saddleObject && saddleObject->getScale().x == 0.5f && saddleObject->getScale().y == 0.5f && saddleObject->getScale().z == 0.5f);
            delete m;
            delete mountTemplate;
            delete mt;
        }
        {
            // a mount without a table row: nothing is created
            const AppearanceTemplate *mountTemplate = 0;
            ClientCreatureObjectTemplate *mt = 0;
            CreatureObject *m = makeMount(mt, "appearance/mnt_unknown.sat", mountTemplate);
            fakeHardpointCreations() = 0;
            MCHECK(SaddleManager::addRiderSaddleToMount(*m) == 0 && fakeHardpointCreations() == 0 && m->getNumberOfChildObjects() == 0);
            delete m;
            delete mountTemplate;
            delete mt;
        }
        {
            // without a HardpointObject class (default hooks) the saddle cannot be attached: UNIMPLEMENTED, NULL, no leak of the appearance
            SaddleExternals::resetHooks();
            SaddleExternals::resetUnimplementedLog();
            const AppearanceTemplate *mountTemplate = 0;
            ClientCreatureObjectTemplate *mt = 0;
            CreatureObject *m = makeMount(mt, "appearance/mnt_bantha.sat", mountTemplate);
            MCHECK(SaddleManager::addRiderSaddleToMount(*m) == 0 && m->getNumberOfChildObjects() == 0);
            MCHECK(SaddleExternals::getUnimplementedCount() >= 1);
            delete m;
            delete mountTemplate;
            delete mt;
        }
        SaddleManager::remove();
        SaddleExternals::resetHooks();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // RiderSpineTransformModifier on a fake skeleton / appearance whose owner is a real Object (the hooks of the animation controllers)
    Object *g_riderOwner = 0;
    SkeletalAppearance2 *hookSkeletonAppearance(const Skeleton &) { return reinterpret_cast<SkeletalAppearance2 *>(0x2000); }
    Object *hookOwner(const SkeletalAppearance2 &) { return g_riderOwner; }

    float dot(const Vector &a, const Vector &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    void testRiderSpine()
    {
        std::printf("-- RiderSpineTransformModifier (target direction +Y), inherited modifyTransform\n");
        RiderSpineTransformModifier modifier(Vector(0.0f, 1.0f, 0.0f));
        const Vector up = modifier.getCurrentTargetDirection_w();
        MCHECK(up.x == 0.0f && up.y == 1.0f && up.z == 0.0f);
        MCHECK(modifier.getAlignedTargetDirection_l().y == 1.0f);
        AlignmentTransformModifier &asBase = modifier;
        MCHECK(asBase.getCurrentTargetDirection_w().y == 1.0f);                        // through the vtable (slot 2)
        TransformModifier *const asRoot = &modifier;
        MCHECK(dynamic_cast<RiderSpineTransformModifier *>(asRoot) == &modifier);

        AnimationControllerHooks::Hooks hooks;
        hooks.getSkeletonAppearance = &hookSkeletonAppearance;
        hooks.getAppearanceOwner = &hookOwner;
        AnimationControllerHooks::setHooks(hooks);
        const Skeleton &skeleton = *reinterpret_cast<const Skeleton *>(0x1000);
        const PersistentCrcString joint("spine", true);

        // the owner upright: the joint's +Y axis already points up -> no correction (dot 1 >= cos 1 degree)
        Object owner;
        g_riderOwner = &owner;
        Transform p2o, l2p, l2o;
        MCHECK(!modifier.modifyTransform(0.1f, skeleton, joint, p2o, l2p, l2o));

        // only the direction of the owner's local y axis in the world matters (the target is world +Y): a yaw never needs a correction, a tilt within the one degree
        // tolerance of AlignmentTransformModifier (cos 1 degree) is ignored, a bigger one is corrected
        {
            Object yawed;
            yawed.yaw_o(2.0f);
            g_riderOwner = &yawed;
            Transform a_p2o, a_l2p, a_l2o;
            MCHECK(!modifier.modifyTransform(0.1f, skeleton, joint, a_p2o, a_l2p, a_l2o));
            Object slight;
            slight.pitch_o(0.9f * 0.017453292f);
            g_riderOwner = &slight;
            MCHECK(!modifier.modifyTransform(0.1f, skeleton, joint, a_p2o, a_l2p, a_l2o));
            Object noticeable;
            noticeable.pitch_o(1.5f * 0.017453292f);
            g_riderOwner = &noticeable;
            MCHECK(modifier.modifyTransform(0.1f, skeleton, joint, a_p2o, a_l2p, a_l2o));
        }

        // the owner tilted (a rider on a mount that stands on a slope): the correction turns the joint towards world +Y, i.e. the aligned direction of the joint (+Y in
        // joint space) is closer to the world's up afterwards than before.  (The original builds the correction from the UNNORMALISED axis aligned x current -- Quaternion
        // does not normalise -- so the alignment is partial, not exact; that quirk belongs to AlignmentTransformModifier.)
        const float tilts[][2] = { { 0.3f, 0.0f }, { 0.0f, 0.5f }, { 0.4f, -0.7f }, { -1.0f, 0.2f }, { 0.05f, 0.05f }, { 1.2f, 1.1f } };
        for (size_t i = 0; i < sizeof(tilts) / sizeof(tilts[0]); ++i)
        {
            Object tilted;
            tilted.pitch_o(tilts[i][0]);
            tilted.roll_o(tilts[i][1]);
            g_riderOwner = &tilted;
            Transform in_p2o, in_l2p, out_l2o;
            const Vector aligned_l = modifier.getAlignedTargetDirection_l();
            const Vector upWorld(0.0f, 1.0f, 0.0f);
            const float before = dot(tilted.getTransform_o2w().rotate_l2p(aligned_l), upWorld);   // identity joint transforms: joint space == owner space
            const bool rotated = modifier.modifyTransform(0.1f, skeleton, joint, in_p2o, in_l2p, out_l2o);
            MCHECK(rotated);
            const Vector inWorld = tilted.getTransform_o2w().rotate_l2p(out_l2o.rotate_l2p(aligned_l));
            MCHECK_MSG(dot(inWorld, upWorld) > before, "tilt %zu: before %g after %g", i, before, dot(inWorld, upWorld));
        }
        AnimationControllerHooks::clearHooks();
        g_riderOwner = 0;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // WanderController (install, constructor, realAlter)
    float g_snapHeight = 0.0f;
    bool g_snapAvailable = false;
    int g_snapQueries = 0;
    bool hookTerrainHeight(const Vector &, float &height)
    {
        ++g_snapQueries;
        if (!g_snapAvailable)
            return false;
        height = g_snapHeight;
        return true;
    }

    // the random numbers the controller draws, read from a second generator with the same seed and combined with the formula of the original:
    //   (max - min) * (double)raw * 4.656613e-10 + min  (raw on the global generator, i.e. Random::random)
    float drawBetween(float lo, float hi)
    {
        const double range = static_cast<double>(hi) - lo;
        return static_cast<float>((static_cast<double>(Random::random()) * range) * 4.656613e-10f + lo);
    }

    void testWanderController()
    {
        std::printf("-- WanderController: install, constructor, realAlter\n");
        ConfigFile config;
        // defaults
        WanderController::install(config);
        const float rad = 3.1415927f * 0.0055555557f;
        MCHECK(std::fabs(WanderController::getMinimumYaw() - (-90.0f * rad)) < 1e-6f && std::fabs(WanderController::getMaximumYaw() - 90.0f * rad) < 1e-6f);
        MCHECK(WanderController::getMinimumSpeed() == 2.0f && WanderController::getMaximumSpeed() == 5.0f && WanderController::getMinimumTime() == 3.0f && WanderController::getMaximumTime() == 5.0f);
        MCHECK(DebugFlags::findFlag("ClientGame", "pauseWanderController") != 0);
        WanderController::remove();
        MCHECK(DebugFlags::findFlag("ClientGame", "pauseWanderController") == 0);

        // configured values ([WanderController] keys)
        ConfigFile cfg;
        cfg.loadString("[WanderController]\nminimumYaw=-30\nmaximumYaw=45\nminimumSpeed=1.5\nmaximumSpeed=3\nminimumTime=0.5\nmaximumTime=2\n", "", "test");
        WanderController::install(cfg);
        MCHECK(std::fabs(WanderController::getMinimumYaw() - (-30.0f * rad)) < 1e-6f && std::fabs(WanderController::getMaximumYaw() - 45.0f * rad) < 1e-6f);
        MCHECK(WanderController::getMinimumSpeed() == 1.5f && WanderController::getMaximumSpeed() == 3.0f && WanderController::getMinimumTime() == 0.5f && WanderController::getMaximumTime() == 2.0f);
        WanderController::remove();

        WanderController::install(cfg);
        WanderController::resetHooks();
        WanderController::hooks().getTerrainHeight = &hookTerrainHeight;
        Object owner;
        owner.setPosition_p(Vector(10.0f, 3.0f, 20.0f));
        WanderController controller(&owner);
        MCHECK(controller.getTimerExpireTime() == 0.0f && controller.getTimerTime() == 0.0f && controller.getSpeed() == 0.0f);
        MCHECK(controller.getOwner() == &owner);

        // first alter: the timer (expire 0) has expired -> a new heading, speed and expire time are drawn (in this order), the owner moves along its z axis
        Random::install(12345);
        const float yaw = drawBetween(WanderController::getMinimumYaw(), WanderController::getMaximumYaw());
        const float speed = drawBetween(WanderController::getMinimumSpeed(), WanderController::getMaximumSpeed());
        const float expire = drawBetween(WanderController::getMinimumTime(), WanderController::getMaximumTime());
        Random::install(12345);   // the same stream again for the controller
        g_snapQueries = 0;
        g_snapAvailable = false;
        const Vector before = owner.getPosition_p();
        const float result = controller.alter(0.25f);
        MCHECK(result == 0.0f);                                                          // AlterResult::cms_alterNextFrame
        MCHECK(controller.getSpeed() == speed && controller.getTimerExpireTime() == expire && controller.getTimerTime() == 0.0f);
        // heading: rotated about y by `yaw`, then moved speed * dt along the (new) local z axis
        const float expectedX = before.x + std::sin(yaw) * speed * 0.25f;
        const float expectedZ = before.z + std::cos(yaw) * speed * 0.25f;
        const Vector after = owner.getPosition_p();
        MCHECK_MSG(std::fabs(after.x - expectedX) < 1e-4f && std::fabs(after.z - expectedZ) < 1e-4f && after.y == before.y, "(%g,%g,%g) vs (%g,%g)", after.x, after.y, after.z, expectedX, expectedZ);
        MCHECK(std::fabs(owner.getObjectFrameK_w().x - std::sin(yaw)) < 1e-4f && std::fabs(owner.getObjectFrameK_w().z - std::cos(yaw)) < 1e-4f);
        // no parent cell / world cell equality is decided by the object: the snap hook is asked only when the parent cell is the world cell
        MCHECK(owner.getParentCell() != 0 && owner.getParentCell() == CellProperty::getWorldCellProperty());   // an object without a parent stands in the world cell
        MCHECK(g_snapQueries == 1);                                                                             // so the terrain is asked once per alter

        // second alter before the new expire time: no new draw, the owner keeps walking at the same speed in the same direction
        const Vector p1 = owner.getPosition_p();
        controller.alter(expire * 0.25f);
        MCHECK(controller.getSpeed() == speed && controller.getTimerExpireTime() == expire);
        const Vector p2 = owner.getPosition_p();
        const float step = speed * expire * 0.25f;
        MCHECK_MSG(std::fabs((p2.x - p1.x) - std::sin(yaw) * step) < 1e-3f && std::fabs((p2.z - p1.z) - std::cos(yaw) * step) < 1e-3f, "step");
        MCHECK(std::fabs(controller.getTimerTime() - expire * 0.25f) < 1e-6f);

        // paused (debug flag): nothing happens at all
        WanderController::setPauseWanderController(true);
        const Vector p3 = owner.getPosition_p();
        const float t3 = controller.getTimerTime();
        controller.alter(1.0f);
        MCHECK(owner.getPosition_p().x == p3.x && owner.getPosition_p().z == p3.z && controller.getTimerTime() == t3);
        WanderController::setPauseWanderController(false);

        // terrain snap: the object stands in the world cell -> the position's y is replaced by the terrain height
        {
            g_snapAvailable = true;
            g_snapHeight = 77.5f;
            controller.alter(0.01f);
            MCHECK(owner.getPosition_w().y == 77.5f);
            g_snapAvailable = false;
            const float y = owner.getPosition_w().y;
            controller.alter(0.01f);
            MCHECK(owner.getPosition_w().y == y);   // no height -> unchanged
        }
        Random::remove();
        WanderController::remove();
        WanderController::resetHooks();
    }


    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // ClientObjectTerrainModificationNotification: the order of the terrain calls and the extent flags
    std::vector<std::string> g_terrainLog;
    bool g_layerHasExtent = true;
    Rectangle2d g_layerExtent(1.0f, 2.0f, 3.0f, 4.0f);
    char g_layerStorage[8];
    char g_terrainStorage[8];
    Rectangle2d g_lastInvalidated[2];
    int g_invalidatedCount = 0;
    float g_lastRotation = -99.0f, g_lastHeight = -99.0f;
    Vector2d g_lastPosition;

    void tAdd(void *terrain, void *layer) { g_terrainLog.push_back(std::string("addLayer") + (terrain == g_terrainStorage ? "" : "?") + (layer ? "L" : "0")); }
    void tRemove(void *terrain, void *layer) { g_terrainLog.push_back(std::string("removeLayer") + (terrain == g_terrainStorage ? "" : "?") + (layer ? "L" : "0")); }
    float tHeight(void *terrain, const Vector2d &position) { g_terrainLog.push_back(terrain == g_terrainStorage ? "generateHeight" : "generateHeight?"); g_lastPosition = position; return position.x * 0.5f + position.y; }
    void tPrepare(void *) { g_terrainLog.push_back("prepareGenerator"); }
    void tInvalidate(void *, const Rectangle2d &extent) { g_terrainLog.push_back("invalidateRegion"); if (g_invalidatedCount < 2) g_lastInvalidated[g_invalidatedCount] = extent; ++g_invalidatedCount; }
    void tCalculate(void *) { g_terrainLog.push_back("calculateExtent"); }
    bool tGetExtent(const void *, Rectangle2d &extent) { if (!g_layerHasExtent) return false; extent = g_layerExtent; return true; }
    void tSetPosition(void *, const Vector2d &) { g_terrainLog.push_back("setPosition"); }
    void tSetRotation(void *, float rotation) { g_terrainLog.push_back("setRotation"); g_lastRotation = rotation; }
    void tSetHeight(void *, float height) { g_terrainLog.push_back("setHeight"); g_lastHeight = height; }

    std::string joined()
    {
        std::string r;
        for (size_t i = 0; i < g_terrainLog.size(); ++i)
            r += (i ? " " : "") + g_terrainLog[i];
        g_terrainLog.clear();
        return r;
    }

    void testTerrainModificationNotification()
    {
        std::printf("-- ClientObjectTerrainModificationNotification\n");
        ClientObjectTerrainModificationNotification::TerrainHooks &h = ClientObjectTerrainModificationNotification::terrainHooks();
        h.addLayer = &tAdd; h.removeLayer = &tRemove; h.generateHeightExpensive = &tHeight; h.prepareGenerator = &tPrepare; h.invalidateRegion = &tInvalidate;
        h.layerCalculateExtent = &tCalculate; h.layerGetExtent = &tGetExtent; h.layerSetPosition = &tSetPosition; h.layerSetRotation = &tSetRotation; h.layerSetHeight = &tSetHeight;
        ClientObjectTerrainModificationNotification::setTerrainAppearance(g_terrainStorage);
        MCHECK(ClientObjectTerrainModificationNotification::getTerrainAppearance() == g_terrainStorage);
        MCHECK(&ClientObjectTerrainModificationNotification::getInstance() == &ClientObjectTerrainModificationNotification::getInstance());
        ClientObjectTerrainModificationNotification::install();
        MCHECK(DebugFlags::findFlag("ClientGame", "reportBuildingObjectTerrainModificationNotification") != 0);
        ClientObjectTerrainModificationNotification::remove();
        MCHECK(DebugFlags::findFlag("ClientGame", "reportBuildingObjectTerrainModificationNotification") == 0);

        const ClientObjectTerrainModificationNotification &n = ClientObjectTerrainModificationNotification::getInstance();
        MCHECK(n.getPriority() == 0);
        Object object;
        object.setPosition_p(Vector(10.0f, 20.0f, 30.0f));
        object.yaw_o(0.75f);

        // the layer of a plain Object is NULL (ClientObject::getLayer is the property of client objects): the call order is what is checked
        g_layerHasExtent = true;
        g_invalidatedCount = 0;
        const int before = ClientObjectTerrainModificationNotification::getNumberOfInstances();
        n.addToWorld(object);                                                                  // addLayer, then updateTerrain(object, false, true)
        MCHECK(ClientObjectTerrainModificationNotification::getNumberOfInstances() == before + 1);
        // plain Objects are not ClientObjects: asClientObject() is NULL, layerOf() returns NULL
        MCHECK(joined() == "addLayer0 calculateExtent setPosition setRotation generateHeight setHeight prepareGenerator calculateExtent invalidateRegion");
        MCHECK(g_invalidatedCount == 1 && g_lastInvalidated[0] == g_layerExtent);               // only the new extent
        MCHECK(g_lastPosition.x == 10.0f && g_lastPosition.y == 30.0f);                          // Vector2d(x, z) of the world transform
        MCHECK(g_lastHeight == g_lastPosition.x * 0.5f + g_lastPosition.y);                       // the height comes from generateHeight_expensive
        // the heading is atan2(frameK.x, frameK.z) = the yaw (fpatan)
        MCHECK(std::fabs(g_lastRotation - 0.75f) < 1e-6f);

        object.addToWorld();                                                                   // makes isInWorld() true for the position notifications
        g_invalidatedCount = 0;
        MCHECK(n.positionChanged(object, false, Vector()));                                    // updateTerrain(object, true, true)
        MCHECK(joined() == "calculateExtent setPosition setRotation generateHeight setHeight prepareGenerator calculateExtent invalidateRegion invalidateRegion");
        MCHECK(g_invalidatedCount == 2);
        g_invalidatedCount = 0;
        MCHECK(n.positionAndRotationChanged(object, true, Vector()));                          // updateTerrain(object, true, true)
        MCHECK(g_invalidatedCount == 2);
        joined();
        g_invalidatedCount = 0;
        n.rotationChanged(object, false);                                                      // updateTerrain(object, false, false): nothing is invalidated
        MCHECK(g_invalidatedCount == 0 && joined() == "calculateExtent setPosition setRotation generateHeight setHeight prepareGenerator calculateExtent");

        g_layerHasExtent = false;                                                              // a layer without extent invalidates nothing
        n.positionChanged(object, false, Vector());
        MCHECK(g_invalidatedCount == 0);
        joined();
        g_layerHasExtent = true;

        g_invalidatedCount = 0;
        n.removeFromWorld(object);                                                             // removeLayer, then updateTerrain(object, true, false)
        MCHECK(ClientObjectTerrainModificationNotification::getNumberOfInstances() == before);
        MCHECK(joined() == "removeLayer0 calculateExtent setPosition setRotation generateHeight setHeight prepareGenerator calculateExtent invalidateRegion");
        MCHECK(g_invalidatedCount == 1);

        object.removeFromWorld();                                                              // not in the world: the position notifications do nothing
        n.positionChanged(object, false, Vector());
        n.rotationChanged(object, false);
        n.positionAndRotationChanged(object, false, Vector());
        MCHECK(joined().empty());
        ClientObjectTerrainModificationNotification::setTerrainAppearance(0);
        ClientObjectTerrainModificationNotification::resetTerrainHooks();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    unsigned char s_nrndBytes[12] = { 'F', 'O', 'R', 'M', 0, 0, 0, 4, 'N', 'R', 'N', 'D' };
    bool aptExists(const char *) { return true; }
    // ".apt" files are appearance redirectors (FORM APT / 0000 / NAME "<real appearance file>"): the redirected file name is the name of the created template
    bool aptRead(const char *path, std::vector<uint8_t> &data)
    {
        const std::string p(path);
        if (p.size() > 4 && p.compare(p.size() - 4, 4, ".apt") == 0)
        {
            std::string name = p.substr(0, p.size() - 4) + ".msh";
            std::string payload;
            cstr(payload, name);
            const std::string file = form("APT ", form("0000", chunk("NAME", payload)));
            data.assign(file.begin(), file.end());
            return true;
        }
        data.assign(s_nrndBytes, s_nrndBytes + 12);
        return true;
    }
    bool aptLogging() { return false; }
    void aptTouch(const char *) {}

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        Object::install(false);
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        IffSource::setProvider(&s_provider);
        SetupSharedUtility::install();                       // DataTableManager and the cell pools

        // slot definitions the creature install looks up ("hold_r", "hp_hold_l", "rider")
        std::string slots;
        const char *const names[] = { "hold_r", "hp_hold_l", "rider" };
        const char *const hardpoints[] = { "hold_r", "hold_l", "" };
        for (int i = 0; i < 3; ++i)
        {
            slots += names[i]; slots += '\0';
            slots += static_cast<char>(0); slots += static_cast<char>(1); slots += static_cast<char>(1);
            slots += hardpoints[i]; slots += '\0';
            slots += static_cast<char>(0); slots += static_cast<char>(0); slots += static_cast<char>(0); slots += static_cast<char>(0);
        }
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);

        static const AppearanceTemplateList::FileProvider provider = { &aptExists, &aptRead, &aptLogging, &aptTouch };
        AppearanceTemplateList::setFileProvider(&provider);
        AppearanceTemplateList::install(false, false);
        NoRenderAppearanceTemplate::install();               // the 'NRND' binding
        CreatureBuildingInstall::installCreatureBuilding();
    }
}

namespace
{
    void printReport(int, const char *text) { std::printf("   [report] %s", text); }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    FoundationDebug::setReportSink(&printReport);
    setUpEnvironment();
    testEntryClasses();
    testTables();
    testFatalPaths();
    testMountSide();
    testRiderSpine();
    testWanderController();
    testTerrainModificationNotification();
    std::printf("mount_unit_test: %d checks, %d failures\n", mounttest::checks(), mounttest::failures());
    return mounttest::failures() == 0 ? 0 : 1;
}
