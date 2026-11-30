// stategraph_unit_test -- behavioural tests of the animation state graph library on SYNTHETIC .ash / .lat files.
//
// The files are produced by StateGraphSynth.h from structured specifications written independently of the loaders (the spec is the oracle).
#include "AnimationAction.h"
#include "AnimationActionGroup.h"
#include "AnimationEnvironment.h"
#include "AnimationState.h"
#include "AnimationStateHierarchyTemplate.h"
#include "AnimationStateHierarchyTemplateList.h"
#include "AnimationStateLink.h"
#include "AnimationStateNameIdManager.h"
#include "AnimationStatePath.h"
#include "AnimationTrackId.h"
#include "CompressedQuaternion.h"
#include "EditableAnimationActionGroup.h"
#include "EditableAnimationState.h"
#include "EditableAnimationStateHierarchyTemplate.h"
#include "EditableAnimationStateLink.h"
#include "EditableBasicAnimationAction.h"
#include "EditableMovementAnimationAction.h"
#include "ExitChain.h"
#include "IffWriter.h"
#include "KeyframeSkeletalAnimationTemplate.h"
#include "Log.h"
#include "LogicalAnimationTableTemplate.h"
#include "LogicalAnimationTableTemplateList.h"
#include "PerThreadData.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "SkeletalAnimationTemplate.h"
#include "StateGraphSynth.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_THROWS(expr, text) do { ++g_checks; bool threw = false; std::string what; try { expr; } catch (const SkeletalAnimationError &e) { threw = true; what = e.what(); } \
    if (!threw || what.find(text) == std::string::npos) { ++g_failures; std::printf("FAIL %s:%d  expected SkeletalAnimationError containing \"%s\" from %s (got \"%s\")\n", __FILE__, __LINE__, text, #expr, what.c_str()); } } while (0)

// AnimationEnvironment is the real class of src/client/skeletalAnimation/animation; the isMoving query belongs to the animation controller
// library, so the test answers it from its own table of "moving" environments
static std::set<const AnimationEnvironment *> g_movingEnvironments;
static void setMoving(const AnimationEnvironment &env, bool moving)
{
    if (moving)
        g_movingEnvironments.insert(&env);
    else
        g_movingEnvironments.erase(&env);
}
static bool testIsMoving(const AnimationEnvironment &env) { return g_movingEnvironments.count(&env) != 0; }

using namespace StateSynth;

// ---------------------------------------------------------------------------------------------------------------- file reader over a map
static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end()) return false;
    bytes = it->second;
    return true;
}

static bool crcOrderLess(const std::string &a, const std::string &b)
{
    return PersistentCrcString(a.c_str(), true) < PersistentCrcString(b.c_str(), true);
}

static ActionSpec basic(const std::string &name, const std::string &logical, bool hide = false, bool add = false)
{
    ActionSpec a;
    a.name = name; a.logical = logical; a.hide = hide; a.add = add;
    return a;
}

static ActionSpec movement(const std::string &name, const std::string &stillLogical, const std::string &moveLogical, bool moveAdd = false)
{
    ActionSpec a;
    a.name = name; a.logical = stillLogical; a.movement = true;
    a.speedName = ""; a.speedLogical = moveLogical; a.speedAdd = moveAdd; a.speedHide = true;
    return a;
}

static void sortActions(std::vector<ActionSpec> &v)
{
    std::sort(v.begin(), v.end(), [](const ActionSpec &a, const ActionSpec &b) { return crcOrderLess(a.name, b.name); });
}

static void sortStates(std::vector<StateSpec> &v)
{
    std::sort(v.begin(), v.end(), [](const StateSpec &a, const StateSpec &b) { return crcOrderLess(a.name, b.name); });
}

// a hierarchy with every feature; logical names (all lower case because the loaders lower-case them)
static AshSpec makeSpec(int version)
{
    AshSpec s;
    s.version = version;
    s.logicalNames = { "stand_loop", "walk_loop", "run_loop", "turn_left", "salute", "wave", "default_loop" };
    std::sort(s.logicalNames.begin(), s.logicalNames.end(), crcOrderLess);   // the name table must be CRC ordered for lookupLogicalAnimationIndex
    s.hasLans = true;

    GroupSpec g0;
    g0.name = "emotes";
    g0.actions = { basic("salute", "salute", false, true), basic("wave", "wave") };
    if (version >= 1)
        g0.actions.push_back(movement("flourish", "wave", "salute", true));
    sortActions(g0.actions);
    GroupSpec g1;
    g1.name = "combat";
    g1.actions = { basic("swing", "turn_left", true, false) };
    s.groups = { g0, g1 };
    std::sort(s.groups.begin(), s.groups.end(), [](const GroupSpec &a, const GroupSpec &b) { return crcOrderLess(a.name, b.name); });
    s.hasAgps = true;

    StateSpec root;
    root.name = "root";
    root.logical = "default_loop";
    root.hasLoca = true;

    StateSpec standing;
    standing.name = "standing";
    standing.logical = "stand_loop";
    standing.hasLoca = true;
    standing.hasActs = true;
    standing.actions = { basic("idle", "stand_loop"), basic("taunt", "wave", true, true) };
    if (version >= 1)
        standing.actions.push_back(movement("go", "stand_loop", "walk_loop", true));
    sortActions(standing.actions);
    standing.hasGranted = true;
    standing.granted = { 0, 1 };
    standing.hasDenied = true;
    standing.denied = { 1 };
    standing.hasLnks = true;
    LinkSpec l0; l0.path = { "root", "walking" }; l0.play = true; l0.logical = "turn_left";
    LinkSpec l1; l1.path = { "root" }; l1.play = false; l1.logical = "";
    standing.links = { l0, l1 };
    if (version >= 2)
    {
        LinkSpec l2; l2.path = { "root", "running", "sprinting" }; l2.play = false; l2.logical = "";
        standing.links.push_back(l2);
    }
    standing.hasChld = true;
    StateSpec crouch;
    crouch.name = "crouch";
    crouch.logical = "stand_loop";
    StateSpec lying;
    lying.name = "lying";
    lying.logical = version >= 2 ? "" : "walk_loop";
    standing.children = { crouch, lying };
    sortStates(standing.children);

    StateSpec walking;
    walking.name = "walking";
    walking.logical = "walk_loop";
    walking.hasActs = true;
    walking.actions = { basic("stumble", "turn_left") };
    StateSpec running;
    running.name = "running";
    running.logical = "run_loop";
    running.hasChld = true;
    StateSpec sprinting;
    sprinting.name = "sprinting";
    sprinting.logical = "run_loop";
    running.children = { sprinting };

    root.hasChld = true;
    root.children = { standing, walking, running };
    sortStates(root.children);
    s.root = root;
    return s;
}

