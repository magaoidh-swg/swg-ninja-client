// examine_unit_test -- behaviour of the examine screens (SwgCuiInventoryEquipment, SwgCuiInventoryInfo, SwgCuiExamine, the examine text and the factory registration)
// with expectations derived by hand from the behaviour of the original client.  No client install is needed.
#include "TestHarness.h"
#include "ExamineTestSupport.h"

#include "ClientObjectExternals.h"
#include "DatapadExternals.h"
#include "ClientObjectTemplate.h"
#include "CuiMediatorFactory.h"
#include "Emitter.h"
#include "ExamineMessages.h"
#include "ExamineSetup.h"
#include "ExamineText.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectAttributeManager.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "SwgCuiExamine.h"
#include "SwgCuiInventoryEquipment.h"
#include "SwgCuiInventoryInfo.h"
#include "UIMessage.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace ExamineTest;

namespace
{
    int g_frame = 0;
    int frameNumber() { return g_frame; }

    // the string tables are missing: StringId::localize gives "[table]:text"
    std::string loc(const StringId &id) { return N(id.localize()); }
    std::string ui(const char *text) { return std::string("[ui]:") + text; }

    ClientObject *makeObject(int64_t id, const char *name)
    {
        ClientObject *object = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        object->setNetworkId(NetworkId(id));
        if (name)
            object->setObjectName(W(name));
        return object;
    }

    void destroy(ClientObject *object)
    {
        NetworkIdManager::removeObject(*object);
        delete object;
    }

    bool bitsEqual(float a, float b)
    {
        uint32_t x, y;
        std::memcpy(&x, &a, 4);
        std::memcpy(&y, &b, 4);
        return x == y;
    }

    // ---------------------------------------------------------------------------------------------------------------------------- SwgCuiInventoryEquipment
    const char *const kEquipmentDoc =
        "<Page Name='top' Size='800,600'><Page Name='eq' Size='400,300'><Data Name='CodeData'/>"
        "<CuiWidget3dPaperdoll Name='CharacterViewer'/><Button Name='zoomInButton'/><Button Name='zoomOutButton'/><Button Name='leftButton'/>"
        "<Button Name='rightButton'/><Button Name='centerButton'/><Text Name='label'/></Page></Page>";

