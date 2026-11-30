// w9_17_imagedesigner_unit_test -- behaviour of the image designer (CustomizationMorphParameter, ClientImageDesignerManager, the image design message transceivers,
// SwgCuiImageDesignerRecipient, SwgCuiImageDesignerDesigner) with expectations derived by hand from the behaviour of the original.
// The creatures, the session manager (SharedImageDesignerManager), the customization data and the UI widgets are the real
// classes; the 3D viewer widget, the paper doll factory, the combat check and the network are recording stand-ins (SwgCuiImageDesignerHost).  No client install needed.
// The designer window's base class is the real SwgCuiAvatarCustomizationBase; its services are the SwgCuiCreationHost /
// SwgCuiCustomizationHost ones of ImageDesignerTestSupport.h (a FakeViewer as the 3D view, the real Objects as the handles).
#include "TestHarness.h"
#include "ImageDesignerTestSupport.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "ClientImageDesignerManager.h"
#include "CuiColorPicker.h"
#include "CuiStringIdsImageDesigner.h"
#include "CuiUtils.h"
#include "CustomizationData.h"
#include "CustomizationManager.h"
#include "CustomizationMorphParameter.h"
#include "ImageDesignerCommon.h"
#include "ImageDesignerMessages.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ProsePackageManagerClient.h"
#include "SwgCuiImageDesignerDesigner.h"
#include "SwgCuiImageDesignerRecipient.h"
#include "SwgCuiImageDesignerSetup.h"
#include "TangibleCustomization.h"
#include "Transceiver.h"

#include <cmath>
#include <cstdio>

using namespace IdTest;

namespace
{
    int g_now = 5000;
    int timeSource() { return g_now; }

    // ProsePackageManagerClient host: the raw text is the localized StringId, the processed text appends "#" and the integer digit
    struct ProseHost : public ProsePackageManagerClient::Host
    {
        virtual void *getObjectById(const NetworkId &) { return nullptr; }
        virtual bool getRawMessage(const StringId &id, void *, void *, Unicode::String &raw) { raw = id.localize(); return true; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &v) { return raw + U("#" + std::to_string(v.digit_i)); }
    };
    ProseHost s_proseHost;

    const int64_t c_playerId = 1001;
    const int64_t c_otherId = 1002;
    const int64_t c_tentId = 7777;