// ---------------------------------------------------------------------------------------------------------------- comparison of a loaded state with its spec
static std::string pathString(const AnimationStatePath &p) { return p.getPathString(); }

static void checkAction(const AnimationAction &action, const ActionSpec &spec, AnimationEnvironment &env)
{
    CHECK(std::strcmp(action.getName().getString(), spec.name.c_str()) == 0);
    if (!spec.movement)
    {
        CHECK(std::strcmp(action.getLogicalAnimationName(env).getString(), spec.logical.c_str()) == 0);
        CHECK(action.shouldHideHeldItem(env) == spec.hide);
        CHECK(action.shouldApplyAnimationAsAdd(env) == spec.add);
    }
    else
    {
        CHECK(dynamic_cast<const EditableMovementAnimationAction *>(&action) != nullptr);
        setMoving(env, false);
        CHECK(std::strcmp(action.getLogicalAnimationName(env).getString(), spec.logical.c_str()) == 0);
        CHECK(action.shouldHideHeldItem(env) == spec.hide);
        CHECK(action.shouldApplyAnimationAsAdd(env) == spec.add);
        setMoving(env, true);
        CHECK(std::strcmp(action.getLogicalAnimationName(env).getString(), spec.speedLogical.c_str()) == 0);
        CHECK(action.shouldHideHeldItem(env) == spec.speedHide);
        CHECK(action.shouldApplyAnimationAsAdd(env) == spec.speedAdd);
        setMoving(env, false);
    }
}

static void checkState(const AnimationState &state, const StateSpec &spec, const std::string &path, int version, AnimationEnvironment &env)
{
    CHECK(pathString(state.getStatePath()) == path);
    CHECK(std::strcmp(AnimationStateNameIdManager::getNameString(state.getStateNameId()).getString(), spec.name.c_str()) == 0);
    CHECK(std::strcmp(state.getLogicalAnimationName().getString(), spec.logical.c_str()) == 0);

    CHECK(state.getActionCount() == static_cast<int>(spec.actions.size()));
    for (int i = 0; i < state.getActionCount(); ++i)
        checkAction(state.getConstAction(i), spec.actions[static_cast<size_t>(i)], env);

    CHECK(state.getGrantedActionGroupCount() == static_cast<int>(spec.granted.size()));
    for (int i = 0; i < state.getGrantedActionGroupCount(); ++i)
        CHECK(state.getGrantedActionGroupIndex(i) == spec.granted[static_cast<size_t>(i)]);
    CHECK(state.getDeniedActionGroupCount() == static_cast<int>(spec.denied.size()));
    for (int i = 0; i < state.getDeniedActionGroupCount(); ++i)
        CHECK(state.getDeniedActionGroupIndex(i) == spec.denied[static_cast<size_t>(i)]);

    CHECK(state.getLinkCount() == static_cast<int>(spec.links.size()));
    for (int i = 0; i < state.getLinkCount(); ++i)
    {
        const AnimationStateLink &link = state.getConstLink(i);
        const LinkSpec &l = spec.links[static_cast<size_t>(i)];
        std::string expectPath;
        std::vector<std::string> names = l.path;
        if (version < 2 && !l.path.empty() && l.path[0] != "root")
            names.insert(names.begin(), "root");
        if (l.path.empty())
            names = { "root" };
        for (size_t p = 0; p < names.size(); ++p)
            expectPath += (p ? "." : "") + names[p];
        CHECK(pathString(link.getDestinationPath()) == expectPath);
        CHECK(link.hasTransitionLogicalAnimation() == l.play);
        CHECK(std::strcmp(link.getTransitionLogicalAnimationName().getString(), l.play ? l.logical.c_str() : "") == 0);
    }

    CHECK(state.getChildStateCount() == static_cast<int>(spec.children.size()));
    for (int i = 0; i < state.getChildStateCount(); ++i)
    {
        const AnimationState &child = state.getConstChildState(i);
        CHECK(child.getConstParentState() == &state);
        int index = -1;
        CHECK(state.lookupChildStateIndex(child.getStateNameId(), index) && index == i);
        CHECK(state.getConstChildState(child.getStateNameId()) == &child);
        checkState(child, spec.children[static_cast<size_t>(i)], path + "." + spec.children[static_cast<size_t>(i)].name, version, env);
    }
}

static void checkAsh(const AnimationStateHierarchyTemplate &ash, const AshSpec &spec)
{
    AnimationEnvironment env;
    CHECK(ash.getAnimationActionGroupCount() == static_cast<int>(spec.groups.size()));
    for (int i = 0; i < ash.getAnimationActionGroupCount(); ++i)
    {
        const AnimationActionGroup &group = ash.getConstAnimationActionGroup(i);
        const GroupSpec &g = spec.groups[static_cast<size_t>(i)];
        CHECK(std::strcmp(group.getName().getString(), g.name.c_str()) == 0);
        int index = -1;
        CHECK(ash.lookupAnimationActionGroupIndex(group.getName(), index) && index == i);
        CHECK(group.getActionCount() == static_cast<int>(g.actions.size()));
        for (int a = 0; a < group.getActionCount(); ++a)
        {
            checkAction(group.getConstAction(a), g.actions[static_cast<size_t>(a)], env);
            const AnimationAction *found = group.findConstActionByName(group.getConstAction(a).getName());
            CHECK(found == &group.getConstAction(a));
        }
        CHECK(group.findConstActionByName(CrcLowerString("no_such_action")) == nullptr);
    }
    int none = 7;
    CHECK(!ash.lookupAnimationActionGroupIndex(CrcLowerString("no_such_group"), none) && none == -1);

    if (spec.version < 2)
    {
        CHECK(ash.getLogicalAnimationCount() == static_cast<int>(spec.logicalNames.size()));
        for (int i = 0; i < ash.getLogicalAnimationCount(); ++i)
        {
            CHECK(std::strcmp(ash.getLogicalAnimationName(i).getString(), spec.logicalNames[static_cast<size_t>(i)].c_str()) == 0);
            int index = -1;
            CHECK(ash.lookupLogicalAnimationIndex(ash.getLogicalAnimationName(i), index) && index == i);
        }
        CHECK(!ash.lookupLogicalAnimationIndex(CrcLowerString("nope"), none) && none == -1);
    }
    else
    {
        CHECK(ash.getLogicalAnimationCount() == 0);
    }
    checkState(*ash.getConstRootAnimationState(), spec.root, "root", spec.version, env);
}