    void testEquipment()
    {
        std::printf("-- SwgCuiInventoryEquipment\n");
        UIPage *page = loadPage(kEquipmentDoc, "eq");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiInventoryEquipment *eq = new SwgCuiInventoryEquipment(*page);
        eq->fetch();
        FakePaperdoll *doll = dynamic_cast<FakePaperdoll *>(&eq->getPaperdoll()->widget());
        CHECK(doll != nullptr);
        CHECK(eq->getZoomInButton() && eq->getZoomOutButton() && eq->getLeftButton() && eq->getRightButton() && eq->getCenterButton() && eq->getLabel());
        CHECK(doll->calls.empty());                                     // the constructor only registers the widgets
        CHECK(!eq->isActive());

        // the activation un-pauses the paperdoll; the deactivation pauses it and clears the object
        eq->activate();
        CHECK(eq->isActive());
        CHECK_EQ(doll->calls.size(), static_cast<size_t>(1));
        CHECK_EQ(doll->calls[0], std::string("paused:0"));
        CHECK((doll->flags & FakePaperdoll::F_paused) == 0);

        // setObject: auto compute on, alter off, the camera box (0,0,0)..(0,1.65,1), the name in the label
        ClientObject *object = makeObject(900001, "Alpha");
        doll->calls.clear();
        eq->setObject(object);
        CHECK_EQ(doll->calls.size(), static_cast<size_t>(3));
        CHECK_EQ(doll->calls[0], std::string("autoCompute:1"));
        CHECK_EQ(doll->calls[1], std::string("alter:0"));
        CHECK_EQ(doll->calls[2], std::string("setObject"));
        CHECK(doll->object == object);
        CHECK((doll->flags & FakePaperdoll::F_autoComputeView) != 0 && doll->autoComputeByte == 1 && (doll->flags & FakePaperdoll::F_alterObject) == 0);
        CHECK(bitsEqual(doll->min.x, 0.0f) && bitsEqual(doll->min.y, 0.0f) && bitsEqual(doll->min.z, 0.0f));
        CHECK(bitsEqual(doll->max.x, 0.0f) && bitsEqual(doll->max.y, 1.65f) && bitsEqual(doll->max.z, 1.0f));
        { const uint32_t top = 0x3fd33333u; float t; std::memcpy(&t, &top, 4); CHECK(bitsEqual(doll->max.y, t)); }     // the stack constant 0x3fd33333
        CHECK_EQ(N(eq->getLabel()->GetLocalText()), std::string("Alpha"));

        // the buttons.  Zoom: target zoom +- 0.2, clamped to [0, 1], then the zoom interpolates
        doll->targetZoom = 0.5f;
        doll->calls.clear();
        eq->OnButtonPressed(eq->getZoomInButton());
        CHECK(bitsEqual(doll->targetZoom, 0.5f + 0.2f));
        CHECK_EQ(doll->calls.size(), static_cast<size_t>(2));
        CHECK_EQ(doll->calls[1], std::string("zoomInterp:1"));
        CHECK((doll->flags & FakePaperdoll::F_zoomInterpolating) != 0);
        doll->targetZoom = 0.95f;
        eq->OnButtonPressed(eq->getZoomInButton());
        CHECK(bitsEqual(doll->targetZoom, 1.0f));                      // clamped at 1
        doll->targetZoom = 0.1f;
        eq->OnButtonPressed(eq->getZoomOutButton());
        CHECK(bitsEqual(doll->targetZoom, 0.0f));                      // 0.1 - 0.2 < 0: clamped at 0
        doll->targetZoom = 0.6f;
        eq->OnButtonPressed(eq->getZoomOutButton());
        CHECK(bitsEqual(doll->targetZoom, 0.6f - 0.2f));

        // turning: yaw -+ PI/4 (the float at = 0x3f490fdb) and the rotate speed 0
        const float step = 0.785398185f;
        CHECK(bitsEqual(SwgCuiInventoryEquipment::getTurnStep(), step));
        doll->yaw = 1.0f;
        doll->rotateSpeed = 3.0f;
        doll->calls.clear();
        eq->OnButtonPressed(eq->getLeftButton());
        CHECK(bitsEqual(doll->yaw, 1.0f - step));
        CHECK(bitsEqual(doll->rotateSpeed, 0.0f));
        CHECK_EQ(doll->calls.size(), static_cast<size_t>(2));
        CHECK(doll->calls[0].compare(0, 4, "yaw:") == 0 && doll->calls[1] == "rotateSpeed:0");
        doll->rotateSpeed = 3.0f;
        eq->OnButtonPressed(eq->getRightButton());
        CHECK(bitsEqual(doll->yaw, (1.0f - step) + step));
        CHECK(bitsEqual(doll->rotateSpeed, 0.0f));

        // centre: zoom 0, interpolating, rotate speed 0, yaw PI
        doll->targetZoom = 0.8f;
        doll->yaw = 2.0f;
        doll->rotateSpeed = 4.0f;
        doll->flags = 0;
        doll->calls.clear();
        eq->OnButtonPressed(eq->getCenterButton());
        CHECK(bitsEqual(doll->targetZoom, 0.0f) && bitsEqual(doll->rotateSpeed, 0.0f) && bitsEqual(doll->yaw, 3.14159274f));
        CHECK((doll->flags & FakePaperdoll::F_zoomInterpolating) != 0);
        CHECK_EQ(doll->calls.size(), static_cast<size_t>(4));
        CHECK(doll->calls[0] == "targetZoom:0" && doll->calls[1] == "zoomInterp:1" && doll->calls[2] == "rotateSpeed:0" && doll->calls[3].compare(0, 4, "yaw:") == 0);

        // anything else does nothing
        doll->calls.clear();
        eq->OnButtonPressed(eq->getLabel());
        eq->OnButtonPressed(nullptr);
        CHECK(doll->calls.empty());

        // deactivate: paused, object cleared, label empty
        doll->calls.clear();
        eq->deactivate();
        CHECK(!eq->isActive());
        CHECK_EQ(doll->calls.size(), static_cast<size_t>(4));
        CHECK(doll->calls[0] == "paused:1" && doll->calls[1] == "autoCompute:1" && doll->calls[2] == "alter:0" && doll->calls[3] == "setObject:null");
        CHECK(doll->object == nullptr);
        CHECK(eq->getLabel()->GetLocalText().empty());
        CHECK((doll->flags & FakePaperdoll::F_paused) != 0);

        // the destructor deactivates (a no-op here) and clears the object once more
        doll->calls.clear();
        eq->setObject(object);
        eq->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        destroy(object);
    }

