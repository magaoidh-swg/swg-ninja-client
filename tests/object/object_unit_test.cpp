// object_unit_test.cpp -- behaviour tests of the sharedObject core.
// Expectations derive from the behaviour of the original client.
#include "TestHarness.h"

#include "AlterResult.h"
#include "AppearanceTemplate.h"
#include "Controller.h"
#include "CustomizationDataProperty.h"
#include "CrcStrings.h"
#include "Hardpoint.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "Property.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_log;

    class Recorder : public ObjectNotification
    {
    public:
        Recorder(const char *name, int priority) : m_name(name), m_priority(priority), m_continue(true) {}
        virtual int getPriority() const { return m_priority; }
        virtual void addToWorld(Object &) const { g_log.push_back(m_name + ":add"); }
        virtual void removeFromWorld(Object &) const { g_log.push_back(m_name + ":remove"); }
        virtual bool positionChanged(Object &, bool, const Vector &) const { g_log.push_back(m_name + ":pos"); return m_continue; }
        virtual void rotationChanged(Object &, bool) const { g_log.push_back(m_name + ":rot"); }
        std::string m_name;
        int m_priority;
        bool m_continue;
    };

    class Prop : public Property
    {
    public:
        Prop(PropertyId id, Object &owner, const char *name) : Property(id, owner), m_name(name) {}
        virtual ~Prop() { g_log.push_back(m_name + ":dtor"); }
        std::string m_name;
    };

    int g_controllerDeleted = 0;
    class Ctl : public Controller
    {
    public:
        Ctl(Object *o, float r) : Controller(o), m_r(r) {}
        virtual ~Ctl() { ++g_controllerDeleted; }
    protected:
        virtual float realAlter(float) { return m_r; }
    private:
        float m_r;
    };
}

static void testAlterResult()
{
    uint32_t keep, kill;
    std::memcpy(&keep, &AlterResult::cms_keepNoAlter, 4);
    std::memcpy(&kill, &AlterResult::cms_kill, 4);
    CHECK_EQ(keep, 0x7f7843b0u);   // the bit patterns of the two constants
    CHECK_EQ(kill, 0x7f7fc99eu);

    float acc = AlterResult::cms_keepNoAlter;
    AlterResult::incorporateAlterResult(acc, 2.0f);
    CHECK(acc == 2.0f);
    AlterResult::incorporateAlterResult(acc, 3.0f);
    CHECK(acc == 2.0f);
    AlterResult::incorporateAlterResult(acc, 0.5f);
    CHECK(acc == 0.5f);
    AlterResult::incorporateAlterResult(acc, AlterResult::cms_kill);
    CHECK(acc == AlterResult::cms_kill);
    AlterResult::incorporateAlterResult(acc, 0.25f);
    CHECK(acc == AlterResult::cms_kill);

    char buf[32];
    AlterResult::toString(buf, 32, 0.0f);
    CHECK_STR(buf, "next ");
    AlterResult::toString(buf, 32, AlterResult::cms_keepNoAlter);
    CHECK_STR(buf, "none ");
    AlterResult::toString(buf, 32, AlterResult::cms_kill);
    CHECK_STR(buf, "kill ");
    AlterResult::toString(buf, 32, 1.5f);
    CHECK_STR(buf, " 1.50");
}

static void testObjectBasics()
{
    Object::install(true);
    Object o;   // active, objectToWorld dirty, scale 1, identity, nothing attached
    CHECK(!o.isInWorld() && o.isActive() && !o.getKill() && !o.isAuthoritative());
    CHECK(o.getScale() == Vector(1.0f, 1.0f, 1.0f));
    CHECK(o.getPosition_p() == Vector(0.0f, 0.0f, 0.0f));
    CHECK(o.getAttachedTo() == nullptr && o.getNumberOfAttachedObjects() == 0);
    CHECK(o.getAppearance() == nullptr && o.getController() == nullptr && o.getDynamics() == nullptr);
    o.setActive(false);
    CHECK(!o.isActive());
    o.setAuthoritative(true);
    CHECK(o.isAuthoritative());
    o.setNetworkId(NetworkId(77));
    CHECK(o.getNetworkId() == NetworkId(77));
    o.setDebugName("abc");
    CHECK_STR(o.getDebugName(), "abc");
    o.setDebugName(nullptr);
    CHECK(o.getDebugName() == nullptr);
    o.kill();
    CHECK(o.getKill());
    CHECK(o.alter(0.1f) == AlterResult::cms_kill);
    Object::remove();
}