    bool near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }

    // ---------------------------------------------------------------------------------------------------------------------------------- MorphParameter
    CustomizationManager::Customization makeCustomization(const char *name, const char *variables)
    {
        CustomizationManager::Customization c;
        c.name = name;
        c.variables = variables;
        return c;
    }

    void testParseTwoTokens()
    {
        std::printf("-- CustomizationMorphParameter::parseTwoTokens\n");
        Unicode::String t[2];
        CHECK(CustomizationMorphParameter::parseTwoTokens(U(" a , b "), t) == 2 && N(t[0]) == "a" && N(t[1]) == "b");
        t[0].clear(); t[1].clear();
        CHECK(CustomizationMorphParameter::parseTwoTokens(U("  solo\t"), t) == 1 && N(t[0]) == "solo" && t[1].empty());
        t[0] = U("x");
        CHECK(CustomizationMorphParameter::parseTwoTokens(Unicode::String(), t) == 1 && t[0].empty());              // the empty string: find is skipped, one empty token
        CHECK(CustomizationMorphParameter::parseTwoTokens(U(",b"), t) == 2 && t[0].empty() && N(t[1]) == "b");
        CHECK(CustomizationMorphParameter::parseTwoTokens(U("a,b,c"), t) == 2 && N(t[0]) == "a" && N(t[1]) == "b,c");   // only the first comma splits
    }

    void testMorphParameter()
    {
        std::printf("-- CustomizationMorphParameter\n");
        Object owner;
        CustomizationData *cd = new CustomizationData(owner);
        cd->fetch();
        BasicRangedIntCustomizationVariable *vs = new BasicRangedIntCustomizationVariable(0, 50, 101);
        BasicRangedIntCustomizationVariable *ve = new BasicRangedIntCustomizationVariable(0, 0, 101);
        cd->addVariableTakeOwnership("vs", vs);
        cd->addVariableTakeOwnership("ve", ve);
        CustomizationManager::Customization c = makeCustomization("height", " vs , ve ");
        c.cameraYaw = 90.0f;
        c.randomizable = false;
        c.randomizableGroup = true;
        c.discrete = true;

        // the constructor: names, variables, camera yaw in radians (pi * yaw * 1/180 with the float constants), the discrete range is max - 1 of the first variable
        // (CustomizationManager::findVariable answers NULL while the manager is not installed, and its install needs the client's datatables: the variable binding of the
        // constructor is exercised by the asset test of the final pass; here the pointers are set by hand)
        CustomizationMorphParameter p(*cd, c);
        CHECK(N(p.name) == "height" && p.varStartName == "vs" && p.varEndName == "ve");
        CHECK(p.varStart == nullptr && p.varEnd == nullptr);
        {
            std::string text;
            p.debugPrint(text);                                                                      // "%20s  " + "%20s" + ",%20s" + line feed
            CHECK(text == std::string(14, ' ') + "height    " + std::string(18, ' ') + "vs," + std::string(18, ' ') + "ve\n");
        }
        p.varStart = vs;
        p.varEnd = ve;
        CHECK(p.cameraYawValid && near(p.cameraYaw, 1.5707964f, 1e-6f));
        CHECK(!p.randomizable && p.randomizableGroup && p.isDiscrete && !p.isScale && !p.reverse);
        CHECK(p.discreteRange == 100);                                                              // not set from the variable range without the variable at construction
        CHECK(p.target == 0.0f && p.current == 0.0f && p.theDefault == 0.0f);

        // update with an end variable: start = max(0, (0.5 - v) * 2), end = max(0, (v - 0.5) * 2), current = the clamped value
        p.update(owner, 2.0f);                                                                       // clamped to 1
        CHECK(vs->getValue() == 0 && ve->getValue() == 100 && p.current == 1.0f);
        p.update(owner, 0.25f);
        CHECK(vs->getValue() == 50 && ve->getValue() == 0 && p.current == 0.25f);                   // 101 * 0.5 = 50.5 -> truncated to 50
        p.update(owner, -3.0f);
        CHECK(vs->getValue() == 100 && ve->getValue() == 0 && p.current == 0.0f);
        p.reverse = true;                                                                            // reverse: 1 - v goes to the variables
        p.update(owner, 0.25f);
        CHECK(vs->getValue() == 0 && ve->getValue() == 50 && p.current == 0.25f);
        p.reverse = false;

        // computeDefaults: current = ((1 + end) - start) * 0.5, then default = target = current
        vs->setValue(20);
        ve->setValue(60);
        p.computeDefaults(owner, nullptr);
        const float s = vs->getNormalizedFloatValue();
        const float e = ve->getNormalizedFloatValue();
        CHECK(near(p.current, ((1.0f + e) - s) * 0.5f, 1e-6f));
        CHECK(p.theDefault == p.current && p.target == p.current);

        // setTarget / incrementTarget / resetDefaults
        p.varEnd = nullptr;                                                                          // a single variable parameter from here on
        p.update(owner, 0.5f);
        CHECK(vs->getValue() == 50 && p.current == 0.5f);
        p.setTarget(0.2f);                                                                           // target = 1 - 0.2
        CHECK(near(p.target, 0.8f, 1e-6f));
        int steps = 0;
        while (p.incrementTarget(owner, 0.1f) && steps < 20)
            ++steps;
        CHECK(p.current == p.target && steps >= 3 && steps < 20);                                    // reached the target exactly
        CHECK(!p.incrementTarget(owner, 0.1f));                                                      // nothing left to do
        p.setTarget(0.8f);                                                                           // target 0.2 (below the current value)
        CHECK(p.incrementTarget(owner, 0.1f) && near(p.current, 0.7f, 1e-6f));                      // current - 0.1
        p.theDefault = 0.4f;
        p.resetDefaults(owner, true);                                                                // interpolating: only the target moves
        CHECK(p.target == 0.4f && near(p.current, 0.7f, 1e-6f));
        p.resetDefaults(owner, false);                                                               // immediate: update(theDefault)
        CHECK(p.current == 0.4f);

        // a scale parameter sends the UNCLAMPED value in the message and keeps the clamped one in current
        struct ScaleListener : public MessageDispatch::Transceiver<CustomizationMorphParameter::Messages::ScaleFactorChanged::Payload const &, CustomizationMorphParameter::Messages::ScaleFactorChanged>
        {
            ScaleListener() : count(0), value(0.0f) { listenForAny(); }
            virtual void receiveMessage(const CustomizationMorphParameter::Messages::ScaleFactorChanged::Payload &p) { ++count; id = p.first; value = p.second; }
            int count;
            NetworkId id;
            float value;
        } listener;
        CustomizationMorphParameter sp(*cd, makeCustomization("scale", ""));
        sp.isScale = true;
        CHECK(sp.varStart == nullptr);
        owner.setNetworkId(NetworkId(424242));
        sp.update(owner, 1.5f);
        CHECK(listener.count == 1 && listener.id == NetworkId(424242) && listener.value == 1.5f && sp.current == 1.0f);
        sp.isScale = false;
        sp.update(owner, 0.5f);
        CHECK(listener.count == 1 && sp.current == 0.5f);                                            // no message for a parameter that is neither a scale nor has a variable

        // scale normalisation without a template: 1.0
        CHECK(CustomizationMorphParameter::normalizeScale(owner, nullptr) == 1.0f);
        CHECK(CustomizationMorphParameter::denormalizeScale(nullptr, 0.3f) == 1.0f);

        cd->release();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- ClientImageDesignerManager
    void testManager()
    {
        std::printf("-- ClientImageDesignerManager\n");
        CHECK(!ClientImageDesignerManager::isInstalled());
        // not installed: every query answers neutrally (the install flag is tested first)
        CreatureObject *probe = makeCreature(2001);
        CHECK(ClientImageDesignerManager::getMorphCustomization(*probe, "x") == 0.0f && ClientImageDesignerManager::getIndexCustomization(*probe, "x") == 0);
        ClientImageDesignerManager::setMorphCustomization(*probe, "x", 0.5f);
        ClientImageDesignerManager::setIndexCustomization(*probe, "x", 5);
        SharedImageDesignerManager::SkillMods none = ClientImageDesignerManager::getSkillModsForDesigner(probe->getNetworkId());
        CHECK(none.faceSkillMod == 0 && none.bodySkillMod == 0 && none.markingsSkillMod == 0 && none.hairSkillMod == 0);

        ClientImageDesignerManager::install();
        CHECK(ClientImageDesignerManager::isInstalled());

        // getSkillModsForDesigner: face / body / markings / hair from the four skill mods of the creature
        std::map<std::string, int> mods;
        mods["body"] = 1;
        mods["face"] = 2;
        mods["markings"] = 3;
        mods["hair"] = 4;
        CreatureObject *designer = makeCreature(2002, mods);
        SharedImageDesignerManager::SkillMods sm = ClientImageDesignerManager::getSkillModsForDesigner(designer->getNetworkId());
        CHECK(sm.bodySkillMod == 1 && sm.faceSkillMod == 2 && sm.markingsSkillMod == 3 && sm.hairSkillMod == 4);
        sm = ClientImageDesignerManager::getSkillModsForDesigner(NetworkId(999999));                 // no such object
        CHECK(sm.bodySkillMod == 0 && sm.faceSkillMod == 0 && sm.markingsSkillMod == 0 && sm.hairSkillMod == 0);

        // getNextClientNetworkId: starts at 2, skips ids of live objects, never 0
        ClientImageDesignerManager::resetNextClientNetworkIdForTests();
        CreatureObject *taken = makeCreature(4);
        CHECK(ClientImageDesignerManager::getNextClientNetworkId() == NetworkId(2));
        CHECK(ClientImageDesignerManager::getNextClientNetworkId() == NetworkId(3));
        CHECK(ClientImageDesignerManager::getNextClientNetworkId() == NetworkId(5));                 // 4 belongs to a live object
        (void)taken;

        // fetchCustomizationDataForCustomization: the creature's own data for an ordinary customization; a hair colour needs a hair object
        CustomizationManager::Customization body = makeCustomization("body", "");
        CustomizationData *const creatureData = ClientImageDesignerManager::fetchCustomizationDataForCustomization(*designer, body);   // the data of the creature itself
        CHECK(creatureData != nullptr);
        if (creatureData)
            creatureData->release();
        CustomizationManager::Customization hairColor = makeCustomization("hair_color", "");
        hairColor.isVarHairColor = true;
        CHECK(ClientImageDesignerManager::fetchCustomizationDataForCustomization(*designer, hairColor) == nullptr);   // no "hair" slot content

        // the scale message: the creature with that network id gets denormalizeScale(template, value) as its scale factor; an unknown id is ignored
        designer->setScaleFactor(2.5f);
        CustomizationMorphParameter::scaleFactorChangedTransceiver().emitMessage(std::make_pair(NetworkId(31337), 0.5f));
        CHECK(designer->getScaleFactor() == 2.5f);
        CustomizationMorphParameter::scaleFactorChangedTransceiver().emitMessage(std::make_pair(designer->getNetworkId(), 0.5f));
        CHECK(designer->getScaleFactor() == 1.0f);                                                   // the unloaded template has scale min = max = 0: 0 <= 0.001 becomes 1.0

        ClientImageDesignerManager::remove();
        CHECK(!ClientImageDesignerManager::isInstalled());
        designer->setScaleFactor(2.5f);
        CustomizationMorphParameter::scaleFactorChangedTransceiver().emitMessage(std::make_pair(designer->getNetworkId(), 0.5f));
        CHECK(designer->getScaleFactor() == 2.5f);                                                   // the callback is gone
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the image design messages
    void testMessages()
    {
        std::printf("-- image design messages (PlayerCreatureController::handleMessage)\n");
        ImageDesignChangeFields f;
        f.designerId = NetworkId(11);
        f.recipientId = NetworkId(22);
        f.terminalId = NetworkId(33);
        f.newHairSet = true;
        f.newHairAsset = "object/tangible/hair/human/hair_human_male_s01.iff";
        f.hairCustomizationData = "hc";
        f.designType = 2;
        f.startingTime = 1234;
        f.designerRequiredCredits = 55;
        f.recipientPaidCredits = 44;
        f.accepted = true;
        f.origin = 1;
        f.statMigration = true;
        f.morphParameterChanges["height"] = 0.75f;
        f.indexParameterChanges["hair_color"] = 6;
        f.holoEmote = "holoEmoteHearts";
        f.bodySkillMod = 1; f.faceSkillMod = 2; f.markingsSkillMod = 3; f.hairSkillMod = 4;

        // wire form and back
        std::shared_ptr<ControllerMessageData> data = ImageDesignerMessages::makeWireData(f, 0x238);
        CHECK(data && data->getMessageId() == 0x238);
        const WorldControllerPayload::ImageDesignChangeData *wire = dynamic_cast<const WorldControllerPayload::ImageDesignChangeData *>(data.get());
        CHECK(wire != nullptr);
        if (wire)
        {
            CHECK(wire->designerId == 11 && wire->recipientId == 22 && wire->terminalId == 33 && wire->newHairSet && wire->unknownFlag && wire->accepted && wire->origin == 1);
            Archive::ByteStream bytes;
            wire->pack(bytes);
            WorldControllerPayload::ImageDesignChangeData back;
            Archive::ReadIterator ri = bytes.begin();
            back.unpack(ri);
            CHECK(ri.getSize() == 0);
            const ImageDesignChangeFields g = ImageDesignerMessages::fieldsFromWire(back);
            CHECK(g.designerId == f.designerId && g.recipientId == f.recipientId && g.terminalId == f.terminalId && g.newHairSet && g.newHairAsset == f.newHairAsset);
            CHECK(g.hairCustomizationData == "hc" && g.designType == 2 && g.startingTime == 1234 && g.designerRequiredCredits == 55 && g.recipientPaidCredits == 44);
            CHECK(g.accepted && g.origin == 1 && g.statMigration && g.holoEmote == "holoEmoteHearts");
            CHECK(g.morphParameterChanges.size() == 1 && g.morphParameterChanges.begin()->second == 0.75f && g.indexParameterChanges.size() == 1 && g.indexParameterChanges.begin()->second == 6);
            CHECK(g.bodySkillMod == 1 && g.faceSkillMod == 2 && g.markingsSkillMod == 3 && g.hairSkillMod == 4);
        }
        CHECK(ImageDesignerMessages::makeWireData(f, 0x239)->getMessageId() == 0x239);

        // Session(message) is sent through the change / cancel transceiver
        struct Receiver
        {
            Receiver() : changes(0), cancels(0), callback(new MessageDispatch::Callback)
            {
                callback->connect(*this, &Receiver::onChange, static_cast<ImageDesignerMessages::ImageDesignerChangeReceived *>(nullptr));
                callback->connect(*this, &Receiver::onCancel, static_cast<ImageDesignerMessages::ImageDesignerCancelReceived *>(nullptr));
            }
            ~Receiver() { delete callback; }
            void onChange(SharedImageDesignerManagerSession const &s) { ++changes; last = s; }
            void onCancel(SharedImageDesignerManagerSession const &s) { ++cancels; last = s; }
            int changes, cancels;
            SharedImageDesignerManagerSession last;
            MessageDispatch::Callback *callback;
        } receiver;
        ImageDesignerMessages::handleImageDesignChangeMessage(f);
        CHECK(receiver.changes == 1 && receiver.cancels == 0);
        CHECK(receiver.last.designerId == f.designerId && receiver.last.recipientId == f.recipientId && receiver.last.designerRequiredCredits == 55 && receiver.last.statMigration);
        CHECK(receiver.last.morphChanges.size() == 1 && receiver.last.holoEmote == "holoEmoteHearts" && receiver.last.hairSkillMod == 4);
        ImageDesignerMessages::handleImageDesignRejectMessage(f);
        CHECK(receiver.changes == 1 && receiver.cancels == 1);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- pages
    // the page documents of the two windows are in ImageDesignerTestSupport.h (recipientDocument() / designerDocument())
    std::string designerDoc() { return designerDocument(); }

    // ---------------------------------------------------------------------------------------------------------------------------------- fixtures
    struct World
    {
        TestHost host;
        CreatureObject *player;        // the local player (c_playerId)
        CreatureObject *other;         // the other player (c_otherId)
        CreatureObject *dollA, *dollB; // the paper dolls the host hands out first (before / after, or the designer's paper doll)
        std::vector<CreatureObject *> spare;
        explicit World(const std::map<std::string, int> &playerMods = std::map<std::string, int>())
        {
            SharedImageDesignerManager::endSession(NetworkId(c_playerId));
            SharedImageDesignerManager::endSession(NetworkId(c_otherId));
            player = makeCreature(c_playerId, playerMods);
            other = makeCreature(c_otherId);
            dollA = makeCreature(next()++);
            dollB = makeCreature(next()++);
            host.player = player;
            host.dolls.push_back(dollA);
            host.dolls.push_back(dollB);
            for (int i = 0; i < 4; ++i)
            {
                spare.push_back(makeCreature(next()++));
                host.dolls.push_back(spare.back());
            }
            host.now = 5000;
            g_now = 5000;
            SwgCuiImageDesignerHost::setHost(&host);
            installBaseHooks();                          // the services of the real base class of the designer window
        }
        ~World()
        {
            resetBaseHooks();
            SwgCuiImageDesignerHost::setHost(nullptr);
            SharedImageDesignerManager::endSession(NetworkId(c_playerId));
            SharedImageDesignerManager::endSession(NetworkId(c_otherId));
            destroyCreature(player);
            destroyCreature(other);
            destroyCreature(dollA);
            destroyCreature(dollB);
            for (size_t i = 0; i < spare.size(); ++i)
                destroyCreature(spare[i]);
        }
        static int64_t &next() { static int64_t n = 3000; return n; }
    };

    // drops the test's reference and lets the mediator garbage collection run the destructor (CuiMediator::release only marks the mediator)
    void closeWindow(CuiMediator *m)
    {
        m->release();
        CuiMediator::updateAll(0.0f);               // a new mediator waits in the "to add" list until the first update of the frame
        CuiMediator::garbageCollect(true);
    }

    UIPage *page(const std::string &doc, const char *name)
    {
        UIPage *p = loadPage(doc, name);
        CHECK(p != nullptr);
        return p;
    }

    FakeViewer *viewerOf(UIPage *p, const char *name) { return dynamic_cast<FakeViewer *>(p->GetObjectFromPath(name)); }

    bool contains(const std::vector<std::string> &v, const std::string &s)
    {
        for (size_t i = 0; i < v.size(); ++i)
            if (v[i] == s)
                return true;
        return false;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- SwgCuiImageDesignerRecipient
    void testRecipientConstruction()
    {
        std::printf("-- SwgCuiImageDesignerRecipient: constructor, activation, view buttons\n");
        World w;
        UIPage *p = page(recipientDocument(), "rec");
        if (!p)
            return;
        SwgCuiImageDesignerRecipient *r = new SwgCuiImageDesignerRecipient(*p);
        r->fetch();

        CHECK(r->isCloseable());
        CHECK(N(r->getTimeLeft()->GetText()) == localized(CuiStringIdsImageDesigner::ready()));                       // updateTimeLeft(0)
        CHECK(N(r->getAcceptedByDesigner()->GetText()) == localized(CuiStringIdsImageDesigner::no()));
        CHECK(N(r->getCost()->GetText()) == "0" && N(r->getOfferedMoneyTextBox()->GetText()) == "0");
        CHECK(N(r->getLabelDoingStatMigration()->GetText()) == localized(CuiStringIdsImageDesigner::no()));
        CHECK(r->getPurchasedHoloEmote()->GetText().empty());
        CHECK(!r->getAcceptButton()->IsEnabled());                                                                    // not accepted by the designer yet
        CHECK(r->getBeforeDoll() == w.dollA && r->getAfterDoll() == w.dollB);                                          // two copies of the player, in this order
        CHECK(w.host.detail.size() == 2 && w.host.detail[0] == w.dollA && w.host.detail[1] == w.dollB);                // detail level 0
        CHECK(!r->isAcceptedByDesigner() && !r->isCommitted());

        FakeViewer *before = viewerOf(p, "viewerBefore");
        FakeViewer *after = viewerOf(p, "viewerAfter");
        CHECK(before && after);
        if (before && after)
        {
            const char *expected[] = {"zoomInWhileTurn:1", "autoZoomOutOnly:1",                                                                // tooltip + default camera + zoom flags
                                      "addObject", "lookAtBone:root", "compensateScale:1", "viewDirty:1", "lookAtBoneDirty:1", "autoZoomOutOnly:0", "forceTarget:1",
                                      "zoomInWhileTurn:1", "recomputeZoom", "forceTarget:0", "autoZoomOutOnly:1",                              // the doll is framed
                                      "lookAtBone:root", "fit:100", "compensateScale:1", "autoZoomOutOnly:0", "recomputeZoom", "autoZoomOutOnly:1"};   // setViewersView("root", 1.0)
            CHECK(before->log.size() == sizeof(expected) / sizeof(expected[0]));
            bool same = before->log.size() == after->log.size();
            for (size_t i = 0; same && i < before->log.size() && i < sizeof(expected) / sizeof(expected[0]); ++i)
                same = before->log[i] == expected[i] && after->log[i] == expected[i];
            CHECK(same);
            CHECK(before->object == w.dollA && after->object == w.dollB);
            CHECK(N(before->GetLocalTooltip()) == localized(CuiStringIdsImageDesigner::tooltip_viewer_3d_controls()));
            float f = 0.0f;
            CHECK(before->GetPropertyFloat(UILowerString("DefaultViewerPitch"), f) && near(f, 0.25f) && before->GetPropertyFloat(UILowerString("DefaultViewerYaw"), f) && near(f, 0.5f));

            // performActivate: the default camera is applied and the viewers run; performDeactivate pauses them
            before->log.clear();
            r->activate();
            CHECK(contains(before->log, "pitch:25") && contains(before->log, "yaw:50:1") && contains(before->log, "paused:0"));
            before->log.clear();
            r->deactivate();
            CHECK(before->log.size() == 1 && before->log[0] == "paused:1");

            // the view check boxes: face -> "head" with 1.1, body -> "root" with 1.0 (the scale is only compensated for the whole body view)
            before->log.clear();
            r->OnCheckboxSet(r->getFaceCheckBox());
            const char *face[] = {"lookAtBone:head", "fit:110", "compensateScale:0", "autoZoomOutOnly:0", "recomputeZoom", "autoZoomOutOnly:1"};
            bool faceOk = before->log.size() == 6;
            for (size_t i = 0; faceOk && i < 6; ++i)
                faceOk = before->log[i] == face[i];
            CHECK(faceOk);
            before->log.clear();
            r->OnCheckboxSet(r->getBodyCheckBox());
            CHECK(before->log.size() == 6 && before->log[0] == "lookAtBone:root" && before->log[1] == "fit:100" && before->log[2] == "compensateScale:1");
        }

        closeWindow(r);
        CHECK(w.host.destroyed.size() == 2 && w.host.destroyed[0] == w.dollA && w.host.destroyed[1] == w.dollB);       // both dolls are torn down by the destructor
    }

    void testRecipientSession()
    {
        std::printf("-- SwgCuiImageDesignerRecipient: setDesigner, money, accept / reject, change and cancel messages\n");
        std::map<std::string, int> mods;
        World w(mods);
        UIPage *p = page(recipientDocument(), "rec");
        if (!p)
            return;
        SwgCuiImageDesignerRecipient *r = new SwgCuiImageDesignerRecipient(*p);
        r->fetch();
        SharedImageDesignerManager::setTimeSource(&timeSource);

        // setDesigner: caption, the session (designer -> recipient = the player, terminal, start time), nothing without the player
        r->setTerminal(NetworkId(c_tentId));
        r->setCurrentHoloemote("holoEmoteHearts");
        CHECK(r->getTerminalId() == NetworkId(c_tentId) && r->getCurrentHoloEmote() == "holoEmoteHearts");
        r->setDesigner(NetworkId(c_otherId));
        CHECK(r->getDesignerId() == NetworkId(c_otherId) && r->getDesignerCreature() == w.other);
        CHECK(r->getCaption()->GetFlags() & UIText::F_PreLocalized);
        CHECK(N(r->getCaption()->GetLocalText()) == localized(CuiStringIdsImageDesigner::recipient_caption()) + N(w.other->getLocalizedName()));
        SharedImageDesignerManager::Session s;
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
        CHECK(s.designerId == NetworkId(c_otherId) && s.recipientId == NetworkId(c_playerId) && s.terminalId == NetworkId(c_tentId) && s.startingTime == 5000);

        // checkMoney / OnTextboxChanged: the offer is limited to cash + bank; the session keeps the typed value
        w.host.cash = 100;
        w.host.bank = 50;
        r->getOfferedMoneyTextBox()->SetText(W("200"));
        r->OnTextboxChanged(r->getOfferedMoneyTextBox());
        CHECK(N(r->getOfferedMoneyTextBox()->GetLocalText()) == "150");
        CHECK(w.host.systemMessages.size() == 1 && w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::err_not_enough_money()));
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_otherId), s) && s.recipientPaidCredits == 200);      // the typed value, as in the original
        CHECK(w.host.sent.size() == 1 && w.host.sent[0].messageId == 0x238 && w.host.sent[0].sender == c_playerId);
        CHECK(w.host.sent[0].fields.origin == 1 && !w.host.sent[0].fields.accepted && w.host.sent[0].fields.recipientPaidCredits == 200);
        r->getOfferedMoneyTextBox()->SetText(W("80"));
        r->OnTextboxChanged(r->getOfferedMoneyTextBox());
        CHECK(N(r->getOfferedMoneyTextBox()->GetLocalText()) == "80" && w.host.systemMessages.size() == 1);
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_otherId), s) && s.recipientPaidCredits == 80 && w.host.sent.size() == 2);

        // the designer's change: other recipients are ignored; the player's session is updated with the typed payment and the local start time
        SharedImageDesignerManager::Session payload = s;
        payload.recipientId = NetworkId(55);
        payload.designerRequiredCredits = 999;
        r->onImageDesignerChangeReceived(payload);
        CHECK(N(r->getCost()->GetText()) == "0");
        payload.recipientId = NetworkId(c_playerId);
        payload.designerRequiredCredits = 40;
        payload.recipientPaidCredits = 12345;
        payload.startingTime = 1;
        payload.accepted = true;
        payload.statMigration = true;
        payload.holoEmote = "holoEmoteHearts";
        r->onImageDesignerChangeReceived(payload);
        CHECK(N(r->getCost()->GetText()) == "40" && N(r->getAcceptedByDesigner()->GetText()) == localized(CuiStringIdsImageDesigner::yes()) && r->isAcceptedByDesigner());
        CHECK(N(r->getLabelDoingStatMigration()->GetText()) == localized(CuiStringIdsImageDesigner::yes()));
        CHECK(N(r->getPurchasedHoloEmote()->GetText()) == localized(StringId("ui_imagedesigner", "holoEmoteHearts")));
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
        CHECK(s.recipientPaidCredits == 80 && s.startingTime == 5000 && s.designerRequiredCredits == 40 && s.accepted && s.statMigration);      // 80 typed, local start time
        SharedImageDesignerManager::Session second = payload;
        second.holoEmote = "holoEmoteBeehive";
        second.accepted = false;
        second.statMigration = false;
        r->onImageDesignerChangeReceived(second);
        CHECK(N(r->getPurchasedHoloEmote()->GetText()) == localized(StringId("ui_imagedesigner", "holoEmoteBeehive")));      // cleared first, one line
        CHECK(!r->isAcceptedByDesigner() && N(r->getLabelDoingStatMigration()->GetText()) == localized(CuiStringIdsImageDesigner::no()));

        // updateTimeLeft through update: time left comes from the designer's session; the accept button needs time 0, enough money and the designer's accept
        ConfigFile cfg;
        cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\nimageDesignerCosmeticSessionTimeSeconds=30\nimageDesignerPhysicalSessionTimeSeconds=60\nimageDesignerStatMigrationSessionTimeSeconds=240\n", "", "test");
        ConfigSharedGame::install(cfg);
        g_now = 5010;
        r->onImageDesignerChangeReceived(payload);                                                                        // accepted by the designer
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
        s.designType = 0;
        s.terminalId = NetworkId();                                                                                       // no terminal
        SharedImageDesignerManager::updateSession(s);
        r->update(1.0f);
        Unicode::String twenty;
        CuiUtils::FormatTimeDuration(twenty, 20, false, false, true, true, true);
        CHECK(N(r->getTimeLeft()->GetText()) == N(twenty));
        CHECK(!r->getAcceptButton()->IsEnabled());
        g_now = 5040;
        r->update(1.0f);
        CHECK(N(r->getTimeLeft()->GetText()) == localized(CuiStringIdsImageDesigner::ready()) && r->isAcceptedByDesigner());
        CHECK(r->getAcceptButton()->IsEnabled());                                                                         // paid 80 >= cost 40
        r->getOfferedMoneyTextBox()->SetText(W("10"));
        r->update(1.0f);
        CHECK(!r->getAcceptButton()->IsEnabled());                                                                        // paid 10 < cost 40

        // accept: the change goes to the server from the player (origin recipient, accepted), a second copy through the designer's controller; the window is committed
        w.host.sent.clear();
        r->getOfferedMoneyTextBox()->SetText(W("80"));
        r->OnButtonPressed(r->getAcceptButton());
        CHECK(r->isCommitted());
        CHECK(w.host.sent.size() == 2);
        if (w.host.sent.size() == 2)
        {
            CHECK(w.host.sent[0].messageId == 0x238 && w.host.sent[0].sender == c_playerId && w.host.sent[0].fields.origin == 1 && w.host.sent[0].fields.accepted);
            CHECK(w.host.sent[1].messageId == 0x238 && w.host.sent[1].sender == c_otherId && w.host.sent[1].fields.origin == 0);   // populateChangeMessage's O_DESIGNER
        }
        w.host.sent.clear();
        r->close();                                                                                                       // committed: no cancel message
        CHECK(w.host.sent.empty());

        closeWindow(r);
        SharedImageDesignerManager::setTimeSource(nullptr);
    }

    void testRecipientCancel()
    {
        std::printf("-- SwgCuiImageDesignerRecipient: reject, close, cancel message, combat, tent\n");
        // reject / close without commit: the session ends and the reject message goes out (origin recipient, not accepted)
        {
            World w;
            UIPage *p = page(recipientDocument(), "rec");
            if (!p)
                return;
            SwgCuiImageDesignerRecipient *r = new SwgCuiImageDesignerRecipient(*p);
            r->fetch();
            r->setDesigner(NetworkId(c_otherId));
            SharedImageDesignerManager::Session s;
            CHECK(SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
            r->OnButtonPressed(r->getRejectButton());
            CHECK(!SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
            CHECK(w.host.sent.size() == 1 && w.host.sent[0].messageId == 0x239 && w.host.sent[0].sender == c_playerId);
            CHECK(w.host.sent[0].fields.origin == 1 && !w.host.sent[0].fields.accepted && w.host.sent[0].fields.designerId == NetworkId(c_otherId));
            closeWindow(r);
        }
        // the designer cancels: other recipients are ignored, the player's session ends, a system message, the window closes without telling the server
        {
            World w;
            UIPage *p = page(recipientDocument(), "rec");
            if (!p)
                return;
            SwgCuiImageDesignerRecipient *r = new SwgCuiImageDesignerRecipient(*p);
            r->fetch();
            r->setDesigner(NetworkId(c_otherId));
            SharedImageDesignerManager::Session s;
            SharedImageDesignerManager::getSession(NetworkId(c_otherId), s);
            SharedImageDesignerManager::Session other = s;
            other.recipientId = NetworkId(55);
            r->onImageDesignerCancelReceived(other);
            CHECK(!r->isCommitted() && w.host.systemMessages.empty() && SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
            r->onImageDesignerCancelReceived(s);
            CHECK(r->isCommitted() && !SharedImageDesignerManager::getSession(NetworkId(c_otherId), s));
            CHECK(w.host.systemMessages.size() == 1 && w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::designer_cancelled_session()));
            CHECK(w.host.sent.empty());
            closeWindow(r);
        }
        // update: combat of either player ends the session (system message + close, which sends the reject because the window is not committed)
        {
            World w;
            UIPage *p = page(recipientDocument(), "rec");
            if (!p)
                return;
            SwgCuiImageDesignerRecipient *r = new SwgCuiImageDesignerRecipient(*p);
            r->fetch();
            r->update(1.0f);                                                                                              // no designer yet: returns
            CHECK(w.host.systemMessages.empty());
            r->setDesigner(NetworkId(c_otherId));
            w.host.inCombat.insert(w.other);
            r->update(1.0f);
            CHECK(w.host.systemMessages.size() == 1 && w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::canceled_session_by_entering_combat()));
            CHECK(w.host.sent.size() == 1 && w.host.sent[0].messageId == 0x239);
            closeWindow(r);
        }
        // update: outside the terminal's building - warnings every 5 seconds after the first 5, the session is cancelled after 30
        {
            World w;
            UIPage *p = page(recipientDocument(), "rec");
            if (!p)
                return;
            SwgCuiImageDesignerRecipient *r = new SwgCuiImageDesignerRecipient(*p);
            r->fetch();
            r->setTerminal(NetworkId(c_tentId));
            r->setDesigner(NetworkId(c_otherId));
            SharedImageDesignerManager::Session s;
            SharedImageDesignerManager::getSession(NetworkId(c_otherId), s);
            CHECK(s.terminalId == NetworkId(c_tentId));
            r->update(3.0f);                                                                                              // 3 <= 5: nothing yet
            CHECK(w.host.systemMessages.empty());
            r->update(3.0f);                                                                                              // 6 > 0 + 5: first warning
            CHECK(w.host.systemMessages.size() == 1 && w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::return_to_tent_warning_prose()) + "#25");   // 30 - 5 seconds left
            r->update(3.0f);                                                                                              // 9 <= 5 + 5
            CHECK(w.host.systemMessages.size() == 1);
            r->update(3.0f);                                                                                              // 12 > 10
            CHECK(w.host.systemMessages.size() == 2 && w.host.systemMessages[1] == localized(CuiStringIdsImageDesigner::return_to_tent_warning_prose()) + "#20");
            r->update(20.0f);                                                                                             // 32 > 30: cancelled
            CHECK(w.host.systemMessages.size() == 3 && w.host.systemMessages[2] == localized(CuiStringIdsImageDesigner::canceled_session_by_leaving_tent()));
            CHECK(w.host.sent.size() == 1 && w.host.sent[0].messageId == 0x239);
            closeWindow(r);
        }
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- SwgCuiImageDesignerDesigner
    struct DesignerFixture
    {
        std::map<std::string, int> mods;
        World w;
        UIPage *p;
        SwgCuiImageDesignerDesigner *d;
        explicit DesignerFixture(const std::map<std::string, int> &m = std::map<std::string, int>()) : mods(m), w(m), p(nullptr), d(nullptr)
        {
            p = page(designerDoc(), "des");
            if (p)
            {
                d = new SwgCuiImageDesignerDesigner(*p);
                d->fetch();
            }
        }
        ~DesignerFixture() { if (d) closeWindow(d); }
        SharedImageDesignerManager::Session session()
        {
            SharedImageDesignerManager::Session s;
            SharedImageDesignerManager::getSession(NetworkId(c_playerId), s);
            return s;
        }
    };

    std::map<std::string, int> designerMods()
    {
        std::map<std::string, int> m;
        m["body"] = 5;
        m["face"] = 3;
        m["markings"] = 0;
        m["hair"] = 2;
        return m;
    }

    void testDesignerConstruction()
    {
        std::printf("-- SwgCuiImageDesignerDesigner: constructor\n");
        DesignerFixture f;
        if (!f.d)
            return;
        SwgCuiImageDesignerDesigner &d = *f.d;
        CHECK(d.isCloseable());
        CHECK(d.getDisableSubPagesWhenNotSelected());                                                                      // set by the constructor (the yaw flag is exercised by the base class test)
        CHECK(d.getObjectViewer() == f.p->GetObjectFromPath("viewer") && d.getColorPicker(0) && d.getColorPicker(1) && d.getHairVolumePage() && d.getCustomizationGroups().empty());   // the base class's widgets
        CHECK(N(d.getCostTextBox()->GetText()) == "0" && N(d.getOfferedMoney()->GetText()) == "0");
        CHECK(d.getNameText()->GetText().empty());
        CHECK(N(d.getTimeRemaining()->GetText()) == localized(CuiStringIdsImageDesigner::ready()) && d.getButtonCommit()->IsEnabled());        // 0 time left, 0 >= 0
        CHECK(!d.getCheckboxDoStatMigration()->IsChecked());
        bool noneOnly = true;
        for (int i = 0; i < SwgCuiImageDesignerDesigner::c_holoEmoteCount; ++i)
            noneOnly = noneOnly && (d.getHoloEmoteCheckbox(i)->IsChecked() == (i == SwgCuiImageDesignerDesigner::c_holoEmoteCount - 1));
        CHECK(noneOnly);
        bool hidden = !d.getMorphPageOverlay()->IsVisible() && !d.getHairPageOverlay()->IsVisible() && !d.getColorpickerPageOverlay(0)->IsVisible() && !d.getColorpickerPageOverlay(1)->IsVisible();
        for (int i = 0; i < 7; ++i)
            hidden = hidden && !d.getSliderPageOverlay(i)->IsVisible();
        CHECK(hidden);
        CHECK(!d.isForceUpdate() && !d.isCommitted() && d.getPaperDoll() == nullptr && d.getRecipientId() == NetworkId());
        CHECK(std::string(SwgCuiImageDesignerDesigner::getHoloEmoteName(0)) == "holoEmoteBeehive" && std::string(SwgCuiImageDesignerDesigner::getHoloEmoteName(17)) == "holoEmoteNone");
    }

    void testDesignerSetup()
    {
        std::printf("-- SwgCuiImageDesignerDesigner: setRecipient / setupPage\n");
        // multiplayer, a designer without any image designer skill: the info box, the window closes (and tells the server: the session was started)
        {
            DesignerFixture f;
            if (!f.d)
                return;
            f.d->setRecipient(NetworkId(c_otherId));
            CHECK(f.w.host.infoBoxes.size() == 1 && f.w.host.infoBoxes[0] == localized(CuiStringIdsImageDesigner::noSkill()));
            CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x239);
            CHECK(f.d->getPaperDoll() == f.w.dollA);
        }
        // multiplayer, skills but no target
        {
            ConfigFile cfg;
            cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\n", "", "test");
            ConfigSharedGame::install(cfg);
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.d->setRecipient(NetworkId(31415));
            CHECK(f.w.host.infoBoxes.size() == 1 && f.w.host.infoBoxes[0] == localized(CuiStringIdsImageDesigner::noTarget()));
            CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x239);
        }
        // the normal case: the session (skill mods, terminal, start time), the doll, the name, the stat migration overlay stays hidden with a terminal
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            SwgCuiImageDesignerDesigner &d = *f.d;
            d.setTerminal(NetworkId(c_tentId));
            d.setCurrentHoloemote("holoEmoteHearts");
            d.setRecipient(NetworkId(c_otherId));
            SharedImageDesignerManager::Session s = f.session();
            CHECK(s.designerId == NetworkId(c_playerId) && s.recipientId == NetworkId(c_otherId) && s.terminalId == NetworkId(c_tentId) && s.startingTime == 5000);
            CHECK(s.bodySkillMod == 5 && s.faceSkillMod == 3 && s.markingsSkillMod == 0 && s.hairSkillMod == 2);
            CHECK(d.getRecipientCreature() == f.w.other && d.getPaperDoll() == f.w.dollA && d.getCurrentHoloEmote() == "holoEmoteHearts");
            CHECK(N(d.getNameText()->GetText()) == N(f.w.other->getLocalizedName()));
            {
                CustomizationData *const recipientData = TangibleCustomization::fetchCustomizationData(*f.w.other);
                CHECK(recipientData != nullptr);
                if (recipientData)
                {
                    CHECK(d.getOriginalCustomizations() == recipientData->writeLocalDataToString());                           // the string of the recipient's data
                    recipientData->release();
                }
                CHECK(d.getOriginalHairId() == NetworkId::cms_invalid);                                                        // the doll has no hair
            }
            UIWidget *statOverlay = dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("gm.Overlay"));
            CHECK(statOverlay && !statOverlay->IsVisible());                                                                   // novice skill, someone else, a terminal
            CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x238 && f.w.host.sent[0].sender == c_playerId && f.w.host.sent[0].fields.origin == 0 && !f.w.host.sent[0].fields.accepted);
            CHECK(f.w.host.sent[0].fields.bodySkillMod == 5 && f.w.host.sent[0].fields.terminalId == NetworkId(c_tentId));
            CHECK(f.w.host.infoBoxes.empty());
            // activation hands the paper doll to the base class: it is the object of the 3D view; deactivation takes it away again
            FakeViewer *const view = viewerOf(f.p, "viewer");
            CHECK(view != nullptr && view->object == nullptr);
            baseEvents().clear();
            d.activate();
            CHECK(view && view->object == static_cast<Object *>(f.w.dollA) && contains(baseEvents(), "add") && contains(baseEvents(), "paused:0"));
            baseEvents().clear();
            d.deactivate();
            CHECK(view && view->object == nullptr && contains(baseEvents(), "clear") && contains(baseEvents(), "paused:1"));
        }
        // the stat migration check box is blocked out without a terminal, without the novice skill, and when the designer styles himself
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.d->setRecipient(NetworkId(c_otherId));                                                                           // no terminal
            UIWidget *statOverlay = dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("gm.Overlay"));
            CHECK(statOverlay && statOverlay->IsVisible());
        }
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.w.host.hasNovice = false;
            f.d->setTerminal(NetworkId(c_tentId));
            f.d->setRecipient(NetworkId(c_otherId));
            UIWidget *statOverlay = dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("gm.Overlay"));
            CHECK(statOverlay && statOverlay->IsVisible());
        }
        // single player: the player is his own recipient (setRecipient runs setupPage again, the session is replaced)
        {
            DesignerFixture f;
            if (!f.d)
                return;
            f.w.host.singlePlayer = true;
            f.d->setTerminal(NetworkId(c_tentId));
            f.d->setRecipient(NetworkId(c_otherId));
            CHECK(f.d->getRecipientId() == NetworkId(c_playerId) && f.d->getRecipientCreature() == f.w.player);
            CHECK(f.w.host.infoBoxes.empty());
            SharedImageDesignerManager::Session s = f.session();
            CHECK(s.designerId == NetworkId(c_playerId) && s.recipientId == NetworkId(c_playerId));
            UIWidget *statOverlay = dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("gm.Overlay"));
            CHECK(statOverlay && statOverlay->IsVisible());                                                                    // he works on himself: no stat migration
        }
    }

    void testDesignerEvents()
    {
        std::printf("-- SwgCuiImageDesignerDesigner: text box, check boxes, slider, hair, buttons\n");
        ConfigFile cfg;
        cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\nimageDesignerCosmeticSessionTimeSeconds=30\n", "", "test");
        ConfigSharedGame::install(cfg);
        DesignerFixture f(designerMods());
        if (!f.d)
            return;
        SwgCuiImageDesignerDesigner &d = *f.d;
        d.setRecipient(NetworkId(c_otherId));
        f.w.host.sent.clear();
        CHECK(!d.isForceUpdate());

        // OnTextboxChanged: the price, never negative
        d.getCostTextBox()->SetText(W("-5"));
        d.OnTextboxChanged(d.getCostTextBox());
        CHECK(f.session().designerRequiredCredits == 0 && d.isForceUpdate());
        d.getCostTextBox()->SetText(W("40"));
        d.OnTextboxChanged(d.getCostTextBox());
        CHECK(f.session().designerRequiredCredits == 40);

        // updateTimeLeft / isEnoughMoneyOffered through update: the commit button needs the offered money (offeredMoney text) to cover the price
        d.update(1.0f);
        CHECK(!d.getButtonCommit()->IsEnabled());                                                                              // offered 0 < 40
        CHECK(!d.isForceUpdate());                                                                                             // update sent the change and reset the flag
        CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x238 && f.w.host.sent[0].fields.designerRequiredCredits == 40 && !f.w.host.sent[0].fields.accepted);
        SharedImageDesignerManager::Session payload = f.session();
        payload.recipientPaidCredits = 60;
        d.onImageDesignerChangeReceived(payload);                                                                              // the recipient's offer arrives
        CHECK(N(d.getOfferedMoney()->GetText()) == "60");
        payload.designerId = NetworkId(55);
        payload.recipientPaidCredits = 99;
        d.onImageDesignerChangeReceived(payload);                                                                              // someone else's session
        CHECK(N(d.getOfferedMoney()->GetText()) == "60");
        d.update(1.0f);
        CHECK(d.getButtonCommit()->IsEnabled());

        // holo emotes
        UICheckbox *hearts = d.getHoloEmoteCheckbox(15);
        UICheckbox *beehive = d.getHoloEmoteCheckbox(0);
        hearts->SetChecked(true, false);
        d.OnCheckboxSet(hearts);
        CHECK(f.session().holoEmote == "holoEmoteHearts" && hearts->IsChecked() && !beehive->IsChecked() && !d.getHoloEmoteNoneCheck()->IsChecked() && d.isForceUpdate());
        d.update(0.0f);
        d.OnCheckboxUnset(hearts);
        CHECK(f.session().holoEmote.empty() && d.isForceUpdate());
        d.update(0.0f);

        // the stat migration check box: a recipient without wounds may migrate stats; the session becomes a stat migration (type 2); unchecking recomputes
        // the design type from the changes (cosmetic here)
        d.getCheckboxDoStatMigration()->SetChecked(true, false);
        d.OnCheckboxSet(d.getCheckboxDoStatMigration());
        CHECK(f.session().statMigration && f.session().designType == SharedImageDesignerManagerSession::DT_STAT_MIGRATION && d.isForceUpdate());
        d.update(0.0f);
        d.getCheckboxDoStatMigration()->SetChecked(false, false);
        d.OnCheckboxUnset(d.getCheckboxDoStatMigration());
        CHECK(!f.session().statMigration && f.session().designType == SharedImageDesignerManagerSession::DT_COSMETIC && d.isForceUpdate());
        d.update(0.0f);

        // a recipient with wounds: refused with the wounded message, unchecked again (with the callback), the session is not changed
        {
            std::vector<int> wounds(9, 0);
            wounds[2] = 3;
            CreatureObject *wounded = makeCreature(c_otherId + 200, std::map<std::string, int>(), wounds);
            d.setRecipient(wounded->getNetworkId());
            CHECK(d.getRecipientCreature() == wounded && f.session().recipientId == wounded->getNetworkId());
            f.w.host.systemMessages.clear();
            d.getCheckboxDoStatMigration()->SetChecked(true, false);
            d.OnCheckboxSet(d.getCheckboxDoStatMigration());
            CHECK(!d.getCheckboxDoStatMigration()->IsChecked());
            CHECK(f.w.host.systemMessages.size() == 1 && f.w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::imagedesigner_wounded_can_not_migrate_stats()));
            CHECK(!f.session().statMigration && f.session().designType == SharedImageDesignerManagerSession::DT_COSMETIC);
            d.setRecipient(NetworkId(c_otherId));
            d.update(0.0f);
        }

        // OnSliderbarChanged: the morph parameter of the slider gets the value (data value / discrete range) in the session, the base class sees the change afterwards
        // (the parameter joins its map of pending changes).  The group "body" with the one horizontal parameter "height" is put into the base class by hand (the
        // customization tables are not installed here); setGroup names the first slider page after the parameter.
        {
            Object owner;
            CustomizationData *cd = new CustomizationData(owner);
            cd->fetch();
            cd->addVariableTakeOwnership("vs", new BasicRangedIntCustomizationVariable(0, 0, 101));
            CustomizationMorphParameter param(*cd, makeCustomization("height", "vs"));
            param.isDiscrete = true;
            param.discreteRange = 100;
            param.current = 0.9f;
            param.theDefault = 0.25f;
            SwgCuiAvatarCustomizationBase::CustomizationGroup group;
            group.name = U("body");
            group.horizontal.push_back(param);
            d.getCustomizationGroupsForTest().push_back(group);
            d.setGroup("body");
            CHECK(d.peekGroup() == "body");
            UISliderbar *slider = dynamic_cast<UISliderbar *>(f.p->GetObjectFromPath("pageMorph.h.height.slider"));
            CHECK(slider != nullptr);
            UIWidget *overlay = dynamic_cast<UIWidget *>(f.p->GetObjectFromPath("pageMorph.h.height.Overlay"));
            CHECK(overlay != nullptr);
            if (slider && overlay)
            {
                // the slider is blacked out unless the change is valid for the designer (isMorphChangeValid is false without the tables); the other pages have no parameter
                CHECK(overlay->IsVisible());
                CHECK(d.getHairPageOverlay()->IsVisible());                                                                    // the body group is not the hair group
                slider->SetUpperLimit(100, false);
                slider->SetValue(75, false);
                CHECK(d.getMorphParameterModificationMap().empty());
                d.OnSliderbarChanged(slider);
                CHECK(f.session().morphChanges.size() == 1 && near(f.session().morphChanges["height"], 0.75f) && d.isForceUpdate());
                CHECK(d.getMorphParameterModificationMap().size() == 1 && near(d.getMorphParameterModificationMap().begin()->second, 0.75f));      // the base class saw it
                d.OnSliderbarChanged(nullptr);                                                                                 // ignored: not even the base class is called
                d.OnSliderbarChanged(d.getCostTextBox());                                                                      // not a slider: ignored
                CHECK(d.getMorphParameterModificationMap().size() == 1 && f.session().morphChanges.size() == 1);
                d.update(0.0f);
            }
            cd->release();
        }

        // the hair page: a new hair is a session change, the color palettes are checked
        {
            d.OnVolumePageSelectionChanged(d.getHairVolumePage());                                                            // the base class does nothing without a player in the view
            CHECK(f.session().newHairSet && d.isForceUpdate());
            d.update(0.0f);
        }

        // colour picker changes (update): the two pickers of the base class are inactive and unchanged, so the session keeps its index changes; they have no palette
        // yet, so the column and range setup leaves them alone
        {
            CHECK(d.getColorPicker(0) && !d.getColorPicker(0)->isActive() && !d.getColorPicker(0)->hasPalette());
            const int rangeMax = d.getColorPicker(0)->getRangeMax();
            d.update(0.0f);
            CHECK(f.session().indexChanges.empty());
            d.updateSelectedHairColorState();
            CHECK(d.getColorPicker(0)->getRangeMax() == rangeMax);
        }

        // revert: the base class resets (every parameter goes back to its default), check boxes and the session fall back to the cosmetic default, the hair is
        // replaced by the original (none)
        CHECK(d.getCustomizationGroups().size() == 1 && d.getCustomizationGroups()[0].horizontal[0].current == 0.9f);
        f.w.host.hairCalls.clear();
        {
            SharedImageDesignerManager::Session s = f.session();
            s.designType = 1;
            s.newHairSet = true;
            s.newHairAsset = "x";
            s.accepted = true;
            s.statMigration = true;
            s.morphChanges["height"] = 0.5f;
            s.indexChanges["skin"] = 2;
            s.holoEmote = "holoEmoteHearts";
            SharedImageDesignerManager::updateSession(s);
            d.getCheckboxDoStatMigration()->SetChecked(true, false);
            hearts->SetChecked(true, false);
        }
        d.OnButtonPressed(d.getButtonRevert());
        {
            SharedImageDesignerManager::Session s = f.session();
            CHECK(s.designType == 0 && !s.newHairSet && s.newHairAsset.empty() && !s.accepted && !s.statMigration && s.morphChanges.empty() && s.indexChanges.empty() && s.holoEmote.empty());
            CHECK(!d.getCheckboxDoStatMigration()->IsChecked() && !hearts->IsChecked() && d.getHoloEmoteNoneCheck()->IsChecked());
            CHECK(d.isForceUpdate());
            CHECK(f.w.host.hairCalls.size() == 1 && f.w.host.hairCalls[0].doll == d.getPaperDoll() && f.w.host.hairCalls[0].hair == nullptr && !f.w.host.hairCalls[0].deleteOld);
            CHECK(d.getCustomizationGroups()[0].horizontal[0].current == 0.25f && d.peekGroup() == "body");
        }
        d.update(0.0f);

        // commit: the final message (origin designer, accepted) is sent, the window is committed and closes without a reject message
        f.w.host.sent.clear();
        d.OnButtonPressed(d.getButtonCommit());
        CHECK(d.isCommitted());
        CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x238 && f.w.host.sent[0].fields.accepted && f.w.host.sent[0].fields.origin == 0);
    }

    void testDesignerClose()
    {
        std::printf("-- SwgCuiImageDesignerDesigner: cancel, close, cancel message, combat, tent\n");
        ConfigFile cfg;
        cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\n", "", "test");
        ConfigSharedGame::install(cfg);
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.d->setRecipient(NetworkId(c_otherId));
            f.w.host.sent.clear();
            f.d->OnButtonPressed(f.d->getButtonCancel());                                                                      // close without commit: the reject message
            SharedImageDesignerManager::Session s;
            CHECK(!SharedImageDesignerManager::getSession(NetworkId(c_playerId), s));
            CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x239 && f.w.host.sent[0].sender == c_playerId && f.w.host.sent[0].fields.origin == 0 && !f.w.host.sent[0].fields.accepted);
            CHECK(f.w.host.sent[0].fields.recipientId == NetworkId(c_otherId));
        }
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.d->setRecipient(NetworkId(c_otherId));
            f.w.host.sent.clear();
            SharedImageDesignerManager::Session s = f.session();
            SharedImageDesignerManager::Session other = s;
            other.designerId = NetworkId(55);
            f.d->onImageDesignerCancelReceived(other);                                                                          // another designer
            CHECK(!f.d->isCommitted());
            f.d->onImageDesignerCancelReceived(s);                                                                              // the recipient cancelled
            CHECK(f.d->isCommitted() && !SharedImageDesignerManager::getSession(NetworkId(c_playerId), s) && f.w.host.sent.empty());   // no reject: committed
        }
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.d->update(1.0f);                                                                                                  // no recipient: returns
            f.d->setRecipient(NetworkId(c_otherId));
            f.w.host.sent.clear();
            f.w.host.inCombat.insert(f.w.player);
            f.d->update(1.0f);
            CHECK(f.w.host.systemMessages.size() == 1 && f.w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::canceled_session_by_entering_combat()));
            CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x239);
        }
        {
            DesignerFixture f(designerMods());
            if (!f.d)
                return;
            f.d->setTerminal(NetworkId(c_tentId));
            f.d->setRecipient(NetworkId(c_otherId));                                                                            // the constructor reset the tent timers
            f.w.host.sent.clear();
            f.w.host.systemMessages.clear();
            f.d->update(6.0f);                                                                                                  // 6 > 5: the first warning
            CHECK(f.w.host.systemMessages.size() == 1 && f.w.host.systemMessages[0] == localized(CuiStringIdsImageDesigner::return_to_tent_warning_prose()) + "#25");
            CHECK(f.w.host.sent.size() == 0);
            f.d->update(25.0f);                                                                                                 // 31 > 30: cancelled
            CHECK(f.w.host.systemMessages.size() == 2 && f.w.host.systemMessages[1] == localized(CuiStringIdsImageDesigner::canceled_session_by_leaving_tent()));
            CHECK(f.w.host.sent.size() == 1 && f.w.host.sent[0].messageId == 0x239);
        }
    }

    void testSetup()
    {
        std::printf("-- SwgCuiImageDesignerSetup\n");
        CHECK(std::string(SwgCuiImageDesignerSetup::MediatorNames::Designer) == "WS_ImageDesignerDesigner" && std::string(SwgCuiImageDesignerSetup::MediatorNames::Recipient) == "WS_ImageDesignerRecipient");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    BasicRangedIntCustomizationVariable::install();
    CustomizationData::install();
    SharedImageDesignerManager::install();
    SharedImageDesignerManager::setTimeSource(&timeSource);
    ProsePackageManagerClient::setHost(&s_proseHost);
    {
        ConfigFile cfg;
        cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\n", "", "test");
        ConfigSharedGame::install(cfg);
    }
    testParseTwoTokens();
    testMorphParameter();
    testManager();
    ClientImageDesignerManager::install();         // the windows read the designer's skill mods through the manager
    testMessages();
    testRecipientConstruction();
    testRecipientSession();
    testRecipientCancel();
    testDesignerConstruction();
    testDesignerSetup();
    testDesignerEvents();
    testDesignerClose();
    testSetup();
    std::printf("w9_17_imagedesigner_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