    // ---------------------------------------------------------------------------------------------------------------------------- the examine text
    void testExamineText()
    {
        std::printf("-- examine text\n");
        ScriptHost host;
        host.typeName = W("Type X");
        ExamineHost::setHost(&host);
        ObjectAttributeManager::install();

        ClientObject *object = makeObject(900010, "Bravo");
        const NetworkId id(900010);
        Unicode::String header = W("junk"), desc = W("junk"), attribs = W("junk");
        int frame = 0;

        // no attribute list yet: getAttributesIfNewer answers true with nothing, so the header / description are still produced
        CHECK(ExamineText::formatHeaderAndDesc(id, header, desc, attribs, false, frame));
        CHECK(attribs.empty());
        CHECK(header == W("Bravo\nType X"));                            // localized name, LF, game object type name
        CHECK(desc.empty());                                            // no description id: cleared (answers true with an empty string)

        g_frame = 10;
        ObjectAttributeManager::AttributeVector av;
        av.push_back(ObjectAttributeManager::AttributePair("\"Quality", W("7")));
        av.push_back(ObjectAttributeManager::AttributePair("\"Color", W("red")));
        ObjectAttributeManager::updateAttributes(id, av);               // stamped with frame 10
        header = W("junk");
        desc = W("junk");
        frame = 0;
        CHECK(ExamineText::formatHeaderAndDesc(id, header, desc, attribs, false, frame));
        CHECK_EQ(frame, 10);
        Unicode::String expectedAttribs;
        ObjectAttributeManager::formatAttributes(av, expectedAttribs, false);
        CHECK(attribs == expectedAttribs && !attribs.empty());
        CHECK(header == W("Bravo\nType X"));
        CHECK(desc.empty());

        // not newer than the frame already formatted: false, header and attribs are still cleared first
        CHECK(!ExamineText::formatHeaderAndDesc(id, header, desc, attribs, false, frame));
        CHECK(header.empty() && attribs.empty());

        // formatDescription uses a zero frame each time
        Unicode::String h2, d2, a2;
        CHECK(ExamineText::formatDescription(id, h2, d2, a2, false));
        CHECK(h2 == W("Bravo\nType X") && a2 == expectedAttribs);
        Unicode::String h2b, d2b, a2b;
        CHECK(ExamineText::formatDescription(id, h2b, d2b, a2b, false));        // again: still answers (frame 0 is never "older")
        CHECK(h2b == h2 && a2b == a2);

        // no object but an attribute list: the host's "unloaded" description
        ObjectAttributeManager::updateAttributes(NetworkId(900011), av);
        host.log.clear();
        Unicode::String h3 = W("x"), d3 = W("y"), a3;
        int f3 = 0;
        CHECK(!ExamineText::formatHeaderAndDesc(NetworkId(900011), h3, d3, a3, false, f3));
        CHECK_EQ(host.log.size(), static_cast<size_t>(1));
        CHECK(h3.empty() && d3 == W("y"));
        host.unloadedResult = true;
        host.unloadedHeader = W("Unloaded");
        f3 = 0;
        CHECK(ExamineText::formatHeaderAndDesc(NetworkId(900011), h3, d3, a3, false, f3));
        CHECK(h3 == W("Unloaded") && d3.empty());

        // the string ids and control strings of the player text
        CHECK_EQ(loc(ExamineText::Ids::fetchingGuild()), ui("examine_fetchingguild"));
        CHECK_EQ(ExamineText::Ids::titleLabel().getTable(), std::string("ui"));
        CHECK_EQ(ExamineText::Ids::titleLabel().getText(), std::string("examine_title"));
        CHECK_EQ(ExamineText::Ids::noBadges().getText(), std::string("examine_nobadges"));
        CHECK_EQ(ExamineText::Ids::unguilded().getText(), std::string("examine_unguilded"));
        CHECK_EQ(ExamineText::Ids::viewerTooltip().getText(), std::string("tooltip_viewer_3d_controls"));
        CHECK_EQ(N(ExamineText::labelColor()), std::string("\\#pcontrast1 "));
        CHECK_EQ(N(ExamineText::labelSeparator()), std::string("  \\>024\\#."));
        CHECK_EQ(N(ExamineText::lineEnd()), std::string("\\>000\n"));

        ObjectAttributeManager::reset();
        ExamineHost::setHost(nullptr);
        destroy(object);
    }

    // ---------------------------------------------------------------------------------------------------------------------------- SwgCuiInventoryInfo
    const char *const kInfoDoc =
        "<Page Name='top' Size='800,600'><Page Name='info' Size='300,300'><Data Name='CodeData' AutoEnableContent='true'/>"
        "<CuiWidget3dObjectListViewer Name='viewer'/><Composite Name='content' Size='200,200'/>"
        "<Text Name='label'/><Text Name='textAttribs'/><Text Name='textDesc'/></Page></Page>";
    const char *const kInfoNoViewerDoc =
        "<Page Name='top' Size='800,600'><Page Name='info' Size='300,300'><Data Name='CodeData'/>"
        "<Composite Name='content' Size='200,200'/><Text Name='label'/><Text Name='textAttribs'/><Text Name='textDesc'/></Page></Page>";