// ---------------------------------------------------------------------------------------------------------------- tests
static void testNameIds()
{
    const AnimationStateNameId &root = AnimationStateNameIdManager::getRootId();
    CHECK(root.isValid() && root.getId() == 0);
    CHECK(std::strcmp(AnimationStateNameIdManager::getNameString(root).getString(), "root") == 0);

    const AnimationStateNameId a = AnimationStateNameIdManager::createId(CrcLowerString("Alpha"));
    const AnimationStateNameId b = AnimationStateNameIdManager::createId(CrcLowerString("beta"));
    const AnimationStateNameId a2 = AnimationStateNameIdManager::createId(CrcLowerString("ALPHA"));
    const AnimationStateNameId r2 = AnimationStateNameIdManager::createId(CrcLowerString("Root"));
    CHECK(a.getId() == 1 && b.getId() == 2);         // dense, in order of first submission
    CHECK(a2 == a && a2 != b);                       // case-insensitive, stable
    CHECK(r2 == root);
    CHECK(std::strcmp(AnimationStateNameIdManager::getNameString(a).getString(), "alpha") == 0);
    CHECK(AnimationStateNameIdManager::getNameString(AnimationStateNameId()).isEmpty());
    CHECK(!AnimationStateNameId().isValid() && AnimationStateNameId().getId() == -1);
    CHECK(AnimationTrackId() == AnimationTrackId::cms_invalid && AnimationTrackId::cms_invalid.getTrackIdValue() == -1);
    CHECK(sizeof(AnimationStateNameId) == 4 && sizeof(AnimationTrackId) == 4);

    // many names: ids stay dense and the by-index lookup returns the submitted (lower-cased) string
    for (int i = 0; i < 300; ++i)
    {
        const std::string n = "name" + std::to_string((i * 7919) % 1000);
        const AnimationStateNameId id = AnimationStateNameIdManager::createId(CrcLowerString(n.c_str()));
        CHECK(std::strcmp(AnimationStateNameIdManager::getNameString(id).getString(), n.c_str()) == 0);
        CHECK(AnimationStateNameIdManager::createId(CrcLowerString(n.c_str())) == id);
    }
}

static void testStatePath()
{
    const AnimationStateNameId root = AnimationStateNameIdManager::getRootId();
    const AnimationStateNameId a = AnimationStateNameIdManager::createId(CrcLowerString("pa"));
    const AnimationStateNameId b = AnimationStateNameIdManager::createId(CrcLowerString("pb"));
    const AnimationStateNameId c = AnimationStateNameIdManager::createId(CrcLowerString("pc"));
    AnimationStatePath p1, p2, p3;
    CHECK(p1.getPathLength() == 0 && p1.getPathString().empty());
    p1.appendState(root); p1.appendState(a); p1.appendState(b);
    p2.appendState(root); p2.appendState(a); p2.appendState(c);
    CHECK(p1.getPathLength() == 3);
    CHECK(p1.getPathString() == "root.pa.pb" && p1.getPathString(2) == "root.pa" && p1.getPathString(0).empty() && p1.getPathString(99) == "root.pa.pb");
    // getPathString clamps the length with an unsigned comparison: a negative length is larger than every path, so the whole path is returned
    CHECK(p1.getPathString(-1) == "root.pa.pb");
    CHECK(AnimationStatePath::getCommonPathLength(p1, p2) == 2 && AnimationStatePath::getCommonPathLength(p2, p1) == 2);
    CHECK(AnimationStatePath::getCommonPathLength(p1, p3) == 0);
    CHECK(p1.hasState(a) && !p1.hasState(c));
    CHECK(p1 != p2);
    p1.copyTo(p3);
    CHECK(p3 == p1 && p3.getPathLength() == 3 && p3.getState(2) == b);
    CHECK(p1.isEqualTo(p2, 2) == false);              // length 3 != 2
    AnimationStatePath p4;
    p4.appendState(root); p4.appendState(a);
    CHECK(p4.isEqualTo(p1, 2));                       // equal to the first two entries of p1
    CHECK(!p4.isEqualTo(p2, 3));                      // length differs
    CHECK(!p4.isEqualTo(p1, 3));
    p3.removeLastState();
    CHECK(p3 == p4);
    p3.clearPath();
    CHECK(p3.getPathLength() == 0);
    const int before = FoundationDebug::getWarningCount();
    p3.removeLastState();                              // warns, no crash
    CHECK(FoundationDebug::getWarningCount() == before + 1);
    CHECK_THROWS(p1.getState(5), "out of range");
}

static void testAshRoundTrips()
{
    for (int version = 0; version <= 2; ++version)
    {
        const AshSpec spec = makeSpec(version);
        const std::vector<uint8_t> bytes = buildAsh(spec);
        Iff iff(bytes);
        EditableAnimationStateHierarchyTemplate *ash = new EditableAnimationStateHierarchyTemplate(PersistentCrcString("unit.ash", true), iff);
        ash->fetch();
        CHECK(std::strcmp(ash->getName().getString(), "unit.ash") == 0);
        CHECK(ash->getReferenceCount() == 1);
        checkAsh(*ash, spec);

        // getConstAnimationState(path)
        AnimationStatePath path;
        path.appendState(AnimationStateNameIdManager::getRootId());
        CHECK(ash->getConstAnimationState(path) == ash->getConstRootAnimationState());
        path.appendState(AnimationStateNameIdManager::createId(CrcLowerString("standing")));
        const AnimationState *standing = ash->getConstAnimationState(path);
        CHECK(standing && std::strcmp(standing->getLogicalAnimationName().getString(), "stand_loop") == 0);
        path.appendState(AnimationStateNameIdManager::createId(CrcLowerString("crouch")));
        const AnimationState *crouch = ash->getConstAnimationState(path);
        CHECK(crouch && crouch->getConstParentState() == standing);
        CHECK(ash->getConstAnimationState(path, 2) == standing && ash->getConstAnimationState(path, 1) == ash->getConstRootAnimationState());
        path.appendState(AnimationStateNameIdManager::createId(CrcLowerString("nonexistent")));
        CHECK(ash->getConstAnimationState(path) == nullptr);
        AnimationStatePath longer;
        longer.appendState(AnimationStateNameIdManager::getRootId());
        longer.appendState(AnimationStateNameIdManager::createId(CrcLowerString("nonexistent")));
        longer.appendState(AnimationStateNameIdManager::createId(CrcLowerString("standing")));
        CHECK(ash->getConstAnimationState(longer) == nullptr);       // a null state stops the walk

        // AnimationState helpers
        const AnimationAction *idle = standing->getConstActionByName(CrcLowerString("idle"));
        CHECK(idle && std::strcmp(idle->getName().getString(), "idle") == 0);
        CHECK(standing->getConstActionByName(CrcLowerString("nonexistent")) == nullptr);
        AnimationStatePath target;
        target.appendState(AnimationStateNameIdManager::getRootId());
        target.appendState(AnimationStateNameIdManager::createId(CrcLowerString("walking")));
        CHECK(standing->getConstLink(target, 2) != nullptr && standing->getConstLink(target, 2) == &standing->getConstLink(0));
        CHECK(standing->getConstLink(target, 1) == &standing->getConstLink(1));    // the link to "root" alone
        CHECK(standing->getConstLink(target, 3) == nullptr);

        // referenced logical animation names: state loops, action animations, link animations
        CrcLowerStringSet names;
        ash->addReferencedLogicalAnimationNames(names);
        std::set<std::string> have;
        for (CrcLowerStringSet::const_iterator it = names.begin(); it != names.end(); ++it)
            have.insert(it->getString());
        std::set<std::string> want = { "default_loop", "stand_loop", "walk_loop", "run_loop", "turn_left", "wave" }   /* group actions are not part of the state tree */;
        CHECK(have == want);

        ash->release();    // refcount 1 -> 0: deleted
    }
}

