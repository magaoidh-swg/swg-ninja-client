// w9_04_creation_unit_test -- behaviour of the character creation flow with hand-derived expectations.
// The helper is exercised through the messages the original Listener receives (built with the real message classes), the screens through pages built from text with the
// real widgets (the 3D viewer is a stand-in) and a scripted world behind SwgCuiCreationHost.  No client install needed.  Credentials are never used here.
#include "TestHarness.h"
#include "CreationTestSupport.h"

#include "CuiCachedAvatarManager.h"
#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "Emitter.h"
#include "Fatal.h"
#include "Message.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiAvatarLocation2.h"
#include "SwgCuiAvatarSetupProf.h"
#include "SwgCuiAvatarSummary.h"
#include "SwgCuiBiographyEdit.h"
#include "SwgCuiCreationSetup.h"
#include "SwgCuiLoginConfig.h"
#include "Transceiver.h"
#include "UIMessage.h"
#include "UITableModelDefault.h"
#include "UIVolumePage.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

using namespace CreationTest;

namespace
{
    typedef SwgCuiAvatarCreationHelper Helper;

    // ---- a listener for the helper's transceivers -------------------------------------------------------------------------------------------------------
    struct Observer
    {
        std::vector<std::string> log;
        MessageDispatch::Callback callback;
        void finished(bool b) { log.push_back(std::string("finished:") + (b ? "1" : "0")); }
        void aborted(bool) { log.push_back("aborted"); }
        void randomName(const Unicode::String &n) { log.push_back("name:" + UN(n)); }
        Observer()
        {
            callback.connect(*this, &Observer::finished, static_cast<Helper::Messages::CreationFinished *>(nullptr));
            callback.connect(*this, &Observer::aborted, static_cast<Helper::Messages::Aborted *>(nullptr));
            callback.connect(*this, &Observer::randomName, static_cast<Helper::Messages::RandomNameChanged *>(nullptr));
        }
        std::string joined() const
        {
            std::string s;
            for (size_t i = 0; i < log.size(); ++i)
                s += (i ? "," : "") + log[i];
            return s;
        }
    };

    StringIdWire wire(const char *table, const char *text)
    {
        StringIdWire w;
        w.table = table;
        w.text = text;
        return w;
    }

    template <class M> void feed(const char *name, const M &m)
    {
        MessageDispatch::Message<Archive::ByteStream> message(name, m.pack());
        MessageDispatch::Emitter emitter;
        Helper::receiver()->receiveMessage(emitter, message);
    }

    // ================================================================================================================================ the helper
    void testConvertSharedToServer()
    {
        std::printf("-- convertSharedToServer\n");
        CHECK_EQ(Helper::convertSharedToServer("object/creature/player/shared_human_male.iff"), std::string("object/creature/player/human_male.iff"));
        CHECK_EQ(Helper::convertSharedToServer("object/tangible/hair/human/shared_hair_human_male_s01.iff"), std::string("object/tangible/hair/human/hair_human_male_s01.iff"));
        CHECK_EQ(Helper::convertSharedToServer("shared_x"), std::string("x"));
        // no "shared_": the original joins the whole name with substr(6) (pos = npos, pos + 7 wraps to 6 in 32 bits)
        CHECK_EQ(Helper::convertSharedToServer("abc/defghi.iff"), std::string("abc/defghi.iff") + std::string("fghi.iff"));
        CHECK_EQ(Helper::getPedestalOffsetFromTop(), -0.102509f);
    }

    void testFinishCreationAutomatic()
    {
        std::printf("-- finishCreation: no creature, the random name, the automatic creation\n");
        World w;
        installWorld(w);
        events().clear();
        Helper::install();
        CHECK(Helper::isInstalled());
        CHECK_EQ(Helper::getStartingPlanet(), std::string("bestine"));        // [ClientGame] defaultStartLocation
        // without a creature and not automatic: a warning, nothing is sent
        CHECK(!Helper::finishCreation(false));
        CHECK(w.createMessages.empty() && events().empty());
        // automatic with no random name yet: asks for one (the human male template) and waits
        CHECK(!Helper::finishCreation(true));
        CHECK_EQ(joined(), std::string("send:ClientRandomNameRequest"));
        CHECK_EQ(w.randomNameRequests.size(), static_cast<size_t>(1));
        CHECK_EQ(w.randomNameRequests[0], std::string("object/creature/player/human_male.iff"));
        // the answer arrives: the creation goes on with the human male, the profession artisan and the name
        events().clear();
        Observer observer;
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Quin Testa"), wire("ui", "name_approved")));
        CHECK_EQ(joined(), std::string("send:ClientCreateCharacter"));
        CHECK_EQ(w.createMessages.size(), static_cast<size_t>(1));
        if (w.createMessages.size() == 1)
        {
            const CreateRecord &m = w.createMessages[0];
            CHECK_EQ(UN(m.name), std::string("Quin Testa"));
            CHECK_EQ(m.raceTemplate, std::string("object/creature/player/human_male.iff"));
            CHECK_EQ(m.profession, std::string("artisan"));
            CHECK_EQ(m.startingLocation, std::string("bestine"));
            CHECK_EQ(m.appearanceData, std::string());
            CHECK_EQ(m.hairTemplate, std::string());
            CHECK_EQ(m.hairData, std::string());
            CHECK(m.height == 1.0f);
            CHECK(!m.jedi);
            CHECK(!m.newbie);
        }
        CHECK(Helper::isWaitingForCreation());
        CHECK_EQ(Helper::getProfession(), std::string("artisan"));
        Unicode::String autoName;
        CHECK(Helper::wasLastCreationAutomatic(autoName));
        CHECK_EQ(UN(autoName), std::string("Quin Testa"));
        CHECK_EQ(Helper::getRandomName() == U("Quin Testa"), true);
        Helper::purgePool(true);
        CHECK(Helper::getRandomName().empty() && Helper::getProfession().empty());
        Helper::remove();
        CHECK(!Helper::isInstalled());
    }