    void testInfoConstruction()
    {
        std::printf("-- SwgCuiInventoryInfo: constructor\n");
        UIPage *page = loadPage(kInfoDoc, "info");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiInventoryInfo *info = new SwgCuiInventoryInfo(*page, true);
        info->fetch();
        FakeViewer *viewer = dynamic_cast<FakeViewer *>(&info->getViewer()->widget());
        CHECK(viewer != nullptr);
        CHECK(info->getLabel() && info->getContent() && info->getTextAttribs() && info->getTextDesc());
        // the calls in the order; the pitch is read right after the first LOD bias
        CHECK_EQ(viewer->joined(),
                 std::string("lodBias:2,autoZoomOutOnly:0,zoomInWhileTurn:0,alterObjects:1,lookAtCenter:1,dragYawOk:1,paused:0,rotateSpeed:1,forceTarget:0,"
                             "transformToObj:1,lodBias:3,lodBiasOverride:1"));
        CHECK(bitsEqual(info->getDefaultCameraPitch(), viewer->pitch));
        CHECK_EQ(N(viewer->GetLocalTooltip()), loc(ExamineText::Ids::viewerTooltip()));
        CHECK_EQ(loc(ExamineText::Ids::viewerTooltip()), ui("tooltip_viewer_3d_controls"));
        CHECK(!viewer->IsDragable());
        CHECK(viewer->IsContextCapable(false) && !viewer->IsContextCapable(true));       // SetContextCapable(true, false): the alternate context
        UISize pageSize(0, 0), lineSize(0, 0);
        info->getContent()->GetScrollSizes(pageSize, lineSize);
        CHECK(pageSize.x == 100 && pageSize.y == 100 && lineSize.x == 18 && lineSize.y == 18);
        CHECK((info->getLabel()->GetFlags() & UIText::F_PreLocalized) && (info->getTextAttribs()->GetFlags() & UIText::F_PreLocalized) &&
              (info->getTextDesc()->GetFlags() & UIText::F_PreLocalized));
        CHECK(info->getLabel()->GetLocalText().empty() && info->getTextAttribs()->GetLocalText().empty() && info->getTextDesc()->GetLocalText().empty());
        CHECK(info->getAutoEnableContent());
        CHECK(!info->getContent()->IsEnabled());                        // AutoEnableContent: the content starts disabled
        CHECK(info->getObject() == nullptr);
        CHECK(!info->isUpdating() && !info->isActive());
        info->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);