static std::vector<uint8_t> kfatBytes(uint64_t seed)
{
    Synth::Rng rng(seed);
    return Synth::buildKfat0003(Synth::randomKfat(rng, 4));
}

static void testAshWrite()
{
    // version 0002 specification in canonical form: the writer reproduces the bytes of the specification exactly
    {
        const AshSpec spec = makeSpec(2);
        const std::vector<uint8_t> bytes = buildAsh(spec);
        Iff iff(bytes);
        EditableAnimationStateHierarchyTemplate ash(PersistentCrcString("write.ash", true), iff);
        IffWriter writer;
        ash.write(writer);
        CHECK(writer.isBalanced());
        CHECK(writer.data() == bytes);
        // the file variant writes the same bytes
        const char *path = "stategraph_unit_write.ash";
        CHECK(ash.write(path));
        std::vector<uint8_t> fromFile;
        if (FILE *f = std::fopen(path, "rb"))
        {
            uint8_t buffer[4096];
            size_t n;
            while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) fromFile.insert(fromFile.end(), buffer, buffer + n);
            std::fclose(f);
            std::remove(path);
        }
        CHECK(fromFile == bytes);
    }
    // older versions are converted to 0002: writing twice through a reload is stable and the reloaded object matches the original in every observable way
    for (int version = 0; version <= 1; ++version)
    {
        const AshSpec spec = makeSpec(version);
        Iff iff(buildAsh(spec));
        EditableAnimationStateHierarchyTemplate first(PersistentCrcString("conv.ash", true), iff);
        IffWriter w1;
        first.write(w1);
        Iff iff2(w1.data());
        EditableAnimationStateHierarchyTemplate second(PersistentCrcString("conv.ash", true), iff2);
        IffWriter w2;
        second.write(w2);
        CHECK(w1.data() == w2.data());
        CHECK(second.getAnimationActionGroupCount() == first.getAnimationActionGroupCount());
        CHECK(second.getConstRootAnimationState()->getChildStateCount() == first.getConstRootAnimationState()->getChildStateCount());
    }
    // an unordered child list is sorted in place by the writer (STLport introsort, name order)
    {
        EditableAnimationStateHierarchyTemplate ash;
        EditableAnimationState *root = ash.getRootState();
        const char *names[] = { "zz", "mm", "aa", "qq", "bb" };
        std::vector<EditableAnimationState *> made;
        for (size_t i = 0; i < 5; ++i)
            made.push_back(new EditableAnimationState(AnimationStateNameIdManager::createId(CrcLowerString(names[i])), ash));
        // add without sorting: the editing interface sorts on insert, so push in the order the loader would keep
        for (size_t i = 0; i < made.size(); ++i) root->addChildState(made[i]);
        IffWriter writer;
        ash.write(writer);
        CHECK(writer.isBalanced());
        for (int i = 1; i < root->getChildStateCount(); ++i)
            CHECK(root->getChildState(i - 1).getStateName() < root->getChildState(i).getStateName());
    }
    // the table writer: an empty list of writable entries (KFAT / CKAT do not support writing), the hierarchy name without the xml suffix
    {
        g_files["appearance/write.ash"] = buildAsh(makeSpec(2));
        g_files["appearance/write.lat"] = buildLat("appearance/write.ash", { LatEntrySpec{ "stand_loop", kfatBytes(5), "" } });
        const LogicalAnimationTableTemplate *lat = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/write.lat", true));
        CHECK(lat != nullptr);
        IffWriter writer;
        lat->write(writer);
        CHECK(writer.isBalanced());
        Synth::IffBuilder expected;
        expected.beginForm("LATT");
        expected.beginForm("0000");
        expected.beginChunk("INFO");
        expected.str("appearance/write.ash");
        expected.i16(0);
        expected.endChunk();
        expected.endForm();
        expected.endForm();
        CHECK(writer.data() == expected.bytes());
        lat->release();
    }
}