static void testHierarchy()
{
    Object::install(false);
    Object parent, child;
    Transform t;
    t.setPosition_p(Vector(10.0f, 0.0f, 0.0f));
    parent.setTransform_o2p(t);
    child.setPosition_p(Vector(1.0f, 2.0f, 3.0f));
    child.attachToObject_p(&parent, true);
    CHECK(child.getAttachedTo() == &parent && parent.getNumberOfAttachedObjects() == 1 && parent.getAttachedObject(0) == &child);
    CHECK(parent.getNumberOfChildObjects() == 1 && parent.getChildObject(0) == &child && child.getRootParent() == &parent);
    CHECK(child.getPosition_w() == Vector(11.0f, 2.0f, 3.0f));
    parent.move_p(Vector(1.0f, 0.0f, 0.0f));
    CHECK(child.getPosition_w() == Vector(12.0f, 2.0f, 3.0f));   // the cached world transform was invalidated
    child.detachFromObject(Object::DF_none);
    CHECK(child.getAttachedTo() == nullptr && parent.getNumberOfAttachedObjects() == 0);

    // lookAt_o turns the frame's K axis towards the target
    Object p;
    p.lookAt_o(Vector(0.0f, 1.0f, 1.0f));
    const Vector k = p.getObjectFrameK_p();
    CHECK(std::fabs(k.y - 0.70710678f) < 1e-4f && std::fabs(k.z - 0.70710678f) < 1e-4f);

    // 255 rotations between reorthonormalisations (inline in the original); the frame stays orthonormal
    Object r;
    for (int n = 0; n < 600; ++n)
        r.yaw_o(0.01f);
    const Vector fi = r.getObjectFrameI_p(), fj = r.getObjectFrameJ_p();
    CHECK(std::fabs(fi.magnitudeSquared() - 1.0f) < 1e-5f && std::fabs(fi.dot(fj)) < 1e-5f);
    Object::remove();
}

static void testNotificationsAndProperties()
{
    Object::install(false);
    g_log.clear();
    Recorder low("low", -5), mid("mid", 0), high("high", 9);
    {
        Object o;
        o.addNotification(high);
        o.addNotification(mid);
        o.addNotification(low);
        o.addNotification(mid);   // duplicate ignored
        o.addToWorld();
        CHECK(g_log.size() == 3 && g_log[0] == "low:add" && g_log[1] == "mid:add" && g_log[2] == "high:add");   // sorted by priority
        g_log.clear();
        o.setPosition_p(Vector(1.0f, 0.0f, 0.0f));
        CHECK(g_log.size() == 3 && g_log[0] == "low:pos");
        g_log.clear();
        mid.m_continue = false;   // a false answer stops the walk
        o.setPosition_p(Vector(2.0f, 0.0f, 0.0f));
        CHECK(g_log.size() == 2 && g_log[1] == "mid:pos");
        mid.m_continue = true;
        g_log.clear();
        o.removeFromWorld();
        CHECK(g_log.size() == 3 && g_log[0] == "high:remove" && g_log[2] == "low:remove");   // reverse order
        g_log.clear();
        o.removeNotification(mid);
        o.addToWorld();
        CHECK(g_log.size() == 2);
        o.removeFromWorld();
    }
    g_log.clear();
    {
        Object *o = new Object();
        o->addProperty(*new Prop(0x11111111u, *o, "first"));
        o->addProperty(*new Prop(0x22222222u, *o, "second"));
        CHECK(o->getProperty(0x11111111u) != nullptr && o->getProperty(0x33333333u) == nullptr);
        delete o;   // properties are deleted last to first
        CHECK(g_log.size() == 2 && g_log[0] == "second:dtor" && g_log[1] == "first:dtor");
    }
    Object::remove();
}

static void testController()
{
    Object::install(false);
    g_controllerDeleted = 0;
    {
        Object *o = new Object();
        o->setController(new Ctl(o, 4.0f));
        CHECK(o->alter(0.1f) == 4.0f);   // alter incorporates the controller's answer
        o->setController(new Ctl(o, 9.0f));
        CHECK_EQ(g_controllerDeleted, 1);   // the previous controller is deleted
        delete o;
        CHECK_EQ(g_controllerDeleted, 2);
    }
    Object::remove();
}