        // without the (optional) viewer widget, and with alterObjects false
        UIPage *page2 = loadPage(kInfoNoViewerDoc, "info");
        CHECK(page2 != nullptr);
        if (!page2)
            return;
        SwgCuiInventoryInfo *info2 = new SwgCuiInventoryInfo(*page2, false);
        info2->fetch();
        CHECK(info2->getViewer() == nullptr);
        CHECK(!info2->getAutoEnableContent());
        CHECK(info2->getContent()->IsEnabled());
        info2->setObject(nullptr, false);                               // no viewer, nothing shown: must not crash
        info2->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testInfoObject()
    {
        std::printf("-- SwgCuiInventoryInfo: a ClientObject (the callbacks)\n");
        ScriptHost host;
        host.typeName = W("Gadget");
        ExamineHost::setHost(&host);
        ObjectAttributeManager::install();
        ObjectAttributeManager::reset();

        UIPage *page = loadPage(kInfoDoc, "info");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiInventoryInfo *info = new SwgCuiInventoryInfo(*page, false);
        info->fetch();
        FakeViewer *viewer = dynamic_cast<FakeViewer *>(&info->getViewer()->widget());
        UIText *label = info->getLabel(), *attribs = info->getTextAttribs(), *desc = info->getTextDesc();

        ClientObject *object = makeObject(900020, "Gamma");
        const NetworkId id(900020);

        // setObject(object, true): the attribute list is requested and, as nothing is cached, the texts stay empty; the viewer gets the object
        viewer->calls.clear();
        info->setObject(object, true);
        CHECK(info->getObject() == object);
        CHECK_EQ(ObjectAttributeManager::getPendingRequestCount(), static_cast<size_t>(1));
        CHECK_EQ(viewer->joined(), std::string("pitch:") + f2s(viewer->pitch) + ",forceTarget:1,setObject,rotateSpeed:1,recomputeZoom,forceTarget:0");
        CHECK(viewer->object == object);
        // nothing is cached yet: getAttributesIfNewer answers true with no list, so the name / type header is shown and the attribute list is empty
        CHECK(label->GetLocalText() == W("Gamma\nGadget") && attribs->GetLocalText().empty() && desc->GetLocalText().empty());
        CHECK(info->getContent()->IsEnabled());                         // AutoEnableContent: enabled for an object

        // the same object again: the viewer is not re-aimed (no pitch / rotate / zoom calls)
        viewer->calls.clear();
        info->setObject(object, false);
        CHECK_EQ(viewer->joined(), std::string("forceTarget:1,setObject,forceTarget:0"));

        // the attribute list arrives: AttributesChanged refreshes the pane of the shown object only
        ObjectAttributeManager::AttributeVector av;
        av.push_back(ObjectAttributeManager::AttributePair("\"Quality", W("7")));
        ObjectAttributeManager::updateAttributes(id, av);
        CHECK(attribs->GetLocalText().empty());                         // not connected before the activation
        info->activate();
        CHECK(info->isActive() && info->isUpdating());
        ObjectAttributeManager::updateAttributes(id, av);               // emits AttributesChanged(id)
        Unicode::String expectedAttribs;
        ObjectAttributeManager::formatAttributes(av, expectedAttribs, false);
        CHECK(attribs->GetLocalText() == expectedAttribs && !expectedAttribs.empty());
        CHECK(label->GetLocalText() == W("Gamma\nGadget"));
        CHECK(desc->GetLocalText().empty());

        // another object's change does nothing
        ClientObject *other = makeObject(900021, "Delta");
        attribs->SetLocalText(W("kept"));
        ObjectAttributeManager::updateAttributes(NetworkId(900021), av);
        CHECK(attribs->GetLocalText() == W("kept"));

        // update: the icon properties are compared; a change re-sets the object with a new request (no base update, no change without a difference)
        const size_t pending = ObjectAttributeManager::getPendingRequestCount();
        info->update(0.1f);
        CHECK_EQ(ObjectAttributeManager::getPendingRequestCount(), pending);       // no change: nothing
        CHECK(attribs->GetLocalText() == W("kept"));

        // selection changes of a container widget
        CuiContainerSelectionChanged::TransceiverType selection;
        info->connectToSelection(selection);
        CuiContainerSelectionChanged::Payload payload(0, other);
        selection.emitMessage(payload);
        CHECK(info->getObject() == other);                              // setObject(other, true)
        CHECK_EQ(viewer->object, static_cast<Object *>(other));
        info->disconnectFromSelection(selection);
        CuiContainerSelectionChanged::Payload payload2(0, object);
        selection.emitMessage(payload2);
        CHECK(info->getObject() == other);                              // disconnected

        // performDeactivate: the object is cleared, the callbacks are gone
        info->setObject(object, false);
        info->deactivate();
        CHECK(!info->isActive() && !info->isUpdating());
        CHECK(info->getObject() == nullptr);
        CHECK(label->GetLocalText().empty() && attribs->GetLocalText().empty());
        CHECK(!info->getContent()->IsEnabled());
        CHECK(viewer->object == nullptr);
        attribs->SetLocalText(W("kept"));
        info->setObject(object, false);
        info->setObject(nullptr, false);
        ObjectAttributeManager::updateAttributes(id, av);               // the receiver was disconnected
        CHECK(attribs->GetLocalText().empty());

        info->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        destroy(other);
        destroy(object);
        ObjectAttributeManager::reset();
        ExamineHost::setHost(nullptr);
    }