    void testFinishCreationWithCreature()
    {
        std::printf("-- finishCreation: a customised creature, the single player scene\n");
        World w;
        installWorld(w);
        events().clear();
        Helper::install();
        FakeCreature *hair = w.make("object/tangible/hair/human/shared_hair_human_male_s01.iff");
        hair->customization = "hairdata";
        FakeCreature *c = w.make("object/creature/player/shared_twilek_female.iff");
        c->name = U("Aya Secura");
        c->scale = 1.25f;
        c->customization = "cust";
        c->hair = hair;
        CHECK(Helper::setCreature(c) == nullptr);
        CHECK(!Helper::getCreatureCustomized());
        Helper::setCreatureCustomized(true);
        CHECK(Helper::getCreatureCustomized());
        Helper::setCreatureCustomized(false);
        CHECK_EQ(Helper::getPoolSize(), 1);
        CHECK(Helper::getCreature() == c);
        Helper::setProfession("scout");
        Helper::setBiography(U("born on Ryloth"));
        Helper::setStartingPlanet("coronet");
        w.newbieTutorial = true;
        Helper::setCreatingJedi(true);
        CHECK(Helper::isCreatingJedi());
        CHECK(!Helper::finishCreation());
        CHECK_EQ(w.createMessages.size(), static_cast<size_t>(1));
        if (w.createMessages.size() == 1)
        {
            const CreateRecord &m = w.createMessages[0];
            CHECK_EQ(UN(m.name), std::string("Aya Secura"));
            CHECK_EQ(m.raceTemplate, std::string("object/creature/player/twilek_female.iff"));
            CHECK_EQ(m.appearanceData, std::string("cust"));
            CHECK_EQ(m.hairTemplate, std::string("object/tangible/hair/human/hair_human_male_s01.iff"));
            CHECK_EQ(m.hairData, std::string("hairdata"));
            CHECK_EQ(m.profession, std::string("scout"));
            CHECK_EQ(m.startingLocation, std::string("coronet"));
            CHECK(m.height == 1.25f);
            CHECK(m.jedi);
            CHECK(m.newbie);
            CHECK_EQ(UN(m.biography), std::string("born on Ryloth"));
        }
        Unicode::String ignored;
        CHECK(!Helper::wasLastCreationAutomatic(ignored));
        Helper::setCreatingJedi(false);

        // a creature without customization data still goes out (with the warning of the original and an empty string)
        c->hasCustomization = false;
        w.createMessages.clear();
        Helper::finishCreation();
        CHECK_EQ(w.createMessages.size(), static_cast<size_t>(1));
        if (w.createMessages.size() == 1)
            CHECK_EQ(w.createMessages[0].appearanceData, std::string());

        // single player: the scene selection starts the scene, the creature leaves the pool and the pool is purged
        events().clear();
        w.createMessages.clear();
        std::string startedTemplate;
        void *startedCreature = nullptr;
        SwgCuiLoginHost::services().getSinglePlayer = []() { return true; };
        SwgCuiCreationHost::services().startScene = [&](const std::string &t, void *creature) { startedTemplate = t; startedCreature = creature; return true; };
        CHECK(Helper::finishCreation());
        CHECK_EQ(startedTemplate, std::string("object/creature/player/shared_twilek_female.iff"));
        CHECK(startedCreature == c);
        CHECK(Helper::getCreature() == nullptr && Helper::getPoolSize() == 0);
        CHECK(!c->destroyed);                                   // the scene owns it now
        CHECK(w.createMessages.empty());
        Helper::remove();
    }

    void testRandomNames()
    {
        std::printf("-- requestRandomName / onRandomNameReceived\n");
        World w;
        installWorld(w);
        events().clear();
        Helper::install();
        Observer observer;
        // without a creature (and not automatic) the request needs one
        Helper::requestRandomName(false);
        CHECK(events().empty());
        FakeCreature *c = w.make("object/creature/player/shared_human_male.iff");
        Helper::setCreature(c);
        Helper::requestRandomName(false);
        CHECK_EQ(w.randomNameRequests.size(), static_cast<size_t>(1));
        CHECK_EQ(w.randomNameRequests[0], std::string("object/creature/player/human_male.iff"));
        // a name for another template is refused and forgotten
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/wookiee_male.iff", U("Chewa"), wire("ui", "name_approved")));
        CHECK(Helper::getRandomName().empty());
        CHECK(observer.log.empty());
        // a name error is refused
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Badname"), wire("ui", "name_declined_fiction")));
        CHECK(Helper::getRandomName().empty());
        CHECK(observer.log.empty());
        // an empty name is refused without touching the stored name
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", Unicode::String(), wire("ui", "name_approved")));
        CHECK(Helper::getRandomName().empty());
        CHECK(observer.log.empty());
        // the good answer is stored and announced
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Jori Vance"), wire("ui", "name_approved")));
        CHECK(Helper::getRandomName() == U("Jori Vance"));
        CHECK_EQ(observer.joined(), std::string("name:Jori Vance"));
        // no creature any more: the stored name is dropped but the answer is still announced
        observer.log.clear();
        Helper::setCreature(nullptr);
        CHECK_EQ(Helper::getPoolSize(), 2);                       // also pushes a null creature that is not in the pool yet
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Lena Orrin"), wire("ui", "name_approved")));
        CHECK(Helper::getRandomName().empty());
        CHECK_EQ(observer.joined(), std::string("name:Lena Orrin"));
        Helper::purgePool(true);
        Helper::remove();
    }

    void testCreateReplies()
    {
        std::printf("-- ClientCreateCharacterSuccess / Failed, onCompleted\n");
        World w;
        installWorld(w);
        events().clear();
        CuiLoginManager::install();
        Helper::install();
        CuiCachedAvatarManager::setRootDirectory("w9_04_test_root/");
        SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
        login.getObjectTemplateName = [](void *p) { return C(p)->templateName; };
        login.getCustomizationData = [](void *p) { return C(p)->customization; };
        login.getWornItems = [](void *) { return std::vector<SwgCuiLoginHost::Services::WornItem>(); };
        Observer observer;
        FakeCreature *c = w.make("object/creature/player/shared_human_female.iff");
        c->name = U("Mara Jade");
        Helper::setCreature(c);
        feed("ClientCreateCharacterSuccess", ClientCreateCharacterSuccess(987654321LL));
        CHECK_EQ(observer.joined(), std::string("finished:1"));
        // the avatar was written to the cached avatar file of the account / cluster and registered with the manager
        std::ifstream file("w9_04_test_root/profiles/acct/TestCluster/987654321.ca", std::ios::binary);
        CHECK(file.good());
        CHECK_EQ(CuiLoginManager::getAvatarCount(), 1);
        std::vector<CuiLoginManager::AvatarInfo> avatars;
        CuiLoginManager::getAvatars(avatars);
        if (!avatars.empty())
        {
            CHECK(avatars[0].name == U("Mara Jade"));
            CHECK_EQ(avatars[0].templateName, std::string("object/creature/player/shared_human_female.iff"));
        }
        // the failure: no avatar, the finished message carries false
        observer.log.clear();
        feed("ClientCreateCharacterFailed", ClientCreateCharacterFailed(U("Mara Jade"), wire("ui", "name_declined_in_use")));
        CHECK_EQ(observer.joined(), std::string("finished:0"));
        CHECK_EQ(CuiLoginManager::getAvatarCount(), 1);
        Helper::purgePool(true);
        Helper::remove();
        CuiLoginManager::remove();
        CuiCachedAvatarManager::setRootDirectory("");
    }