static void testAshErrors()
{
    AshSpec spec = makeSpec(2);
    std::vector<uint8_t> bytes = buildAsh(spec);

    // unknown version
    {
        std::vector<uint8_t> b = bytes;
        // FORM ASHT <size> then FORM <size> "0002": the version tag sits at offset 12 + 8 + 4 = 20
        CHECK(std::memcmp(&b[20], "0002", 4) == 0);
        std::memcpy(&b[20], "0003", 4);
        Iff iff(b);
        CHECK_THROWS(EditableAnimationStateHierarchyTemplate(PersistentCrcString("bad.ash", true), iff), "ASH file format version [0003] is unsupported.");
    }
    // not an ASHT
    {
        std::vector<uint8_t> b = bytes;
        std::memcpy(&b[8], "ASHX", 4);
        Iff iff(b);
        CHECK_THROWS(EditableAnimationStateHierarchyTemplate(PersistentCrcString("bad.ash", true), iff), "expected FORM");
    }
    // unknown action type in a state
    {
        AshSpec s = makeSpec(2);
        s.root.children[0].hasActs = true;
        s.root.children[0].actions = { basic("zzz", "wave") };
        std::vector<uint8_t> b = buildAsh(s);
        // turn the ACTN chunk tag of that action into JUNK
        for (size_t i = 0; i + 4 < b.size(); ++i)
            if (std::memcmp(&b[i], "ACTN", 4) == 0) { /* patch only the last occurrence below */ }
        size_t last = 0;
        for (size_t i = 0; i + 4 < b.size(); ++i)
            if (std::memcmp(&b[i], "ACTN", 4) == 0 && b.size() > i + 16 && std::memcmp(&b[i + 8], "zzz", 3) == 0) last = i;
        CHECK(last != 0);
        std::memcpy(&b[last], "JUNK", 4);
        Iff iff(b);
        CHECK_THROWS(EditableAnimationStateHierarchyTemplate(PersistentCrcString("bad.ash", true), iff), "Unsupported action type [JUNK]");
    }
    // unsupported format versions of the sub loaders
    {
        PersistentCrcString n("x.ash", true);
        Iff empty(Synth::IffBuilder().bytes());
        EditableAnimationStateHierarchyTemplate *dummy = new EditableAnimationStateHierarchyTemplate();
        CHECK_THROWS(EditableBasicAnimationAction(*dummy, empty, 7), "EditableBasicAnimationAction: unsupported version [7].");
        CHECK_THROWS(EditableMovementAnimationAction(*dummy, empty, 0), "EditableMovementAnimationAction: unsupported version [0].");
        CHECK_THROWS(EditableAnimationActionGroup(*dummy, empty, 5), "EditableAnimationActionGroup version [5] unsupported.");
        CHECK_THROWS(EditableAnimationStateLink(*dummy, empty, 9), "EditableAnimationStateLink: unsupported version [9].");
        CHECK_THROWS(EditableAnimationState(*dummy, empty, 3), "EditableAnimationState: unsupported format version [3].");
        delete dummy;
    }
    // a logical animation index outside the LANS table (versions 0/1)
    {
        AshSpec s = makeSpec(1);
        s.root.logical = "does_not_exist";       // writer writes index -1
        Iff iff(buildAsh(s));
        CHECK_THROWS(EditableAnimationStateHierarchyTemplate(PersistentCrcString("bad.ash", true), iff), "out of range");
    }
    // a state name must fit the 1024 byte buffer of the STAT loaders (char buffer[1024]); 1023 characters load
    {
        AshSpec s = makeSpec(2);
        s.root.children[0].name = std::string(1023, 'n');
        Iff fits(buildAsh(s));
        EditableAnimationStateHierarchyTemplate ok(PersistentCrcString("long.ash", true), fits);
        CHECK(ok.getConstRootAnimationState()->getChildStateCount() == static_cast<int>(s.root.children.size()));
        s.root.children[0].name = std::string(1024, 'n');
        Iff tooLong(buildAsh(s));
        CHECK_THROWS(EditableAnimationStateHierarchyTemplate(PersistentCrcString("long.ash", true), tooLong), "does not fit the 1024 byte buffer");
    }
    // bytes left over in the STAT INFO chunk are an error in this (strict) loader
    {
        AshSpec s = makeSpec(2);
        std::vector<uint8_t> b = buildAsh(s);
        // append one byte to the root INFO chunk by growing the chunk, its form and the outer forms (all size fields are big endian)
        size_t stat = 0;
        for (size_t i = 0; i + 8 < b.size(); ++i)
            if (std::memcmp(&b[i], "STAT", 4) == 0 && std::memcmp(&b[i + 4], "INFO", 4) == 0) { stat = i; break; }
        CHECK(stat != 0);
        // layout: ... FORM <size> STAT INFO <size> ...: the STAT tag is the form type; the chunk size field is at stat + 8
        const size_t chunkSizeAt = stat + 8;
        const uint32_t chunkSize = (uint32_t(b[chunkSizeAt]) << 24) | (uint32_t(b[chunkSizeAt + 1]) << 16) | (uint32_t(b[chunkSizeAt + 2]) << 8) | b[chunkSizeAt + 3];
        b.insert(b.begin() + static_cast<long>(chunkSizeAt + 4 + chunkSize), 0x55);
        auto bump = [&](size_t at) { uint32_t v = (uint32_t(b[at]) << 24) | (uint32_t(b[at + 1]) << 16) | (uint32_t(b[at + 2]) << 8) | b[at + 3]; ++v;
                                      b[at] = uint8_t(v >> 24); b[at + 1] = uint8_t(v >> 16); b[at + 2] = uint8_t(v >> 8); b[at + 3] = uint8_t(v); };
        bump(chunkSizeAt);
        bump(stat - 4);                       // FORM STAT size
        for (size_t i = 0; i + 8 < stat; ++i)
            if (std::memcmp(&b[i], "FORM", 4) == 0 && (std::memcmp(&b[i + 8], "0002", 4) == 0 || std::memcmp(&b[i + 8], "ASHT", 4) == 0))
                bump(i + 4);
        Iff iff(b);
        CHECK_THROWS(EditableAnimationStateHierarchyTemplate(PersistentCrcString("bad.ash", true), iff), "unconsumed bytes");
    }
}

static void testTemplateList()
{
    const AshSpec spec = makeSpec(2);
    g_files["anim/list_test.ash"] = buildAsh(spec);

    CHECK(AnimationStateHierarchyTemplateList::getTemplateCount() == 0);
    const PersistentCrcString name("anim/list_test.ash", true);
    const AnimationStateHierarchyTemplate *a = AnimationStateHierarchyTemplateList::fetch(name);
    CHECK(a && a->getReferenceCount() == 1 && AnimationStateHierarchyTemplateList::getTemplateCount() == 1);
    const AnimationStateHierarchyTemplate *b = AnimationStateHierarchyTemplateList::fetch(PersistentCrcString("ANIM\\list_test.ash", true));    // same normalised name
    CHECK(b == a && a->getReferenceCount() == 2);
    checkAsh(*a, spec);
    b->release();
    CHECK(a->getReferenceCount() == 1 && AnimationStateHierarchyTemplateList::getTemplateCount() == 1);
    a->release();
    CHECK(AnimationStateHierarchyTemplateList::getTemplateCount() == 0);

    // a second load creates a fresh object
    const AnimationStateHierarchyTemplate *c = AnimationStateHierarchyTemplateList::fetch(name);
    CHECK(c && c->getReferenceCount() == 1);
    c->release();

    // missing file
    CHECK_THROWS(AnimationStateHierarchyTemplateList::fetch(PersistentCrcString("anim/missing.ash", true)), "cannot open");
    // an existing .xml sibling means the XML loader (unsupported) runs first, like the original
    g_files["anim/list_test2.ash"] = buildAsh(spec);
    g_files["anim/list_test2.ash.xml"] = std::vector<uint8_t>(10, 'x');
    CHECK_THROWS(AnimationStateHierarchyTemplateList::fetch(PersistentCrcString("anim/list_test2.ash", true)), "UNIMPLEMENTED");
    // asking for the .xml explicitly without the file is fatal
    CHECK_THROWS(AnimationStateHierarchyTemplateList::fetch(PersistentCrcString("anim/nothing.xml", true)), "caller tried to open XML ASH file");
    CHECK(AnimationStateHierarchyTemplateList::getTemplateCount() == 0);
}