    void testInfoSpecialPaths()
    {
        std::printf("-- SwgCuiInventoryInfo: debug object, draft schematic and fake ids\n");
        ScriptHost host;
        host.typeName = W("Gadget");
        ExamineHost::setHost(&host);
        ObjectAttributeManager::install();
        ObjectAttributeManager::reset();

        UIPage *page = loadPage(kInfoNoViewerDoc, "info");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiInventoryInfo *info = new SwgCuiInventoryInfo(*page, false);
        info->fetch();
        UIText *label = info->getLabel(), *attribs = info->getTextAttribs(), *desc = info->getTextDesc();

        // an Object that is no ClientObject: its debug name and the debug info of the host (of Object +0x18)
        Object *plain = new Object();
        plain->setDebugName("plain thing");
        host.debugInfo = W("debug lines");
        host.log.clear();
        info->setObject(plain, true);
        CHECK(info->getObject() == plain);
        CHECK_EQ(host.log.size(), static_cast<size_t>(1));
        CHECK(label->GetLocalText() == W("plain thing") && attribs->GetLocalText() == W("debug lines") && desc->GetLocalText().empty());
        CHECK_EQ(ObjectAttributeManager::getPendingRequestCount(), static_cast<size_t>(0));      // the invalid id (0) is never requested
        info->setObject(nullptr, false);
        CHECK(label->GetLocalText().empty() && attribs->GetLocalText().empty());
        delete plain;

        // an object with an id of the client side range (ClientObject::isFakeNetworkId) that is not in the world: the draft schematic formatter
        ClientObject *draft = makeObject(1000000000000001LL, "Schematic");
        CHECK(ClientObject::isFakeNetworkId(draft->getNetworkId()));
        host.log.clear();
        host.draftResult = false;
        info->setObject(draft, true);
        CHECK_EQ(host.log.size(), static_cast<size_t>(1));
        CHECK(host.log[0] == "draft");
        CHECK(label->GetLocalText().empty() && attribs->GetLocalText().empty() && desc->GetLocalText().empty());      // not formatted: nothing shown
        CHECK_EQ(ObjectAttributeManager::getPendingRequestCount(), static_cast<size_t>(1));     // the id is valid, the request is made anyway
        host.draftResult = true;
        host.draftName = W("Draft Name");
        host.draftDesc = W("Draft Desc");
        host.draftAttribs = W("Draft Attribs");
        info->setObject(draft, false);
        CHECK(label->GetLocalText() == W("Draft Name") && attribs->GetLocalText() == W("Draft Attribs") && desc->GetLocalText() == W("Draft Desc"));
        info->setObject(nullptr, false);
        destroy(draft);

        // a real id is never given to the draft formatter
        ClientObject *normal = makeObject(900040, "Normal");
        host.log.clear();
        info->setObject(normal, false);
        CHECK(host.log.empty());
        info->setObject(nullptr, false);
        destroy(normal);

        info->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        ObjectAttributeManager::reset();
        ExamineHost::setHost(nullptr);
    }

    // the player text the pane builds from hand-written pieces: label colour, label, separator, value, line end
    std::string playerLine(const char *label, const std::string &value)
    {
        return std::string("\\#pcontrast1 ") + label + "  \\>024\\#." + value + "\\>000\n";
    }

    void emitGuild(int64_t id, const char *name, const char *abbrev)
    {
        GuildResponseMessage message(id, name, abbrev);
        GameMessageEnvelope envelope(message);
        MessageDispatch::Emitter emitter;
        emitter.emitMessage(envelope);
    }

    void emitBadges(int64_t id, const std::vector<uint32_t> &words)
    {
        BadgesResponseMessage message(id, words);
        GameMessageEnvelope envelope(message);
        MessageDispatch::Emitter emitter;
        emitter.emitMessage(envelope);
    }

