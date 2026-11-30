// slots_test -- SlotIdManager, SlotDescriptor(List), ArrangementDescriptor(List), CustomizationIdManager,
//               SetupSharedObject (slot part).
//
// In-memory FORM 0006 / SLTD / ARGD / CIDM files exercising CRC ordering, case-insensitive lookup, flag and hardpoint handling,
// the combat-bone multimap, reference counting and cache behavior, the 'invalid slot' warnings, the arrangement_none default
// fallback and every Fatal path.
#include "CrcStrings.h"
#include "PerThreadData.h"
#include "Log.h"
#include "TestSupport.h"
#include "SetupSharedObject.h"
#include "ArrangementDescriptorList.h"
#include "CustomizationIdManager.h"
#include "SlotDescriptorList.h"
#include "SlotIdManager.h"
#include <algorithm>
#include <fstream>
#include <set>

using namespace iffw;

struct SlotRec { const char *name; int any, pm, ar; const char *hp; unsigned bone; int obs, exp; };

static std::string slotFile(const std::vector<SlotRec> &slots, const char *version = "0006")
{
    std::string data;
    for (size_t i = 0; i < slots.size(); ++i)
    {
        const SlotRec &s = slots[i];
        cstr(data, s.name); data += (char)s.any; data += (char)s.pm; data += (char)s.ar; cstr(data, s.hp);
        le16(data, (uint16_t)s.bone); data += (char)s.obs; data += (char)s.exp;
    }
    return form(version, chunk("DATA", data));
}

static std::string sltd(const std::vector<std::string> &names, const char *version = "0000")
{
    std::string data; for (size_t i = 0; i < names.size(); ++i) cstr(data, names[i]);
    return form("SLTD", form(version, chunk("DATA", data)));
}

static std::string argd(const std::vector<std::vector<std::string> > &arrs, const char *version = "0000")
{
    std::string kids;
    for (size_t a = 0; a < arrs.size(); ++a)
    {
        std::string d; for (size_t i = 0; i < arrs[a].size(); ++i) cstr(d, arrs[a][i]);
        kids += chunk("ARG ", d);
    }
    return form("ARGD", form(version, kids));
}

static bool warned(const std::string &needle)
{
    for (size_t i = 0; i < UtilityDiag::recordedWarnings().size(); ++i)
        if (UtilityDiag::recordedWarnings()[i].find(needle) != std::string::npos) return true;
    return false;
}