    void testPool()
    {
        std::printf("-- the creature pool\n");
        World w;
        installWorld(w);
        events().clear();
        Helper::install();
        Helper::CreatureVector cv;
        Helper::getCreaturesFromPool(cv, 3);                      // an empty pool: a warning, nothing happens
        CHECK(cv.empty());
        FakeCreature *base = w.make("object/creature/player/shared_human_male.iff");
        base->name = U("Base");
        base->scale = 0.9f;
        base->customization = "baseCust";
        FakeCreature *hair = w.make("object/tangible/hair/human/shared_hair.iff");
        base->hair = hair;
        Helper::setCreature(base);
        Helper::setCreature(base);                                // a creature joins the pool once
        CHECK_EQ(Helper::getPoolSize(), 1);
        Helper::getCreaturesFromPool(cv, 3);
        CHECK_EQ(cv.size(), static_cast<size_t>(3));
        CHECK_EQ(Helper::getPoolSize(), 3);
        CHECK(cv[0] == base);
        for (size_t i = 1; i < cv.size(); ++i)
        {
            FakeCreature *d = C(cv[i]);
            CHECK(d != base);
            CHECK(d->name == U("Base"));
            CHECK(d->scale == 0.9f);
            CHECK_EQ(d->customization, std::string("baseCust"));
            CHECK(d->hair == hair);
            CHECK(d->concluded);                                  // duplicateCreature alters the copy and concludes
        }
        // the duplicates are altered by a random time in [0.1, 3.0] seconds
        bool altered = false;
        for (size_t i = 0; i < events().size(); ++i)
            altered = altered || events()[i] == "alter:ok";
        CHECK(altered);
        FakeCreature *d1 = C(cv[1]);
        FakeCreature *d2 = C(cv[2]);
        Helper::purgeExtraPoolMembers();
        CHECK_EQ(Helper::getPoolSize(), 1);
        CHECK(d1->destroyed && d2->destroyed && !base->destroyed);
        Helper::purgePool(false);
        CHECK(base->destroyed);
        CHECK(Helper::getCreature() == nullptr);
        CHECK_EQ(Helper::getPoolSize(), 0);
        // the pedestal is built once and kept until the pool is purged with the pedestal flag
        w.sent.clear();
        FakeCreature *pedestal = w.make("object/tangible/ui/shared_ui_char_cust_pedestal.iff");
        int created = 0;
        SwgCuiCreationHost::services().createPedestal = [&](const std::string &t) -> void * {
            ++created;
            CHECK_EQ(t, std::string("object/tangible/ui/shared_ui_char_cust_pedestal.iff"));
            return pedestal;
        };
        int destroyed = 0;
        SwgCuiCreationHost::services().destroyObject = [&](void *) { ++destroyed; };
        CHECK(Helper::getPedestal() == pedestal && Helper::getPedestal() == pedestal);
        CHECK_EQ(created, 1);
        Helper::purgePool(false);
        CHECK_EQ(destroyed, 0);
        Helper::purgePool(true);
        CHECK_EQ(destroyed, 1);
        Helper::remove();
    }

    void testMusicWaits()
    {
        std::printf("-- stopMusic / restartMusic\n");
        World w;
        installWorld(w);
        events().clear();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        double now = 0.0;
        double slept = 0.0;
        double altered = 0.0;
        int stops = 0;
        float lastFade = 0.0f;
        bool playing = true;
        h.getElapsedSeconds = [&]() { return now; };
        h.sleepMs = [&](int ms) { now += ms / 1000.0; slept += ms; };
        h.audioAlter = [&](float dt) { altered += dt; };
        h.stopMusicSound = [&](float fade) { ++stops; lastFade = fade; };
        h.isMusicPlaying = [&]() { return playing; };
        h.restartMainMusic = [&](bool) { record("restartMain"); };
        Helper::stopMusic(0.5f, true);
        CHECK_EQ(stops, 1);
        CHECK(lastFade == 0.5f);
        CHECK_EQ(joined(), std::string("restartMain"));
        CHECK(altered >= 0.5 && altered < 0.52);                  // audio is altered by the time that passed, in 5 ms steps, until the fade is over
        CHECK(slept >= 500.0);
        // restartMusic(onlyIfNotPlaying) does not stop a playing sound, but waits the second
        stops = 0;
        altered = 0.0;
        Helper::restartMusic(true);
        CHECK_EQ(stops, 0);
        CHECK(altered >= 1.0 && altered < 1.02);
        playing = false;
        Helper::restartMusic(true);
        CHECK_EQ(stops, 1);
        CHECK(lastFade == 1.0f);
        Helper::restartMusic(false);
        CHECK_EQ(stops, 2);
        // a zero fade does not wait at all
        altered = 0.0;
        Helper::stopMusic(0.0f, false);
        CHECK(altered == 0.0);
    }