    void testInfoMessages()
    {
        std::printf("-- SwgCuiInventoryInfo: GuildResponseMessage / BadgesResponseMessage\n");
        ScriptHost host;
        host.badgeDescriptions[3] = W("Badge Three");
        host.badgeDescriptions[35] = W("Badge Thirty-five");
        ExamineHost::setHost(&host);
        ObjectAttributeManager::install();
        ObjectAttributeManager::reset();

        UIPage *page = loadPage(kInfoNoViewerDoc, "info");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiInventoryInfo *info = new SwgCuiInventoryInfo(*page, false);
        info->fetch();
        UIText *attribs = info->getTextAttribs();
        ClientObject *object = makeObject(900050, "Zeta");

        // messages are only received while the pane is active (connects them, disconnects them)
        info->setObject(object, false);
        emitGuild(900050, "The Guild", "TG");
        CHECK(info->getGuildName().empty());
        info->activate();
        info->setObject(object, false);

        // another object's guild: ignored
        emitGuild(900099, "Other Guild", "OG");
        CHECK(info->getGuildName().empty() && info->getGuildAbbreviation().empty());
        CHECK(attribs->GetLocalText().empty());

        // the shown object's guild: name, abbreviation, and the text is rebuilt
        emitGuild(900050, "The Guild", "TG");
        CHECK(info->getGuildName() == W("The Guild") && info->getGuildAbbreviation() == W("TG"));
        CHECK_EQ(N(attribs->GetLocalText()), playerLine("[ui]:examine_title", "") + playerLine("[ui]:examine_guild", "The Guild") + playerLine("[ui]:examine_badges", ""));
        CHECK(info->getLabel()->GetLocalText().empty());                // the label is only set for a creature (dynamic_cast)

        // an empty guild name shows the "unguilded" string
        emitGuild(900050, "", "");
        CHECK(info->getGuildName() == W("[ui]:examine_unguilded") && info->getGuildAbbreviation().empty());

        // badges: exactly 15 words, the descriptions of the set bits in order, each followed by a line feed
        std::vector<uint32_t> words(15, 0);
        words[0] = 1u << 3;
        words[1] = 1u << 3;                                             // bit 35
        emitBadges(900050, words);
        CHECK(info->getBadges() == W("Badge Three\nBadge Thirty-five\n"));
        CHECK_EQ(N(attribs->GetLocalText()), playerLine("[ui]:examine_title", "") + playerLine("[ui]:examine_guild", "[ui]:examine_unguilded") +
                                                 playerLine("[ui]:examine_badges", "Badge Three\nBadge Thirty-five\n"));
        // other player's badges: ignored
        emitBadges(900098, std::vector<uint32_t>(15, 0xffffffffu));
        CHECK(info->getBadges() == W("Badge Three\nBadge Thirty-five\n"));
        // not 15 words: the badge manager gives nothing -> "No badges"
        emitBadges(900050, std::vector<uint32_t>(14, 0xffffffffu));
        CHECK(info->getBadges() == W("[ui]:examine_nobadges"));
        words.assign(15, 0);
        emitBadges(900050, words);
        CHECK(info->getBadges() == W("[ui]:examine_nobadges"));

        // deactivated: the pane no longer listens
        info->deactivate();
        info->setObject(object, false);
        emitGuild(900050, "Late Guild", "LG");
        CHECK(info->getGuildName() == W("[ui]:examine_unguilded"));

        info->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        destroy(object);
        ObjectAttributeManager::reset();
        ExamineHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------- SwgCuiExamine
    const char *const kExamineDoc =
        "<Page Name='top' Size='800,600'><Page Name='examine' Size='400,300'><Data Name='CodeData'/>"
        "<Page Name='info' Size='300,300'><Data Name='CodeData'/><CuiWidget3dObjectListViewer Name='viewer'/><Composite Name='content' Size='200,200'/>"
        "<Text Name='label'/><Text Name='textAttribs'/><Text Name='textDesc'/></Page></Page></Page>";

    void testExamine()
    {
        std::printf("-- SwgCuiExamine\n");
        ScriptHost host;
        ExamineHost::setHost(&host);
        ObjectAttributeManager::install();
        ObjectAttributeManager::reset();

        UIPage *page = loadPage(kExamineDoc, "examine");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiExamine *examine = new SwgCuiExamine(*page);
        examine->fetch();
        CHECK(examine->hasState(CuiMediator::MS_closeable) && examine->hasState(CuiMediator::MS_closeDeactivates));
        CHECK(examine->getInfo() != nullptr);
        CHECK(examine->getInfo()->getRefCount() >= 1);
        FakeViewer *viewer = dynamic_cast<FakeViewer *>(&examine->getInfo()->getViewer()->widget());
        CHECK(viewer != nullptr);
        CHECK(viewer->joined().find("alterObjects:0") != std::string::npos);        // new SwgCuiInventoryInfo(page, false)
        CHECK(examine->getObject() == nullptr);
        CHECK(!examine->isUpdating());

        ClientObject *object = makeObject(900030, "Epsilon");
        examine->setObject(object);
        CHECK(examine->getObject() == object);
        CHECK(examine->getInfo()->getObject() == object);
        CHECK_EQ(ObjectAttributeManager::getPendingRequestCount(), static_cast<size_t>(1));

        examine->activate();
        CHECK(examine->isActive() && examine->getInfo()->isActive() && examine->isUpdating());
        CHECK(examine->getInfo()->getObject() == object);

        examine->update(0.1f);                                          // the object is there: stays open
        CHECK(!examine->isCloseNextFrame());
        // the object disappears (the watcher nulls): the next update closes the window
        destroy(object);
        CHECK(examine->getInfo()->getObject() == nullptr);
        examine->update(0.1f);
        CHECK(examine->isCloseNextFrame());

        examine->deactivate();
        CHECK(!examine->isActive() && !examine->getInfo()->isActive() && !examine->isUpdating());

        examine->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        ObjectAttributeManager::reset();
        ExamineHost::setHost(nullptr);
    }

    // a workspace that hands out its page and records what the examine window asks of it
    class FakeWorkspace : public CuiWorkspaceHost
    {
    public:
        explicit FakeWorkspace(UIPage &page) : m_page(page), typeResult(nullptr) {}
        std::vector<std::string> events;
        std::vector<const CuiMediator *> members;
        CuiMediator *typeResult;
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &m) const
        {
            for (size_t i = 0; i < members.size(); ++i)
                if (members[i] == &m)
                    return true;
            return false;
        }
        virtual void addMediator(CuiMediator &m) { events.push_back("add"); members.push_back(&m); }
        virtual void focusMediator(CuiMediator &, bool) {}
        virtual void close(CuiMediator &m) { events.push_back("close"); m.close(); }
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return m_page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { return typeResult; }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &, bool) {}