static void testSynthetic()
{
    printf("-- synthetic slot / arrangement / customization tests\n");
    UtilityDiag::setRecording(true);
    LayeredProvider prov;
    IffSource::setProvider(&prov);

    std::vector<SlotRec> slots = {
        {"Hold_Right", 1, 1, 1, "hold_r", 0x0001, 0, 1},
        {"hold_left", 0, 1, 1, "hold_l", 0x0002 | 0x0100, 1, 0},
        {"Chest2", 1, 0, 0, "", 0x0000, 0, 0},
        {"datapad", 0, 0, 0, "", 0x8000, 0, 0},
        {"BACK", 0, 1, 1, "back", 0x0100, 1, 1},
    };
    prov.files["abstract/slot/slot_definition/slot_definitions.iff"] = slotFile(slots);
    prov.files["abstract/slot/slot_definition/oldver.iff"] = slotFile(slots, "0005");

    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    CHECK(SlotIdManager::isInstalled() && SlotIdManager::getSlotCount() == 5, "install, 5 slots");

    // order is the CrcString order: crc of the normalized (lower-case) name, then strcmp
    std::vector<std::pair<std::pair<uint32_t, std::string>, int> > want;
    for (size_t i = 0; i < slots.size(); ++i) { CrcName n(slots[i].name); want.push_back(std::make_pair(std::make_pair(n.getCrc(), std::string(n.getString())), (int)i)); }
    std::sort(want.begin(), want.end());
    for (size_t i = 0; i < want.size(); ++i)
    {
        const SlotId id = SlotIdManager::getSlotIdByIndex((int)i);
        CHECK(std::string(SlotIdManager::getSlotName(id).getString()) == want[i].first.second, "sorted slot %u = %s", (unsigned)i, want[i].first.second.c_str());
        const SlotRec &r = slots[(size_t)want[i].second];
        CHECK(SlotIdManager::findSlotId(std::string(r.name)) == id, "findSlotId round trip %s", r.name);
        CHECK(SlotIdManager::isSlotPlayerModifiable(id) == (r.pm != 0) && SlotIdManager::isSlotAppearanceRelated(id) == (r.ar != 0), "flags %s", r.name);
        CHECK(SlotIdManager::getSlotObserveWithParent(id) == (r.obs != 0) && SlotIdManager::getSlotExposeWithParent(id) == (r.exp != 0), "observe/expose %s", r.name);
        CHECK(std::string(SlotIdManager::getSlotHardpointName(id).getString()) == r.hp, "hardpoint %s", r.name);
        CHECK(SlotIdManager::getSlotCombatBone(id) == r.bone, "bone %s", r.name);
    }
    CHECK(SlotIdManager::findSlotId(std::string("HOLD_RIGHT")) == SlotIdManager::findSlotId(std::string("hold_right")), "lookup is case-insensitive (name normalization)");
    CHECK(SlotIdManager::findSlotId(std::string("nothing")) == SlotId::invalid, "unknown slot -> SlotId::invalid");
    CHECK(SlotIdManager::findSlotId(CrcName("hold_left")) != SlotId::invalid, "CrcName overload");
    CHECK(SlotIdManager::getSlotName(SlotId::invalid).getString()[0] == 0 && !SlotIdManager::isSlotPlayerModifiable(SlotId::invalid) &&
          !SlotIdManager::isSlotAppearanceRelated(SlotId::invalid) && SlotIdManager::getSlotHardpointName(SlotId::invalid).getString()[0] == 0 &&
          !SlotIdManager::getSlotObserveWithParent(SlotId::invalid) && !SlotIdManager::getSlotExposeWithParent(SlotId::invalid), "invalid id -> defaults");
    CHECK_FATAL(SlotIdManager::getSlotName(SlotId(99)), "out of range");
    CHECK_FATAL(SlotIdManager::getSlotIdByIndex(5), "out of range");
    const SlotIdManager::AnythingSlotVector &any = SlotIdManager::getSlotsThatHoldAnything();
    CHECK(any.size() == 2 && any[0] == "Hold_Right" && any[1] == "Chest2", "slots that hold anything keep file order and raw names");
    std::vector<SlotId> bs;
    SlotIdManager::findSlotIdsForCombatBone(0x0100, bs);
    CHECK(bs.size() == 2, "two slots use bone 0x0100 (multimap, one entry per set bit)");
    bs.clear(); SlotIdManager::findSlotIdsForCombatBone(0x8000, bs);
    CHECK(bs.size() == 1 && SlotIdManager::getSlotName(bs[0]).getString() == std::string("datapad"), "bone 0x8000");
    bs.clear(); SlotIdManager::findSlotIdsForCombatBone(0x0004, bs);
    CHECK(bs.empty(), "bone without slots");
    bs.clear(); SlotIdManager::findSlotIdsForCombatBone(0x0003, bs);
    CHECK(bs.empty(), "only single-bit keys exist in the map");

    // descriptors
    SlotDescriptorList::install();
    ArrangementDescriptorList::install();
    prov.files["abstract/slot/descriptor/a.iff"] = sltd({"hold_right", "Hold_Left", "bogus_slot", "BACK"});
    prov.files["abstract/slot/descriptor/ver1.iff"] = sltd({"back"}, "0001");
    UtilityDiag::resetRecorded();
    const SlotDescriptor *d = SlotDescriptorList::fetch(std::string("abstract/slot/descriptor/a.iff"));
    CHECK(d != nullptr && d->getSlots().size() == 3 && d->getReferenceCount() == 1, "descriptor loaded, invalid slot dropped, refcount 1");
    CHECK(warned("SlotDescriptor [abstract/slot/descriptor/a.iff] specified invalid slot [bogus_slot], ignoring"), "invalid slot warning text");
    if (d && d->getSlots().size() == 3)
    {
        CHECK(d->getSlots()[0] == SlotIdManager::findSlotId(std::string("hold_right")) && d->getSlots()[1] == SlotIdManager::findSlotId(std::string("hold_left")) &&
              d->getSlots()[2] == SlotIdManager::findSlotId(std::string("back")), "slots in file order");
    }
    const SlotDescriptor *d2 = SlotDescriptorList::fetch(std::string("ABSTRACT/slot/descriptor/a.iff"));
    CHECK(d2 == d && d->getReferenceCount() == 2 && SlotDescriptorList::getCachedCount() == 1, "cache hit returns the same object, name normalization applies");
    d2->release();
    CHECK(d->getReferenceCount() == 1 && SlotDescriptorList::getCachedCount() == 1, "release keeps it tracked");
    d->release();
    CHECK(SlotDescriptorList::getCachedCount() == 0, "last release stops tracking and destroys");
    UtilityDiag::resetRecorded();
    CHECK(SlotDescriptorList::fetch(std::string("abstract/slot/descriptor/missing.iff")) == nullptr && warned("specified SlotDescriptor file [abstract/slot/descriptor/missing.iff] does not exist"), "missing descriptor -> warning + NULL");
    UtilityDiag::resetRecorded();
    const SlotDescriptor *v1 = SlotDescriptorList::fetch(std::string("abstract/slot/descriptor/ver1.iff"));
    CHECK(v1 && v1->getSlots().empty() && warned("unsupported version [0001]"), "unknown SLTD version: empty descriptor (no Fatal in the binary)");
    if (v1) v1->release();

    // arrangements
    prov.files["abstract/slot/arrangement/x.iff"] = argd({{"hold_right"}, {"hold_left", "BACK"}, {"bogus"}, {}});
    prov.files["abstract/slot/arrangement/badver.iff"] = argd({{"back"}}, "0003");
    UtilityDiag::resetRecorded();
    const ArrangementDescriptor *a = ArrangementDescriptorList::fetch(std::string("abstract/slot/arrangement/x.iff"));
    CHECK(a != nullptr && a->getArrangementCount() == 4 && a->getReferenceCount() == 1, "arrangement loaded: 4 arrangements");
    CHECK(warned("ArrangementDescriptor [abstract/slot/arrangement/x.iff] specified invalid slot name [bogus], ignoring"), "invalid slot name warning text");
    if (a && a->getArrangementCount() == 4)
    {
        CHECK(a->getArrangement(0).size() == 1 && a->getArrangement(1).size() == 2 && a->getArrangement(2).empty() && a->getArrangement(3).empty(), "arrangement contents (all-invalid and empty ARG chunks are kept)");
        CHECK(a->getArrangement(1)[1] == SlotIdManager::findSlotId(std::string("back")), "slot order inside an arrangement");
        CHECK_FATAL(a->getArrangement(4), "out of range");
    }
    CHECK(ArrangementDescriptorList::fetch(std::string("abstract/slot/arrangement/x.iff")) == a && a->getReferenceCount() == 2, "arrangement cache hit");
    a->release(); a->release();
    CHECK(ArrangementDescriptorList::getCachedCount() == 0, "arrangement released");
    CHECK_FATAL(ArrangementDescriptorList::fetch(std::string("abstract/slot/arrangement/badver.iff")), "unsupported ArrangementDescriptor version [0003]");

    // default fallback
    UtilityDiag::resetRecorded();
    CHECK(ArrangementDescriptorList::fetch(std::string("abstract/slot/arrangement/absent.iff")) == nullptr, "missing + no default present -> NULL");
    CHECK(warned("ArrangementDescriptor file [abstract/slot/arrangement/absent.iff] does not exist, using default") &&
          warned("default ArrangementDescriptor [arrangement/arrangement_none.iff] could not be loaded, returning NULL ArrangementDescriptor"), "both warnings");
    prov.files["arrangement/arrangement_none.iff"] = argd({{}});
    UtilityDiag::resetRecorded();
    const ArrangementDescriptor *f1 = ArrangementDescriptorList::fetch(std::string("abstract/slot/arrangement/absent.iff"));
    CHECK(f1 != nullptr && std::string(f1->getName().getString()) == "arrangement/arrangement_none.iff" && f1->getArrangementCount() == 1, "missing file falls back to the default descriptor");
    CHECK(warned("does not exist, using default"), "fallback warning");
    const ArrangementDescriptor *f2 = ArrangementDescriptorList::fetch(std::string("arrangement/arrangement_none.iff"));
    CHECK(f2 == f1 && f1->getReferenceCount() == 2, "default is cached and counted");
    f1->release(); f2->release();
    CHECK(ArrangementDescriptorList::getDefaultFilename().getString() == std::string("arrangement/arrangement_none.iff"), "default path");

    // SetupSharedObject slot part + customization ids
    ArrangementDescriptorList::remove(); SlotDescriptorList::remove(); SlotIdManager::remove();
    CHECK(!SlotIdManager::isInstalled() && SlotIdManager::getSlotCount() == 0, "SlotIdManager::remove");
    CHECK_FATAL(SlotIdManager::install("abstract/slot/slot_definition/oldver.iff", true), "unsupported SlotIdManager file format [0005]");

    // hardpoint names are dropped when not requested (server style install)
    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", false);
    CHECK(SlotIdManager::getSlotHardpointName(SlotIdManager::findSlotId(std::string("hold_right"))).getString()[0] == 0, "loadHardpointNameData=false -> empty hardpoint names");
    CHECK(SlotIdManager::isSlotAppearanceRelated(SlotIdManager::findSlotId(std::string("hold_right"))), "...but flags are kept");
    SlotIdManager::remove();

    // CIDM
    {
        std::string data;
        le16(data, 1); cstr(data, "/private/Index_Color_1");
        le16(data, 2); cstr(data, "/shared_owner/blend1");
        le16(data, 3); cstr(data, "/shared_owner/blend2");
        prov.files["customization/customization_id_manager.iff"] = form("CIDM", form("0001", chunk("DATA", data)));
        std::string data2; le16(data2, 1); cstr(data2, "a"); le16(data2, 3); cstr(data2, "b");
        prov.files["customization/gap.iff"] = form("CIDM", form("0001", chunk("DATA", data2)));
        std::string data3; le16(data3, 1); cstr(data3, "a"); le16(data3, 2); cstr(data3, "A");
        prov.files["customization/dup.iff"] = form("CIDM", form("0001", chunk("DATA", data3)));
        std::string data4; for (int i = 1; i <= 128; ++i) { le16(data4, (uint16_t)i); char b[16]; sprintf(b, "v%d", i); cstr(data4, b); }
        prov.files["customization/big.iff"] = form("CIDM", form("0001", chunk("DATA", data4)));
        prov.files["customization/ver.iff"] = form("CIDM", form("0002", chunk("DATA", data)));

        CHECK_FATAL(CustomizationIdManager::install("customization/missing.iff"), "could not load initialization data file [customization/missing.iff]");
        CHECK_FATAL(CustomizationIdManager::install("customization/gap.iff"), "non-consecutive ids listed: expecting [2], found [3] for [b]");
        CustomizationIdManager::remove();
        CHECK_FATAL(CustomizationIdManager::install("customization/dup.iff"), "failed to insert variable name [A], id [2]");
        CustomizationIdManager::remove();
        CHECK_FATAL(CustomizationIdManager::install("customization/big.iff"), "exceeded limit of supported customization variable IDs [128] for variable [v128]");
        CustomizationIdManager::remove();
        CHECK_FATAL(CustomizationIdManager::install("customization/ver.iff"), "unsupported data file version [0002]");
        CustomizationIdManager::remove();

        SetupSharedObject::SlotData sd;
        sd.setUseSlotIdManager(true);
        sd.setUseCustomizationIdManager();
        CHECK(sd.slotDefinitionFile == "abstract/slot/slot_definition/slot_definitions.iff" && sd.customizationIdManagerFile == "customization/customization_id_manager.iff", "SetupSharedObject default paths");
        UtilityDiag::resetRecorded();
        SetupSharedObject::installSlotsAndCustomization(sd);
        CHECK(SlotIdManager::isInstalled() && SlotDescriptorList::isInstalled() && ArrangementDescriptorList::isInstalled() && CustomizationIdManager::isInstalled(), "SetupSharedObject installs all four managers");
        CHECK(UtilityDiag::recordedUnimplemented().empty(), "SetupSharedObject (slot part) logs nothing: the other steps of are SetupSharedObjectCore's");

        int id = 0; std::string n; char buf[8];
        CHECK(CustomizationIdManager::getCount() == 3, "3 ids");
        CHECK(CustomizationIdManager::mapStringToId("/private/index_color_1", id) && id == 1, "name -> id (case-insensitive)");
        CHECK(CustomizationIdManager::mapStringToId("/SHARED_OWNER/BLEND2", id) && id == 3, "upper-case lookup");
        CHECK(!CustomizationIdManager::mapStringToId("/nope", id), "unknown name");
        CHECK(CustomizationIdManager::mapIdToString(2, n) && n == "shared_owner/blend1", "id -> name (stored normalized: leading slash dropped)");
        CHECK(!CustomizationIdManager::mapIdToString(0, n) && !CustomizationIdManager::mapIdToString(4, n) && !CustomizationIdManager::mapIdToString(-1, n), "ids are 1-based; out of range -> false");
        CHECK(CustomizationIdManager::mapIdToString(3, buf, (int)sizeof(buf)) && std::string(buf) == "shared_", "buffer variant truncates and NUL terminates");
        CHECK(!CustomizationIdManager::mapIdToString(9, buf, (int)sizeof(buf)), "buffer variant out of range");
        SetupSharedObject::removeSlotsAndCustomization();
        CHECK(!SlotIdManager::isInstalled() && !CustomizationIdManager::isInstalled(), "removeSlotsAndCustomization");
    }
    IffSource::setProvider(nullptr);
    UtilityDiag::setRecording(false);
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);   // UtilityDiag::fatal forwards to Fatal(): make it throw FatalException
    PerThreadData::install();                 // ExitChain (used by PersistentCrcString::install) lives in the per-thread data
    PersistentCrcString::install();           // name pools used by the CrcString based keys
    Log::setEchoToStderr(false);
    testSynthetic();
    printf("slots_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