static void testEditing()
{
    EditableAnimationStateHierarchyTemplate ash;      // the empty hierarchy: only the root state
    CHECK(ash.getConstRootAnimationState() != nullptr);
    CHECK(AnimationStateNameIdManager::getNameString(ash.getConstRootAnimationState()->getStateNameId()).getString() == std::string("root"));
    CHECK(ash.getAnimationActionGroupCount() == 0 && ash.getLogicalAnimationCount() == 0);
    int idx;
    CHECK(!ash.lookupLogicalAnimationIndex(CrcLowerString("x"), idx) && idx == -1);

    // groups: kept sorted, duplicates refused with a warning, delete removes
    EditableAnimationActionGroup *g1 = new EditableAnimationActionGroup(ash);
    EditableAnimationActionGroup *g2 = new EditableAnimationActionGroup(ash);
    CHECK(std::string(g1->getName().getString()).find("action_group") == 0 && g1->getName() != g2->getName());
    const std::string n1 = g1->getName().getString(), n2 = g2->getName().getString();
    ash.addAnimationActionGroup(g1);
    ash.addAnimationActionGroup(g2);
    CHECK(ash.getAnimationActionGroupCount() == 2);
    CHECK((ash.getConstAnimationActionGroup(0).getName() < ash.getConstAnimationActionGroup(1).getName()));
    int warnings = FoundationDebug::getWarningCount();
    EditableAnimationActionGroup *dup = new EditableAnimationActionGroup(ash);
    dup->setName(CrcLowerString(n1.c_str()));
    ash.addAnimationActionGroup(dup);
    CHECK(FoundationDebug::getWarningCount() == warnings + 1 && ash.getAnimationActionGroupCount() == 2);
    delete dup;
    ash.deleteAnimationActionGroup(CrcLowerString(n1.c_str()));       // removes, does not delete
    CHECK(ash.getAnimationActionGroupCount() == 1);
    delete g1;
    warnings = FoundationDebug::getWarningCount();
    ash.deleteAnimationActionGroup(CrcLowerString("nope"));
    CHECK(FoundationDebug::getWarningCount() == warnings + 1);
    (void)n2;

    // actions in a group: sorted by name CRC, duplicates refused
    EditableAnimationActionGroup *g = &ash.getAnimationActionGroup(0);
    EditableBasicAnimationAction *a1 = new EditableBasicAnimationAction(CrcLowerString("alpha"), ash);
    EditableBasicAnimationAction *a2 = new EditableBasicAnimationAction(CrcLowerString("beta"), ash);
    EditableBasicAnimationAction *a3 = new EditableBasicAnimationAction(CrcLowerString(""), ash);        // generated "action<N>"
    CHECK(std::string(a3->getName().getString()).find("action") == 0 && std::strcmp(a3->getLogicalAnimationName(*(AnimationEnvironment *)nullptr).getString(), "default") == 0);
    g->addAction(a1); g->addAction(a2); g->addAction(a3);
    CHECK(g->getActionCount() == 3);
    for (int i = 1; i < g->getActionCount(); ++i)
        CHECK(g->getConstAction(i - 1).getName() < g->getConstAction(i).getName());
    warnings = FoundationDebug::getWarningCount();
    EditableBasicAnimationAction *dupAction = new EditableBasicAnimationAction(CrcLowerString("alpha"), ash);
    g->addAction(dupAction);
    CHECK(FoundationDebug::getWarningCount() == warnings + 1 && g->getActionCount() == 3);
    g->removeAction(dupAction);                                          // same name as a1: removes the first match (a1)
    CHECK(g->getActionCount() == 2 && g->findConstActionByName(CrcLowerString("alpha")) == nullptr);
    delete dupAction;
    delete a1;
    warnings = FoundationDebug::getWarningCount();
    EditableBasicAnimationAction *stray = new EditableBasicAnimationAction(CrcLowerString("stray"), ash);
    g->removeAction(stray);
    CHECK(FoundationDebug::getWarningCount() == warnings + 1);
    delete stray;
    a2->setLogicalAnimationName(CrcLowerString("walk"));
    a2->setShouldHideHeldItem(true);
    a2->setShouldApplyAnimationAsAdd(true);
    AnimationEnvironment env;
    CHECK(std::strcmp(a2->getLogicalAnimationName(env).getString(), "walk") == 0 && a2->shouldHideHeldItem(env) && a2->shouldApplyAnimationAsAdd(env));
    CrcLowerStringSet refs;
    g->getAction(0).addReferencedLogicalAnimationNames(refs);
    g->getAction(1).addReferencedLogicalAnimationNames(refs);
    CHECK(refs.size() == 2);                                              // "walk" and "default"

    // states
    EditableAnimationState *root = ash.getRootState();
    EditableAnimationState *zeta = new EditableAnimationState(AnimationStateNameIdManager::createId(CrcLowerString("zeta")), ash);
    EditableAnimationState *eta = new EditableAnimationState(AnimationStateNameIdManager::createId(CrcLowerString("eta")), ash);
    root->addChildState(zeta);
    root->addChildState(eta);
    CHECK(root->getChildStateCount() == 2 && zeta->getParentState() == root && eta->getParentState() == root);
    CHECK((root->getChildState(0).getStateName() < root->getChildState(1).getStateName()));
    CHECK(zeta->getStatePath().getPathString() == "root.zeta");
    int ci = -1;
    CHECK(root->lookupChildStateIndex(eta->getStateNameId(), ci) && &root->getChildState(ci) == eta);
    CHECK(!root->lookupChildStateIndex(AnimationStateNameIdManager::createId(CrcLowerString("missing")), ci) && ci == -1);
    root->removeChildState(zeta);
    CHECK(root->getChildStateCount() == 1 && zeta->getParentState() == nullptr);
    warnings = FoundationDebug::getWarningCount();
    root->removeChildState(zeta);
    CHECK(FoundationDebug::getWarningCount() == warnings + 1);
    delete zeta;

    // state actions are kept sorted in strcmp order
    EditableBasicAnimationAction *sa1 = new EditableBasicAnimationAction(CrcLowerString("zebra"), ash);
    EditableBasicAnimationAction *sa2 = new EditableBasicAnimationAction(CrcLowerString("apple"), ash);
    eta->addAction(sa1);
    eta->addAction(sa2);
    CHECK(eta->getActionCount() == 2 && std::strcmp(eta->getConstAction(0).getName().getString(), "apple") == 0);
    eta->removeAction(sa2);
    CHECK(eta->getActionCount() == 1);
    warnings = FoundationDebug::getWarningCount();
    eta->removeAction(sa2);
    CHECK(FoundationDebug::getWarningCount() == warnings + 1);
    delete sa2;

    // granted / denied group indices
    eta->addGrantedActionGroupIndex(3);
    eta->addGrantedActionGroupIndex(3);       // duplicate: warns
    eta->addDeniedActionGroupIndex(3);        // granted: warns
    eta->addDeniedActionGroupIndex(4);
    eta->addGrantedActionGroupIndex(4);       // denied: warns
    CHECK(eta->getGrantedActionGroupCount() == 1 && eta->getDeniedActionGroupCount() == 1);
    CHECK(FoundationDebug::getWarningCount() >= warnings + 4);
    eta->deleteGrantedActionGroupIndex(3);
    eta->deleteDeniedActionGroupIndex(4);
    CHECK(eta->getGrantedActionGroupCount() == 0 && eta->getDeniedActionGroupCount() == 0);
    warnings = FoundationDebug::getWarningCount();
    eta->deleteGrantedActionGroupIndex(3);
    eta->deleteDeniedActionGroupIndex(4);
    CHECK(FoundationDebug::getWarningCount() == warnings + 2);

    // links
    EditableAnimationStateLink *link = new EditableAnimationStateLink(ash);
    AnimationStatePath dest;
    dest.appendState(AnimationStateNameIdManager::getRootId());
    dest.appendState(eta->getStateNameId());
    link->setDestinationPath(dest);
    CHECK(!link->hasTransitionLogicalAnimation());
    link->setTransitionLogicalAnimationName(CrcLowerString("slide"));
    CHECK(link->hasTransitionLogicalAnimation() && std::strcmp(link->getTransitionLogicalAnimationName().getString(), "slide") == 0);
    eta->addLink(link);
    CHECK(eta->getLinkCount() == 1 && &eta->getLink(0) == link && link->getDestinationPath() == dest);
    eta->removeLink(link);
    CHECK(eta->getLinkCount() == 0);
    warnings = FoundationDebug::getWarningCount();
    eta->removeLink(link);
    CHECK(FoundationDebug::getWarningCount() == warnings + 1);
    delete link;
    eta->setLogicalAnimationName(PersistentCrcString("loop", true));
    CHECK(std::strcmp(eta->getLogicalAnimationName().getString(), "loop") == 0);
    root->removeAllChildStates();
    CHECK(root->getChildStateCount() == 0);
}