    private:
        UIPage &m_page;
    };

    FakeWorkspace *s_workspace = nullptr;
    CuiWorkspaceHost *getWorkspace() { return s_workspace; }

    const char *const kOpenDoc =
        "<Page Name='root' Size='800,600'><Page Name='pda' Size='800,600'><Page Name='examine' Size='400,300'><Data Name='CodeData'/>"
        "<Page Name='info' Size='300,300'><Data Name='CodeData'/><CuiWidget3dObjectListViewer Name='viewer'/><Composite Name='content' Size='200,200'/>"
        "<Text Name='label'/><Text Name='textAttribs'/><Text Name='textDesc'/></Page></Page></Page><Page Name='workspace' Size='800,600'/></Page>";

    void testOpenExamine()
    {
        std::printf("-- the Examine command (CuiMediatorFactory::activateInWorkspace + SwgCuiExamine::setObject)\n");
        ScriptHost host;
        ExamineHost::setHost(&host);
        ObjectAttributeManager::install();
        ObjectAttributeManager::reset();
        UIPage *root = loadPage(kOpenDoc, nullptr);
        CHECK(root != nullptr);
        if (!root)
            return;
        UIPage *workspacePage = dynamic_cast<UIPage *>(root->GetObjectFromPath("workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        FakeWorkspace workspace(*workspacePage);
        s_workspace = &workspace;
        CuiMediatorHost::services().getGameWorkspace = &getWorkspace;

        CuiMediatorFactory::install();
        ClientObject *object = makeObject(900060, "Eta");

        // not registered: nothing happens
        CHECK(ExamineSetup::openExamine(object) == nullptr);

        ExamineSetup::registerMediators();
        SwgCuiExamine *examine = ExamineSetup::openExamine(object);       // duplicates "/pda.examine" into the workspace, opens it next frame, sets the object
        CHECK(examine != nullptr);
        if (examine)
        {
            CHECK(examine->getObject() == object);
            CHECK(examine->getInfo()->getObject() == object);
            CHECK(examine->isOpenNextFrame());
            CHECK(!examine->isActive());
            CHECK_EQ(ObjectAttributeManager::getPendingRequestCount(), static_cast<size_t>(1));      // the pane asked for the attribute list
            // a second command in the same frame returns the same window (s_mediatorActivatedThisFrame)
            ClientObject *other = makeObject(900061, "Theta");
            CHECK(ExamineSetup::openExamine(other) == examine);
            CHECK(examine->getObject() == other);
            destroy(other);
            CuiMediatorFactory::clearActivatedThisFrame();
            CuiMediator::updateAll(0.0f);                                    // the open-next-frame request becomes an activation
            CHECK(examine->isActive());
            CHECK(workspace.hasMediator(*examine));
        }

        CuiMediatorFactory::remove();
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        s_workspace = nullptr;
        destroy(object);
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        ObjectAttributeManager::reset();
        ExamineHost::setHost(nullptr);
    }

    void testRegistration()
    {
        std::printf("-- factory registration (SwgCuiMediatorFactorySetup::install)\n");
        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::findConstructor("WS_Examine") == nullptr);
        ExamineSetup::registerMediators();
        CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor("WS_Examine");
        CHECK(c != nullptr);
        if (c)
        {
            CHECK(c->isDuplicateOnly());
            CHECK(c->getTypeId() == typeid(SwgCuiExamine));
        }
        ExamineSetup::registerMediators();                              // a second call leaves the registration alone
        CHECK(CuiMediatorFactory::findConstructor("WS_Examine") == c);
        CHECK_STR(SwgCuiExamine::MediatorName, "WS_Examine");
        CHECK_STR(SwgCuiExamine::PagePath, "/pda.examine");
        CuiMediatorFactory::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setThrowOnFatal(true);
    ObjectExternals::installContainerHooks();
    ClientObjectExternals::resetHooks();
    installLocalization();
    DatapadExternals::resetHooks();
    DatapadExternals::hooks().getFrameNumber = &frameNumber;

    testEquipment();
    testExamineText();
    testInfoConstruction();
    testInfoObject();
    testInfoSpecialPaths();
    testInfoMessages();
    testExamine();
    testRegistration();
    testOpenExamine();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