    // ================================================================================================================================ the screens
    const char *const kSetupProfDoc =
        "<Page Name='top' Size='800,600'><Page Name='prof' Size='800,600'>"
        "<Data Name='CodeData' buttonBack='buttonBack' buttonNext='buttonNext' combo='combo' pageDescription='pageDescription' textDescription='pageDescription.textDescription'"
        " pageSkills='pageSkills' textSkills='pageSkills.textSkills' listSkills='pageSkills.listSkills' pageAttributes='pageAttributes' textAttributes='pageAttributes.textAttributes'"
        " tableAttributes='pageAttributes.tableAttributes' viewer='viewer'/>"
        "<Button Name='buttonBack'/><Button Name='buttonNext'/><ComboBox Name='combo' Size='100,20'/>"
        "<Page Name='pageDescription'><Text Name='textDescription'/></Page>"
        "<Page Name='pageSkills'><Text Name='textSkills'/><List Name='listSkills'/></Page>"
        "<Page Name='pageAttributes'><Text Name='textAttributes'/><Table Name='tableAttributes'/></Page>"
        "<Viewer Name='viewer'/></Page></Page>";

    void testSetupProf()
    {
        std::printf("-- SwgCuiAvatarSetupProf..\n");
        World w;
        installWorld(w);
        events().clear();
        Helper::install();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        h.getProfessionNames = []() { return std::vector<std::string>{ "artisan", "brawler", "jedi", "marksman" }; };
        h.professionSkillExists = [](const std::string &p) { return p != "brawler" ? true : false; };
        h.localizeSkillName = [](const std::string &s) { return U(("Name " + s).c_str()); };
        h.localizeSkillDescription = [](const std::string &s) { return U(("Desc " + s).c_str()); };
        h.setupPlayer = [](void *c, const std::string &profession) {
            C(c)->setupProfession = profession;
            C(c)->skills = { profession + "_novice", profession + "_basics" };
            C(c)->attributes[1] = 450;
        };
        h.findRandomEmote = [](const std::string &group, const std::string &profession, std::string &emote) {
            emote = group + "_" + profession;
            return profession != "marksman";
        };
        h.playEmote = [](void *c, const std::string &emote) { C(c)->emote = emote; record("emote:" + emote); };
        SwgCuiLoginHost::services().getSinglePlayer = []() { return true; };
        CuiLoginManager::install();
        CuiLoginManager::createSimulatedClusters();             // single player: canCreateRegularCharacter

        UIPage *page = loadPage(kSetupProfDoc, "prof");
        CHECK(page != nullptr);
        if (!page)
            return;
        FakeCreature *base = w.make("object/creature/player/shared_human_male.iff");
        Helper::setCreature(base);
        Helper::setProfession("marksman");
        SwgCuiAvatarSetupProf *m = new SwgCuiAvatarSetupProf(*page);
        m->fetch();
        events().clear();
        m->activate();
        // three of the four professions have a skill, "jedi" is skipped: the combo holds artisan, marksman ("brawler" has no skill and no row)
        CHECK_EQ(m->getCombo()->GetItemCount(), 2);
        CHECK_EQ(m->getCreatures().size(), static_cast<size_t>(2));
        UIData *first = m->getCombo()->GetDataAtIndex(0);
        UIData *second = m->getCombo()->GetDataAtIndex(1);
        CHECK(first && second);
        if (first && second)
        {
            CHECK_EQ(first->GetName(), std::string("artisan"));
            CHECK_EQ(second->GetName(), std::string("marksman"));
            UIString text;
            first->GetProperty(UIList::DataProperties::LOCALTEXT, text);
            CHECK_EQ(N(text), std::string("Name artisan"));
        }
        // the creatures: one pool member per profession (4 requested), set up with the profession and shown in the viewer
        CHECK_EQ(Helper::getPoolSize(), 4);
        CHECK_EQ(w.viewerObjects.size(), static_cast<size_t>(2));
        if (m->getCreatures().size() == 2)
        {
            CHECK_EQ(C(m->getCreatures()[0])->setupProfession, std::string("artisan"));
            CHECK_EQ(C(m->getCreatures()[1])->setupProfession, std::string("marksman"));
        }
        // the last profession is preselected and becomes the helper's profession and creature
        CHECK_EQ(m->getCombo()->GetSelectedIndex(), 1L);
        CHECK_EQ(Helper::getProfession(), std::string("marksman"));
        CHECK(Helper::getCreature() == m->getCreatures()[1]);
        CHECK_EQ(N(m->getTextDescription()->GetLocalText()), std::string("Desc marksman"));
        CHECK_EQ(m->getListSkills()->GetDataSource() ? m->getListSkills()->GetDataSource()->GetChildCount() : 0UL, 2UL);
        CHECK(!m->isTransitionFinished());
        CHECK(!m->getViewer()->IsVisible());                    // hidden until the details are available
        CHECK(m->isUpdating());

        // update: all detail levels available -> the transition is ready, the viewer shown with the camera at the biggest radius
        C(m->getCreatures()[0])->radius = 1.5f;
        C(m->getCreatures()[1])->radius = 2.5f;
        C(m->getCreatures()[1])->detailsAvailable = false;
        events().clear();
        m->update(0.1f);
        CHECK(!m->isTransitionFinished());
        C(m->getCreatures()[1])->detailsAvailable = true;
        m->update(0.1f);
        CHECK(m->isTransitionFinished());
        CHECK(m->getViewer()->IsVisible());
        CHECK(w.lookAt[0] == 0.0f && w.lookAt[1] == 2.5f && w.lookAt[2] == 0.0f);
        CHECK(joined().find("ready:AvatarSetupProf") != std::string::npos);
        events().clear();
        m->update(0.1f);                                       // once only
        CHECK(events().empty());

        // changing the combo: the new profession, the creature, the turntable and the emotes (accept for the new, reject for the old one)
        events().clear();
        m->getCombo()->SetSelectedIndex(0, true);
        CHECK_EQ(Helper::getProfession(), std::string("artisan"));
        CHECK(Helper::getCreature() == m->getCreatures()[0]);
        CHECK(joined().find("turnTo:0s") != std::string::npos);
        CHECK_EQ(C(m->getCreatures()[0])->emote, std::string("accept_artisan"));
        CHECK(C(m->getCreatures()[1])->emote.empty());           // the old (marksman) creature has no reject emote: findRandomEmote said no
        CHECK_EQ(N(m->getTextDescription()->GetLocalText()), std::string("Desc artisan"));
        // the arrow keys step through the professions with a wrap
        UIMessage key;
        key.Type = UIMessage::KeyDown;
        key.Keystroke = UIMessage::RightArrow;
        CHECK(!m->OnMessage(&m->getPage(), key));
        CHECK_EQ(m->getCombo()->GetSelectedIndex(), 1L);        // index 0 - 1 wraps to the last
        key.Keystroke = UIMessage::LeftArrow;
        CHECK(!m->OnMessage(&m->getPage(), key));
        CHECK_EQ(m->getCombo()->GetSelectedIndex(), 0L);        // 1 + 1 wraps to 0
        key.Keystroke = UIMessage::Enter;
        CHECK(m->OnMessage(&m->getPage(), key));
        // a click on a creature in the viewer selects its profession
        h.viewerGetObjectAt = [](void *, const SwgCuiCreationHost::Point &) -> void * { return nullptr; };
        UIMessage click;
        click.Type = UIMessage::LeftMouseDown;
        CHECK(m->OnMessage(m->getViewer(), click));
        void *target = m->getCreatures()[1];
        h.viewerGetObjectAt = [target](void *, const SwgCuiCreationHost::Point &) -> void * { return target; };
        CHECK(!m->OnMessage(m->getViewer(), click));
        CHECK_EQ(m->getCombo()->GetSelectedIndex(), 1L);

        // OnShow of the pages refreshes what they show
        m->getTextSkills()->SetLocalText(UIString());
        m->OnShow(dynamic_cast<UIWidget *>(page->GetChild("pageSkills")));
        CHECK(N(m->getTextSkills()->GetLocalText()).find("Desc ") == 0);
        m->getTextDescription()->SetLocalText(UIString());
        m->OnShow(dynamic_cast<UIWidget *>(page->GetChild("pageDescription")));
        CHECK_EQ(N(m->getTextDescription()->GetLocalText()), std::string("Desc ") + Helper::getProfession());
        // Next goes to the summary, Back removes the creatures from the viewer and returns to the appearance screen
        events().clear();
        m->OnButtonPressed(m->getButtonNext());
        CHECK_EQ(joined(), std::string("transition:AvatarSetupProf>AvatarSummary"));
        events().clear();
        CHECK_EQ(w.viewerObjects.size(), static_cast<size_t>(2));
        m->OnButtonPressed(m->getButtonBack());
        CHECK_EQ(joined(), std::string("transition:AvatarSetupProf>AvatarCustomize"));
        CHECK(w.viewerObjects.empty() && m->getCreatures().empty());

        m->deactivate();
        CHECK(!m->isUpdating());
        m->release();
        CuiMediator::garbageCollect(true);
        Helper::purgePool(true);
        Helper::remove();
        CuiLoginManager::remove();
    }