static void testMovementAction()
{
    EditableAnimationStateHierarchyTemplate ash;
    EditableMovementAnimationAction *m = new EditableMovementAnimationAction(CrcLowerString("go"), ash);
    m->getZeroSpeedAction().setLogicalAnimationName(CrcLowerString("still"));
    m->getSpeedAction().setLogicalAnimationName(CrcLowerString("moving"));
    m->getSpeedAction().setShouldApplyAnimationAsAdd(true);
    CHECK(std::strcmp(m->getName().getString(), "go") == 0 && std::string(m->getSpeedAction().getName().getString()).find("action") == 0);   // an empty name is replaced by "action<N>"
    AnimationEnvironment env;
    setMoving(env, false);
    CHECK(std::strcmp(m->getLogicalAnimationName(env).getString(), "still") == 0 && !m->shouldApplyAnimationAsAdd(env));
    setMoving(env, true);
    CHECK(std::strcmp(m->getLogicalAnimationName(env).getString(), "moving") == 0 && m->shouldApplyAnimationAsAdd(env));
    m->setName(CrcLowerString("renamed"));
    CHECK(std::strcmp(m->getName().getString(), "renamed") == 0 && std::strcmp(m->getSpeedAction().getName().getString(), "go") != 0);
    CrcLowerStringSet refs;
    m->addReferencedLogicalAnimationNames(refs);
    CHECK(refs.size() == 2);
    // without the controller library's query: UNIMPLEMENTED
    const EditableMovementAnimationAction::IsMovingFunction previous = EditableMovementAnimationAction::setIsMovingFunction(nullptr);
    CHECK_THROWS(m->getLogicalAnimationName(env), "UNIMPLEMENTED");
    EditableMovementAnimationAction::setIsMovingFunction(previous);
    delete m;
}