// AppearanceTemplate APPR loader on hand-built IFF data
namespace
{
    void be32(std::vector<uint8_t> &out, uint32_t v)
    {
        out.push_back(static_cast<uint8_t>(v >> 24));
        out.push_back(static_cast<uint8_t>(v >> 16));
        out.push_back(static_cast<uint8_t>(v >> 8));
        out.push_back(static_cast<uint8_t>(v));
    }
    std::vector<uint8_t> chunk(const char *tag, const std::vector<uint8_t> &data)
    {
        std::vector<uint8_t> out(tag, tag + 4);
        be32(out, static_cast<uint32_t>(data.size()));
        out.insert(out.end(), data.begin(), data.end());
        return out;
    }
    std::vector<uint8_t> form(const char *tag, const std::vector<std::vector<uint8_t> > &children)
    {
        std::vector<uint8_t> body(tag, tag + 4);
        for (size_t i = 0; i < children.size(); ++i)
            body.insert(body.end(), children[i].begin(), children[i].end());
        std::vector<uint8_t> out = { 'F', 'O', 'R', 'M' };
        be32(out, static_cast<uint32_t>(body.size()));
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }
    // HPNT: 12 little-endian floats (read row by row into the 3x4 matrix) followed by the NUL terminated name
    std::vector<uint8_t> hpnt(const std::string &name, float base)
    {
        std::vector<uint8_t> data;
        for (int i = 0; i < 12; ++i)
        {
            const float f = base + static_cast<float>(i);
            uint8_t b[4];
            std::memcpy(b, &f, 4);
            data.insert(data.end(), b, b + 4);
        }
        data.insert(data.end(), name.begin(), name.end());
        data.push_back(0);
        return chunk("HPNT", data);
    }
}

static void testAppearanceTemplateLoad()
{
    const std::string longName(255, 'x');   // 255 characters + NUL = 256 bytes: the largest name the original's char[256] buffer holds
    std::vector<uint8_t> florData = { 1 };
    const char floorName[] = "appearance/collision/test_floor.flr";
    florData.insert(florData.end(), floorName, floorName + sizeof(floorName));
    const std::vector<uint8_t> file =
        form("APPR", { form("0003", { form("HPTS", { hpnt("hp_b", 100.0f), hpnt("hp_a", 200.0f), hpnt(longName, 300.0f) }),
                                      form("FLOR", { chunk("DATA", florData) }) }) });

    Iff iff(file);
    AppearanceTemplate *const t = AppearanceTemplate::create("appearance/Test.apt", &iff);
    // create writes "AppearanceTemplate: %s\n" into the crash-report buffer
    CHECK_STR(AppearanceTemplate::getLastCreatedDebugText(), "AppearanceTemplate: appearance/Test.apt\n");
    CHECK_STR(t->getName(), "appearance/test.apt");   // CrcLowerString(name, true)
    CHECK_EQ(t->getHardpointCount(), 3);
    CHECK(t->getFloorName() != nullptr && std::strcmp(t->getFloorName(), floorName) == 0);   // DATA = uint8 flag + string
    CHECK(t->getExtent() == nullptr && t->getCollisionExtent() == nullptr);

    const struct { const char *name; float base; } expected[] = { { "hp_b", 100.0f }, { "hp_a", 200.0f }, { longName.c_str(), 300.0f } };
    for (size_t e = 0; e < 3; ++e)
    {
        const TemporaryCrcString key(expected[e].name, false);
        const int index = t->getHardpointIndex(key, true);
        CHECK(index >= 0);
        if (index < 0)
            continue;
        const Hardpoint &hp = t->getHardpoint(index);
        CHECK_STR(hp.getName().getString(), expected[e].name);
        bool sameTransform = true;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 4; ++column)
                sameTransform = sameTransform && hp.getTransform().matrix[row][column] == expected[e].base + static_cast<float>(row * 4 + column);
        CHECK(sameTransform);
    }
    // sorted by CrcString::operator< (the loader sorts the list at the end), which getHardpointIndex's binary search relies on
    for (int i = 1; i < t->getHardpointCount(); ++i)
        CHECK(!(t->getHardpoint(i).getName() < t->getHardpoint(i - 1).getName()));
    CHECK_EQ(t->getHardpointIndex(TemporaryCrcString("hp_missing", false), true), -1);
    delete t;

    // APPR 0001 without HPTS: enterForm('HPTS') fails quietly, no list, no floor
    const std::vector<uint8_t> file1 = form("APPR", { form("0001", {}) });
    Iff iff1(file1);
    AppearanceTemplate *const t1 = AppearanceTemplate::create("appearance/empty.apt", &iff1);
    CHECK_STR(AppearanceTemplate::getLastCreatedDebugText(), "AppearanceTemplate: appearance/empty.apt\n");
    CHECK_EQ(t1->getHardpointCount(), 0);
    CHECK(t1->getFloorName() == nullptr);
    CHECK_EQ(t1->getHardpointIndex(TemporaryCrcString("hp_a", false), true), -1);
    delete t1;
}