    const char *const kLocationDoc =
        "<Page Name='top' Size='800,600'><Page Name='loc' Size='800,600'>"
        "<Data Name='CodeData' buttonBack='buttonBack' buttonNext='buttonNext' volumeCities='volumeCities' text='text' textPlanet='textPlanet' viewer='viewer'/>"
        "<Button Name='buttonBack'/><Button Name='buttonNext'/><VolumePage Name='volumeCities' Size='300,100'/><Text Name='text'/><Text Name='textPlanet'/>"
        "<Viewer Name='viewer'/></Page></Page>";

    SwgCuiCreationHost::LocationStatus location(const char *name, const char *planet, bool available)
    {
        SwgCuiCreationHost::LocationStatus s;
        s.first.name = name;
        s.first.planet = planet;
        s.first.image = "/Styles.img";
        s.second = available;
        return s;
    }

    void testLocation2()
    {
        std::printf("-- SwgCuiAvatarLocation2..\n");
        World w;
        installWorld(w);
        events().clear();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        FakeCreature *tatooine = w.make("tatooine");
        FakeCreature *corellia = w.make("corellia");
        h.createPlanetObject = [&](const std::string &name) -> void * {
            record("planet:" + name);
            return name == "tatooine" ? tatooine : name == "corellia" ? corellia : nullptr;
        };
        h.getPlanetName = [](const void *p) { return C(p)->templateName; };
        h.getPlanetLocalizedName = [](const void *p) { return U(("Planet " + C(p)->templateName).c_str()); };
        h.getPlanetLocalizedDescription = [](const void *p) { return U(("About " + C(p)->templateName).c_str()); };
        h.destroyObject = [](void *p) { C(p)->destroyed = true; };
        h.getStartingLocations = []() {
            SwgCuiCreationHost::LocationStatusVector v;
            v.push_back(location("mos_eisley", "tatooine", true));
            v.push_back(location("bestine", "tatooine", false));
            v.push_back(location("coronet", "corellia", true));
            return v;
        };
        h.enqueueCommand = [](uint32_t hash, const Unicode::String &params) {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "command:%08x:", hash);
            record(std::string(buffer) + UN(params));
        };
        SwgCuiLoginHost::services().getSinglePlayer = []() { return true; };
        UIPage *page = loadPage(kLocationDoc, "loc");
        CHECK(page != nullptr);
        if (!page)
            return;
        w.turntableObjects = { tatooine, corellia };
        SwgCuiAvatarLocation2 *m = new SwgCuiAvatarLocation2(*page);
        m->fetch();
        m->activate();
        // single player: the starting locations of the manager, one planet object per planet (tatooine once)
        CHECK_EQ(m->getPlanets().size(), static_cast<size_t>(2));
        CHECK_EQ(w.viewerObjects.size(), static_cast<size_t>(2));
        CHECK(m->findLocationStatus("tatooine", 1) != nullptr && m->findLocationStatus("tatooine", 1)->first.name == "bestine");
        CHECK(m->findLocationStatus("tatooine", 2) == nullptr && m->findLocationStatus("nowhere", 0) == nullptr);
        // planet 0 is selected: its two cities, the first selected
        CHECK_EQ(m->getVolumeCities()->GetChildCount(), 2UL);
        CHECK_EQ(m->getSelectedLocation(), std::string("mos_eisley"));
        CHECK(m->isSelectedLocationAvailable());
        CHECK_EQ(N(m->getTextPlanet()->GetLocalText()), std::string("Planet tatooine"));
        CHECK(m->getButtonNext()->IsEnabled());
        // the unavailable city: greyed out and described with the "unavailable" prefix
        m->getVolumeCities()->SetSelectionIndex(1);
        CHECK_EQ(m->getSelectedLocation(), std::string("bestine"));
        CHECK(!m->isSelectedLocationAvailable());
        events().clear();
        m->OnButtonPressed(m->getButtonNext());                  // an info box (none here: no message box page), no command
        CHECK(events().empty());
        // Next on an available city sends the command with the city name
        m->getVolumeCities()->SetSelectionIndex(0);
        m->OnVolumePageSelectionChanged(m->getVolumeCities());
        m->OnButtonPressed(m->getButtonNext());
        CHECK_EQ(events().size(), static_cast<size_t>(1));
        if (!events().empty())
            CHECK_EQ(events()[0].substr(events()[0].size() - 10), std::string("mos_eisley"));
        // the second planet
        m->selectPlanet(1, true);
        CHECK_EQ(m->getVolumeCities()->GetChildCount(), 1UL);
        CHECK_EQ(N(m->getTextPlanet()->GetLocalText()), std::string("Planet corellia"));
        // a click on a planet in the viewer selects it
        void *target = tatooine;
        h.viewerGetObjectAt = [target](void *, const SwgCuiCreationHost::Point &) -> void * { return target; };
        UIMessage click;
        click.Type = UIMessage::LeftMouseDown;
        events().clear();
        CHECK(!m->OnMessage(m->getViewer(), click));
        CHECK_EQ(joined(), std::string("turnTo:0s"));
        // the server's answer: refused -> an info box; accepted -> finishing, further Next presses only wait
        std::pair<std::string, bool> refused("mos_eisley", false);
        m->onStartingLocationSelectionResult(refused);
        CHECK(!m->isFinishing());
        std::pair<std::string, bool> accepted("mos_eisley", true);
        m->onStartingLocationSelectionResult(accepted);
        CHECK(m->isFinishing());
        // the locations pushed by the server replace the list
        SwgCuiCreationHost::LocationStatusVector v;
        v.push_back(location("coronet", "corellia", true));
        m->onStartingLocationsReceived(v);
        CHECK_EQ(m->getPlanets().size(), static_cast<size_t>(1));
        CHECK_EQ(m->getVolumeCities()->GetChildCount(), 1UL);
        // deactivating deletes the planet objects
        m->deactivate();
        CHECK(m->getPlanets().empty());
        CHECK(corellia->destroyed);
        m->release();
        CuiMediator::garbageCollect(true);
    }

    const char *const kSummaryDoc =
        "<Page Name='top' Size='800,600'><Page Name='sum' Size='800,600'>"
        "<Data Name='CodeData' buttonBack='buttonBack' buttonNext='buttonNext' buttonRandomName='buttonRandomName' textboxName='textboxName' textboxSurname='textboxSurname'"
        " textBio='textBio' tabs='tabs' checkNewbieTutorial='checkNewbieTutorial' viewer='viewer' pageattributes='pageattributes' pageskills='pageskills'"
        " OneNameTemplates='wookiee_male wookiee_female'/>"
        "<Button Name='buttonBack'/><Button Name='buttonNext'/><Button Name='buttonRandomName'/><Textbox Name='textboxName'/><Textbox Name='textboxSurname'/>"
        "<Text Name='textBio'/><TabbedPane Name='tabs'/><Checkbox Name='checkNewbieTutorial'/><Viewer Name='viewer'/><Page Name='pageattributes'/><Page Name='pageskills'/>"
        "</Page></Page>";

    void testSummary()
    {
        std::printf("-- SwgCuiAvatarSummary..\n");
        World w;
        installWorld(w);
        events().clear();
        Helper::install();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        h.getPlayerName = []() { return std::string("player"); };
        h.creatureWidgetCreate = [](void *, bool skills) -> void * { static int a, s; return skills ? static_cast<void *>(&s) : static_cast<void *>(&a); };
        h.creatureWidgetUpdate = [](void *, void *) { record("widgetUpdate"); };
        h.creatureWidgetActivate = [](void *) { record("widgetActivate"); };
        h.creatureWidgetDeactivate = [](void *) { record("widgetDeactivate"); };
        h.activateMediator = [](const char *name) { record(std::string("activate:") + name); };
        UIPage *page = loadPage(kSummaryDoc, "sum");
        CHECK(page != nullptr);
        if (!page)
            return;
        FakeCreature *c = w.make("object/creature/player/shared_human_male.iff");
        Helper::setCreature(c);
        Helper::setProfession("artisan");
        Helper::setBiography(U("my bio"));
        w.newbieTutorial = true;
        SwgCuiAvatarSummary *m = new SwgCuiAvatarSummary(*page);
        m->fetch();
        CHECK_EQ(m->getOneNameTemplates().size(), static_cast<size_t>(2));
        if (m->getOneNameTemplates().size() == 2)
            CHECK_EQ(m->getOneNameTemplates()[0], std::string("object/creature/player/shared_wookiee_female.iff"));    // sorted
        // multiplayer: the creature gets the random name as its default name; the check box shows the preference
        Helper::setCreature(nullptr);
        Helper::setCreature(c);
        Observer observer;
        // a random name from the server before the screen is active (stored by the helper)
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Quin Testa"), wire("ui", "name_approved")));
        events().clear();
        m->activate();
        CHECK_EQ(N(m->getTextBio()->GetLocalText()), std::string("my bio"));
        CHECK(m->getCheckNewbieTutorial()->IsChecked());
        CHECK(c->name == U("Quin Testa"));
        CHECK_EQ(N(m->getTextboxName()->GetLocalText()), std::string("Quin"));
        CHECK_EQ(N(m->getTextboxSurname()->GetLocalText()), std::string("Testa"));
        CHECK(m->getTextboxSurname()->IsVisible());
        CHECK_EQ(w.viewerObjects.size(), static_cast<size_t>(1));
        CHECK(m->isUpdating());
        CHECK(joined().find("ready:AvatarSummary") != std::string::npos);
        // a random name arriving while the screen is active updates the boxes and the creature unless the user typed
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Jori Vance"), wire("ui", "name_approved")));
        CHECK_EQ(N(m->getTextboxName()->GetLocalText()), std::string("Jori"));
        CHECK(c->name == U("Jori Vance"));
        m->setNameModified(true);
        feed("ClientRandomNameResponse", ClientRandomNameResponse("object/creature/player/human_male.iff", U("Lena Orrin"), wire("ui", "name_approved")));
        CHECK_EQ(N(m->getTextboxName()->GetLocalText()), std::string("Jori"));
        // a Wookiee has one name: the surname box hides
        FakeCreature *chewie = w.make("object/creature/player/shared_wookiee_male.iff");
        Helper::setCreature(chewie);
        m->deactivate();
        m->activate();
        CHECK(!m->getTextboxSurname()->IsVisible());
        Helper::setCreature(c);
        m->deactivate();
        m->activate();
        CHECK(m->getTextboxSurname()->IsVisible());

        // Next with a space in the first name is refused before anything is sent
        events().clear();
        m->getTextboxName()->SetLocalText(W("Two Words"));
        m->getTextboxSurname()->SetLocalText(W("Okay"));
        m->OnButtonPressed(m->getButtonNext());
        CHECK(w.createMessages.empty());
        m->getTextboxName()->SetLocalText(W("Fine"));
        m->getTextboxSurname()->SetLocalText(W("Sur name"));
        m->OnButtonPressed(m->getButtonNext());
        CHECK(w.createMessages.empty());
        // a good name: the creature is named "first last", the biography and the tutorial preference are stored, ClientCreateCharacter goes out
        m->getTextboxName()->SetLocalText(W("  Fine "));
        m->getTextboxSurname()->SetLocalText(W("Surname"));
        m->getTextBio()->SetLocalText(W("new bio"));
        m->getCheckNewbieTutorial()->SetChecked(false, false);
        m->OnButtonPressed(m->getButtonNext());
        CHECK(c->name == U("Fine Surname"));
        CHECK(Helper::getBiography() == U("new bio"));
        CHECK(!w.newbieTutorial);
        CHECK_EQ(w.createMessages.size(), static_cast<size_t>(1));
        if (w.createMessages.size() == 1)
        {
            CHECK_EQ(UN(w.createMessages[0].name), std::string("Fine Surname"));
            CHECK_EQ(UN(w.createMessages[0].biography), std::string("new bio"));
            CHECK_EQ(w.createMessages[0].profession, std::string("artisan"));
        }
        // an empty surname leaves just the name
        m->getTextboxSurname()->SetLocalText(W(""));
        m->OnButtonPressed(m->getButtonBack());
        CHECK(c->name == U("Fine"));
        // Back returns to the profession screen; the random name button asks the server again
        CHECK(joined().find("transition:AvatarSummary>AvatarSetupProf") != std::string::npos);
        w.randomNameRequests.clear();
        m->setNameModified(true);
        m->OnButtonPressed(m->getButtonRandomName());
        CHECK(!m->isNameModified());
        CHECK_EQ(w.randomNameRequests.size(), static_cast<size_t>(1));

        // creation finished while the screen is active: update leaves for the avatar selection with the new avatar chosen for the auto connect
        events().clear();
        MessageDispatch::Emitter emitter;
        {
            MessageDispatch::Message<Archive::ByteStream> ok("ClientCreateCharacterSuccess", ClientCreateCharacterSuccess(42LL).pack());
            Helper::receiver()->receiveMessage(emitter, ok);
        }
        CHECK(m->isPendingCreationFinished());
        CuiLoginManager::install();
        m->update(0.1f);
        CHECK(!m->isPendingCreationFinished());
        CHECK_EQ(joined(), std::string("activate:AvatarSelection,widgetDeactivate,widgetDeactivate"));
        CHECK(!m->isActive());
        CHECK_EQ(SwgCuiLoginConfig::get().avatarName, std::string("Fine"));
        CHECK(SwgCuiLoginConfig::get().nextAutoConnectToGameServer);
        CHECK(SwgCuiLoginConfig::get().launcherAvatarName.empty());
        CHECK_EQ(Helper::getPoolSize(), 0);
        SwgCuiLoginConfig::get().nextAutoConnectToGameServer = false;
        CuiLoginManager::remove();

        // an abort (the wait box was cancelled): the connection server is dropped and the avatar selection comes back
        m->activate();
        events().clear();
        m->onCreationAborted(true);
        CHECK(m->isAborted());
        m->update(0.1f);
        CHECK_EQ(joined(), std::string("selectedFlag:0,disconnectConnectionServer,activate:AvatarSelection,widgetDeactivate,widgetDeactivate"));
        CHECK(!m->isActive());
        m->release();
        CuiMediator::garbageCollect(true);
        Helper::purgePool(true);
        Helper::remove();
    }

    void testCutString()
    {
        std::printf("-- SwgCuiAvatarSummary::cutString\n");
        Unicode::String a, b;
        CHECK_EQ(SwgCuiAvatarSummary::cutString(U("Jori Vance"), a, b), 2);
        CHECK(a == U("Jori") && b == U("Vance"));
        a.clear();
        b.clear();
        CHECK_EQ(SwgCuiAvatarSummary::cutString(U("Chewbacca"), a, b), 1);
        CHECK(a == U("Chewbacca") && b.empty());
        a.clear();
        b.clear();
        CHECK_EQ(SwgCuiAvatarSummary::cutString(U(""), a, b), 0);
        a.clear();
        b.clear();
        CHECK_EQ(SwgCuiAvatarSummary::cutString(U("A B C"), a, b), 2);
        CHECK(a == U("A") && b == U("B"));
    }

    const char *const kBiographyDoc =
        "<Page Name='top' Size='800,600'><Page Name='bio' Size='800,600'>"
        "<Data Name='CodeData' textBiography='textBiography' textCharacterName='textCharacterName' textStatus='textStatus' buttonSave='buttonSave' buttonCancel='buttonCancel'/>"
        "<Text Name='textBiography'/><Text Name='textCharacterName'/><Text Name='textStatus'/><Button Name='buttonSave'/><Button Name='buttonCancel'/></Page></Page>";

    struct BioWorld
    {
        FakeCreature creature;
        bool have = false;
        Unicode::String biography;
        int64_t id = 77;
        bool inRange = true;
    };

    void testBiographyEdit()
    {
        std::printf("-- SwgCuiBiographyEdit..\n");
        World w;
        installWorld(w);
        events().clear();
        SwgCuiCreationHost::Services &h = SwgCuiCreationHost::services();
        static BioWorld bio;
        bio = BioWorld();
        bio.creature.name = U("Target Person");
        bool admin = false;
        static int playerToken;
        h.isAdminEnabled = [&admin]() { return admin; };
        h.findPlayerObject = [](int64_t id) -> void * { return id == bio.id && bio.inRange ? &playerToken : nullptr; };
        h.isNetworkIdValid = [](int64_t id) { return id == bio.id && bio.inRange; };
        h.getPlayerCreature = [](const void *) -> void * { return &bio.creature; };
        h.getCreatureNetworkId = [](const void *) { return static_cast<int64_t>(555); };
        h.getCreatureLocalizedName = [](const void *) { return bio.creature.name; };
        h.playerHaveBiography = [](const void *) { return bio.have; };
        h.playerGetBiography = [](const void *) { return bio.biography; };
        h.playerSetHaveBiography = [](const void *, bool b) { bio.have = b; record(std::string("have:") + (b ? "1" : "0")); };
        h.enqueueCommandTarget = [](uint32_t hash, int64_t target, const Unicode::String &params) {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "command:%08x:%lld:", hash, static_cast<long long>(target));
            record(std::string(buffer) + UN(params));
        };
        UIPage *page = loadPage(kBiographyDoc, "bio");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiBiographyEdit *m = new SwgCuiBiographyEdit(*page);
        m->fetch();
        CHECK(m->hasState(CuiMediator::MS_closeable) && m->hasState(CuiMediator::MS_closeDeactivates) && !m->hasState(CuiMediator::MS_iconifiable));
        // not an administrator: everything is inert
        m->activate();
        CHECK(!m->isUpdating());
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_none);
        m->deactivate();
        admin = true;
        m->activate();
        CHECK(m->isUpdating());
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_waiting);
        // requesting: the player is looked up, the name shown, the request command sent to the creature's id with no parameter
        events().clear();
        bio.have = true;
        bio.biography = U("A long story.");
        CHECK(m->requestBiography(77));
        CHECK_EQ(N(m->getCharacterName()->GetLocalText()), std::string("Target Person"));
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_waiting);
        CHECK(!bio.have);
        CHECK_EQ(events().size(), static_cast<size_t>(2));
        if (events().size() == 2)
        {
            CHECK_EQ(events()[0], std::string("have:0"));
            CHECK(events()[1].find(":555:") != std::string::npos);
        }
        // the server's answer
        bio.have = true;
        std::pair<int64_t, const void *> msg(77, &playerToken);
        m->onBiographyRetrieved(msg);
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_success);
        CHECK_EQ(N(m->getBiographyText()->GetLocalText()), std::string("A long story."));
        m->update(0.1f);
        CHECK_EQ(N(m->getPageStatus()->GetLocalText()), std::string("Success!"));
        // out of range
        bio.inRange = false;
        m->update(0.1f);
        CHECK_EQ(N(m->getPageStatus()->GetLocalText()), std::string("Target out of range."));
        bio.inRange = true;
        // saving: unchanged text sends nothing, a changed text sends setBiographyAdmin with the new text and closes
        events().clear();
        m->OnButtonPressed(m->getSaveButton());
        CHECK(events().empty());
        m->getBiographyText()->SetLocalText(W("A changed story."));
        m->OnButtonPressed(m->getSaveButton());
        CHECK_EQ(events().size(), static_cast<size_t>(2));
        if (events().size() == 2)
            CHECK(events()[1].find(":555:A changed story.") != std::string::npos);
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_none);
        // timing out while waiting
        if (!m->isActive())
            m->activate();
        m->setStatus(SwgCuiBiographyEdit::BES_waiting);
        m->update(2.0f);
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_waiting);
        CHECK_EQ(N(m->getBiographyText()->GetLocalText()), std::string("Fetching biography..."));
        m->update(3.5f);
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_timedout);
        m->update(0.1f);
        CHECK_EQ(N(m->getPageStatus()->GetLocalText()), std::string("Timed Out?"));
        m->deactivate();
        CHECK(!m->isUpdating());
        CHECK_EQ(m->getStatus(), SwgCuiBiographyEdit::BES_none);
        m->release();
        CuiMediator::garbageCollect(true);
    }

    void testSetup()
    {
        std::printf("-- SwgCuiCreationSetup (the registrations)\n");
        CuiMediatorFactory::install();
        SwgCuiCreationSetup::installMediators();
        struct Expect { const char *name; const char *path; bool duplicateOnly; };
        const Expect expected[] = { { "WS_BiographyEdit", "/pda.EditBiography", true }, { "AvatarLocation2", "/AvLoc2", false }, { "AvatarSetupProf", "/AvSetupProf", false },
                                    { "AvatarSummary", "/AvSum", false } };
        for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
        {
            CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor(expected[i].name);
            CHECK(c != nullptr);
            if (c)
            {
                CHECK_EQ(c->getPath(), std::string(expected[i].path));
                CHECK_EQ(c->isDuplicateOnly(), expected[i].duplicateOnly);
            }
        }
        // a second call keeps the constructors
        CuiMediatorFactory::ConstructorBase *before = CuiMediatorFactory::findConstructor("AvatarSummary");
        SwgCuiCreationSetup::installMediators();
        CHECK(CuiMediatorFactory::findConstructor("AvatarSummary") == before);
        CuiMediatorFactory::remove();
    }
}

namespace
{
    void reportSink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_fatal)
            std::printf("   [FATAL] %s", text);
    }

    template <class F> void run(const char *name, F test)
    {
        try
        {
            test();
        }
        catch (const FatalException &e)
        {
            ++TestHarness::failures();
            std::printf("FAIL %s: Fatal: %s\n", name, e.what());
        }
        catch (const std::exception &e)
        {
            ++TestHarness::failures();
            std::printf("FAIL %s: exception: %s\n", name, e.what());
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(reportSink);
    FoundationDebug::setThrowOnFatal(true);
    run("convertSharedToServer", testConvertSharedToServer);
    run("finishCreationAutomatic", testFinishCreationAutomatic);
    run("finishCreationWithCreature", testFinishCreationWithCreature);
    run("randomNames", testRandomNames);
    run("createReplies", testCreateReplies);
    run("pool", testPool);
    run("musicWaits", testMusicWaits);
    run("setupProf", testSetupProf);
    run("location2", testLocation2);
    run("summary", testSummary);
    run("cutString", testCutString);
    run("biographyEdit", testBiographyEdit);
    run("setup", testSetup);
    SwgCuiCreationHost::reset();
    SwgCuiLoginHost::reset();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