static void testLogicalAnimationTable()
{
    AshSpec ashSpec = makeSpec(2);
    g_files["appearance/test.ash"] = buildAsh(ashSpec);

    std::vector<LatEntrySpec> entries;
    LatEntrySpec e;
    e.name = "stand_loop";    e.animationForm = kfatBytes(11); entries.push_back(e);
    e.name = "Walk_Loop  ";   e.animationForm = kfatBytes(12); entries.push_back(e);        // upper case + trailing blanks: normalised by the loader
    e.name = "run_loop";      e.animationForm = kfatBytes(13); entries.push_back(e);
    g_files["appearance/test.lat"] = buildLat("appearance/test.ash", entries);

    CHECK(LogicalAnimationTableTemplateList::getTemplateCount() == 0);
    const LogicalAnimationTableTemplate *lat = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test.lat", true));
    CHECK(lat && lat->getReferenceCount() == 1);
    CHECK(std::strcmp(lat->getName().getString(), "appearance/test.lat") == 0);
    CHECK(lat->getHierarchyTemplate() != nullptr && lat->getHierarchyTemplate()->getReferenceCount() == 1);
    CHECK(AnimationStateHierarchyTemplateList::getTemplateCount() == 1);

    // 3 entries plus the appended "default" one, in CRC order
    CHECK(lat->getAnimationCount() == 4);
    for (int i = 1; i < lat->getAnimationCount(); ++i)
        CHECK(lat->getLogicalAnimationName(i - 1) < lat->getLogicalAnimationName(i));
    CHECK(lat->hasLogicalAnimationName(CrcLowerString("walk_loop")));           // lower-cased, blanks trimmed
    CHECK(lat->hasLogicalAnimationName(CrcLowerString("default")));
    CHECK(!lat->hasLogicalAnimationName(CrcLowerString("salute")));
    // the default index is the position before the sort (the original does not update it)
    CHECK(lat->getDefaultAnimationEntryIndex() == 3);

    // animation template lookup: refcount handling
    const SkeletalAnimationTemplate *walk = lat->fetchConstAnimationTemplate(CrcLowerString("walk_loop"));
    CHECK(walk != nullptr && walk->getReferenceCount() == 2);                   // the entry holds one, the fetch another
    walk->release();
    CHECK(walk->getReferenceCount() == 1);
    CHECK(lat->fetchConstAnimationTemplate(CrcLowerString("default")) == nullptr);
    CHECK(lat->fetchConstAnimationTemplate(CrcLowerString("missing")) == nullptr);
    CHECK(dynamic_cast<const KeyframeSkeletalAnimationTemplate *>(walk) != nullptr);

    // hierarchy fetch hands out a counted reference
    const AnimationStateHierarchyTemplate *ash = lat->fetchConstHierarchyTemplate();
    CHECK(ash && ash->getReferenceCount() == 2);
    ash->release();
    CHECK(lat->getProperAshReferenceName() == "appearance/test.ash");

    // caching
    const LogicalAnimationTableTemplate *again = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance\\test.lat", true));
    CHECK(again == lat && lat->getReferenceCount() == 2);
    again->release();

    // createUnspecifiedEntries: the ASH (version 2) has no name table, so nothing is added
    {
        LogicalAnimationTableTemplate *mutableLat = const_cast<LogicalAnimationTableTemplate *>(lat);
        mutableLat->createUnspecifiedEntries();
        CHECK(lat->getAnimationCount() == 4);
        // setAnimationTemplate: new name + template adds an entry (sorted), existing + null removes, existing + template replaces
        const SkeletalAnimationTemplate *stand = lat->fetchConstAnimationTemplate(CrcLowerString("stand_loop"));
        mutableLat->setAnimationTemplate(CrcLowerString("salute"), stand);
        CHECK(lat->getAnimationCount() == 5 && lat->hasLogicalAnimationName(CrcLowerString("salute")));
        CHECK(stand->getReferenceCount() == 3);              // stand_loop entry, salute entry, the fetch
        for (int i = 1; i < lat->getAnimationCount(); ++i)
            CHECK(lat->getLogicalAnimationName(i - 1) < lat->getLogicalAnimationName(i));
        mutableLat->setAnimationTemplate(CrcLowerString("salute"), nullptr);
        CHECK(lat->getAnimationCount() == 4 && !lat->hasLogicalAnimationName(CrcLowerString("salute")) && stand->getReferenceCount() == 2);
        mutableLat->setAnimationTemplate(CrcLowerString("brand_new"), nullptr);       // no entry, no template: nothing happens
        CHECK(lat->getAnimationCount() == 4);
        const SkeletalAnimationTemplate *run = lat->fetchConstAnimationTemplate(CrcLowerString("run_loop"));
        mutableLat->setAnimationTemplate(CrcLowerString("stand_loop"), run);          // replace
        CHECK(run->getReferenceCount() == 3 && stand->getReferenceCount() == 1);
        run->release();
        stand->release();
        // removeEntriesNotSpecifiedInAsh: keeps "default" and the names the ASH references (stand_loop, run_loop), drops walk_loop? (walk_loop is referenced by the ASH too)
        mutableLat->setAnimationTemplate(CrcLowerString("unreferenced"), run);
        CHECK(lat->getAnimationCount() == 5);
        mutableLat->removeEntriesNotSpecifiedInAsh();
        CHECK(lat->getAnimationCount() == 4 && !lat->hasLogicalAnimationName(CrcLowerString("unreferenced")) && lat->hasLogicalAnimationName(CrcLowerString("default")));
        mutableLat->garbageCollect();
    }

    CHECK_THROWS(lat->createAnimationController(*(AnimationEnvironment *)nullptr, *(const TransformNameMap *)nullptr, nullptr, 0, *(const AnimationStatePath *)nullptr), "UNIMPLEMENTED");

    lat->release();
    CHECK(LogicalAnimationTableTemplateList::getTemplateCount() == 0);
    CHECK(AnimationStateHierarchyTemplateList::getTemplateCount() == 0);          // the lat's hierarchy reference was released with it

    // a lat with no "default" entry in the file gets one; with one it keeps its index
    {
        std::vector<LatEntrySpec> v;
        LatEntrySpec d; d.name = "default"; d.animationForm = kfatBytes(21); v.push_back(d);
        LatEntrySpec s; s.name = "stand_loop"; s.animationForm = kfatBytes(22); v.push_back(s);
        g_files["appearance/test2.lat"] = buildLat("appearance/test.ash", v);
        const LogicalAnimationTableTemplate *l2 = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test2.lat", true));
        CHECK(l2 && l2->getAnimationCount() == 2 && l2->getDefaultAnimationEntryIndex() == 0);
        CHECK(l2->fetchConstAnimationTemplate(CrcLowerString("default")) != nullptr);
        const SkeletalAnimationTemplate *dt = l2->fetchConstAnimationTemplate(CrcLowerString("default"));
        dt->release();
        l2->release();
    }

    // a lat whose hierarchy cannot be loaded warns but loads (hierarchy null)
    {
        g_files["appearance/test3.lat"] = buildLat("appearance/does_not_exist.ash", {});
        CHECK_THROWS(LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test3.lat", true)), "cannot open");
    }
    // version / form errors
    {
        std::vector<uint8_t> bytes = buildLat("appearance/test.ash", {});
        std::vector<uint8_t> b = bytes;
        for (size_t i = 0; i + 4 < b.size(); ++i)
            if (std::memcmp(&b[i], "0000", 4) == 0) { std::memcpy(&b[i], "0001", 4); break; }
        g_files["appearance/test4.lat"] = b;
        CHECK_THROWS(LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test4.lat", true)), "unsupported LogicalAnimationTableTemplate version [0001]");
    }
    // string lengths: load_0000 reads into char buffer[2048] (every other loader uses 1024 bytes), so a 1500 character name loads intact;
    // a name that does not fit the buffer (the original overruns its stack) is a data error
    {
        const std::string longName(1500, 'q');
        std::vector<LatEntrySpec> v;
        LatEntrySpec l; l.name = longName; l.animationForm = kfatBytes(31); v.push_back(l);
        g_files["appearance/test6.lat"] = buildLat("appearance/test.ash", v);
        const LogicalAnimationTableTemplate *l6 = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test6.lat", true));
        CHECK(l6 && l6->getAnimationCount() == 2 && l6->hasLogicalAnimationName(CrcLowerString(longName.c_str())));
        if (l6)
            l6->release();
        v[0].name = std::string(2048, 'q');
        g_files["appearance/test7.lat"] = buildLat("appearance/test.ash", v);
        CHECK_THROWS(LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test7.lat", true)), "does not fit the 2048 byte buffer");
    }
    // XML sibling: the XML path (unsupported) runs first
    g_files["appearance/test5.lat"] = buildLat("appearance/test.ash", {});
    g_files["appearance/test5.lat.xml"] = std::vector<uint8_t>(4, 'x');
    CHECK_THROWS(LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/test5.lat", true)), "UNIMPLEMENTED");
    CHECK_THROWS(LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/none.xml", true)), "caller tried to open XML LAT file");
}

static void runTest(void (*test)(), const char *name)
{
    std::printf("== %s\n", name);
    try
    {
        test();
    }
    catch (const std::exception &e)
    {
        ++g_failures;
        std::printf("FAIL: %s threw: %s\n", name, e.what());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Log::setEchoToStderr(true);
    PerThreadData::install();
    PersistentCrcString::install();
    CrcLowerString::install();
    CompressedQuaternion::install();
    SkelIff::setFileReader(mapReader);
    SetupClientSkeletalAnimation::Data data;
    SetupClientSkeletalAnimation::install(data);
    SetupStateGraph::install();
    EditableMovementAnimationAction::setIsMovingFunction(testIsMoving);

    runTest(testNameIds, "testNameIds");
    runTest(testStatePath, "testStatePath");
    runTest(testAshRoundTrips, "testAshRoundTrips");
    runTest(testAshWrite, "testAshWrite");
    runTest(testAshErrors, "testAshErrors");
    runTest(testTemplateList, "testTemplateList");
    runTest(testEditing, "testEditing");
    runTest(testMovementAction, "testMovementAction");
    runTest(testLogicalAnimationTable, "testLogicalAnimationTable");

    ExitChain::quit();
    PerThreadData::remove();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