// CustomizationDataProperty: the property owns one reference of its owner's CustomizationData (created through the customization data
// package, here a fake with a counter), hands out one more per getCustomizationData and releases its own when it is deleted
namespace
{
    struct FakeCustomizationData
    {
        int references;
    };
    int g_customizationCreated = 0;
    int g_customizationReleased = 0;
    CustomizationData *fakeCreate(Object *)
    {
        ++g_customizationCreated;
        FakeCustomizationData *d = new FakeCustomizationData;
        d->references = 0;   // the create function returns a data with reference count 0
        return reinterpret_cast<CustomizationData *>(d);
    }
    void fakeFetch(CustomizationData *d) { ++reinterpret_cast<FakeCustomizationData *>(d)->references; }
    void fakeRelease(CustomizationData *d) { ++g_customizationReleased; --reinterpret_cast<FakeCustomizationData *>(d)->references; }
}

static void testCustomizationDataProperty()
{
    ObjectExternals::Hooks &h = ObjectExternals::hooks();
    h.customizationDataCreate = &fakeCreate;
    h.customizationDataFetch = &fakeFetch;
    h.releaseCustomizationData = &fakeRelease;
    h.fetchCustomizationDataFromProperty = [](Property *p) -> CustomizationData * { return static_cast<CustomizationDataProperty *>(p)->getCustomizationData(); };

    Object *const objectPointer = new Object();
    Object &object = *objectPointer;
    CustomizationDataProperty *const property = new CustomizationDataProperty(object);
    CHECK(property->getPropertyId() == PropertyIds::customizationDataProperty);
    CHECK(CustomizationDataProperty::getClassPropertyId() == 0xde36cb96u);
    CHECK_EQ(g_customizationCreated, 1);
    object.addProperty(*property);

    CustomizationData *const data = property->getCustomizationData();   // the caller gets a reference of its own
    FakeCustomizationData *const fake = reinterpret_cast<FakeCustomizationData *>(data);
    CHECK_EQ(fake->references, 2);                                      // the property's and the caller's
    CHECK(property->getCustomizationData() == data);
    CHECK_EQ(fake->references, 3);
    // through the object: Appearance::setOwner reaches the data with the fetch hook
    CHECK(h.fetchCustomizationDataFromProperty(object.getProperty(PropertyIds::customizationDataProperty)) == data);
    CHECK_EQ(fake->references, 4);
    h.releaseCustomizationData(data);
    h.releaseCustomizationData(data);
    h.releaseCustomizationData(data);
    CHECK_EQ(fake->references, 1);
    g_customizationReleased = 0;
    delete objectPointer;                                               // the object deletes its properties; the property drops its reference
    CHECK_EQ(g_customizationReleased, 1);
    CHECK_EQ(fake->references, 0);
    delete fake;
    ObjectExternals::resetHooks();
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    testAlterResult();
    std::printf("testAlterResult done\n");
    testObjectBasics();
    std::printf("testObjectBasics done\n");
    testHierarchy();
    std::printf("testHierarchy done\n");
    testNotificationsAndProperties();
    std::printf("testNotificationsAndProperties done\n");
    testController();
    std::printf("testController done\n");
    testAppearanceTemplateLoad();
    testCustomizationDataProperty();
    std::printf("testAppearanceTemplateLoad done\n");
    std::printf("object_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
