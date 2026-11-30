// No sockets, native windows, GPU, input or desktop clipboard. Incoming bytes
// use the same GameMessageEnvelope and global dispatcher as the live connection.
#include "TestHarness.h"
#include "CreationTestSupport.h"
#include "CreationNetworkBindings.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "CuiCachedAvatarManager.h"
#include "CuiLoginManager.h"
#include "CuiMessageBox.h"
#include "CuiMediator.h"
#include "CuiLoadingManager.h"
#include "SwgCuiAvatarSelection.h"
#include "ClientLoginMessages.h"
#include "LoginMessages.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "Transceiver.h"
#include "UIManager.h"
#include "Watcher.h"
#include "AbstractFile.h"
#include "LocalizationManager.h"
#include "DataTableManager.h"
#include "UIDataSourceContainer.h"
#include "UITableModelDefault.h"
#include <cstdio>
#include <vector>

using namespace CreationTest;
namespace
{
    typedef SwgCuiAvatarCreationHelper Helper;
    struct NullFileFactory : AbstractFileFactory { AbstractFile *createFile(const char *,const char *) override { return nullptr; } };
    StringIdWire sid(const char *text) { StringIdWire s; s.table="ui"; s.text=text; return s; }
    struct Observer
    {
        MessageDispatch::Callback callback;
        std::vector<bool> finished;
        int aborted=0, names=0;
        Observer() {
            callback.connect(*this,&Observer::onFinished,static_cast<Helper::Messages::CreationFinished *>(nullptr));
            callback.connect(*this,&Observer::onAbort,static_cast<Helper::Messages::Aborted *>(nullptr));
            callback.connect(*this,&Observer::onName,static_cast<Helper::Messages::RandomNameChanged *>(nullptr));
        }
        void onFinished(bool b) { finished.push_back(b); }
        void onAbort(bool) { ++aborted; }
        void onName(const Unicode::String &) { ++names; }
    };
    void receivePacked(MessageDispatch::Emitter &connection, const Archive::ByteStream &packed)
    {
        // ClientGameNetworkConnection::onReceive constructs this envelope
        // from the serialized header, then Emitter dispatches by the CRC type.
        uint16_t count=0; uint32_t type=0;
        CHECK(GameNetworkMessage::peekHeader(packed.getBuffer(),packed.getSize(),count,type));
        GameMessageEnvelope envelope(type,packed);
        connection.emitMessage(envelope);
    }
    template<class M> void receive(MessageDispatch::Emitter &connection, const M &message)
    {
        receivePacked(connection,message.pack());
    }
    UIPage *makeMessageBoxRoot()
    {
        const char *doc="<Page Name='root' Size='800,600'><Page Name='MsgBox' Size='800,600'><Page Name='InnerPage' Size='300,200'>"
            "<Composite Name='comp' Size='260,160'><Composite Name='cButtons' Size='200,30'><Button Name='b' Size='40,20'/></Composite>"
            "<Page Name='pText' Size='240,100'><Text Name='text' Size='220,80'/><Scrollbar Name='scroll' Size='20,80'/></Page>"
            "<Runner Name='runner' Size='100,10'/></Composite><Page Name='bg'><Page Name='mmc'><Button Name='close'/></Page></Page>"
            "</Page></Page></Page>";
        return loadPage(doc,nullptr);
    }
    void testCharacterListSelection(UIPage &root, int64_t id)
    {
        // Real table + mediator, with transport and persistence recorded at the
        // application seams. Calling update changes loading flags only: no render.
        UIPage *page=loadPage("<Page Name='selection'><Data Name='CodeData' ViewerWidget='viewer' textName='name' "
            "buttonNext='next' buttonPrev='prev' buttonCreate='create' buttonDelete='delete' deleteConfirmation='confirm' table='table'/>"
            "<Viewer Name='viewer'/><Text Name='name'/><Button Name='next'/><Button Name='prev'/><Button Name='create'/><Button Name='delete'/>"
            "<Table Name='table'/><Page Name='confirm'><Data Name='CodeData' buttonOk='ok' buttonCancel='cancel' textBoxAvatar='avatar' "
            "textInstructions='instructions'/><Button Name='ok'/><Button Name='cancel'/><Textbox Name='avatar'/><Text Name='instructions'/></Page></Page>",nullptr);
        CHECK(page!=nullptr); root.AddChild(page);
        auto *table=static_cast<UITable *>(page->GetObjectFromPath("table",TUITable));
        auto *container=new UIDataSourceContainer;
        for(int c=0;c<4;++c) {
            auto *column=new UIDataSource; column->SetName("col"+std::to_string(c));
            column->SetProperty(UILowerString("Type"),W("text")); container->AddChild(column);
        }
        auto *model=new UITableModelDefault; model->SetDataSourceContainer(container); table->SetTableModel(model);
        auto &login=SwgCuiLoginHost::services();
        login.tableGetModel=[](UIWidget &w){return static_cast<UITableModelDefault *>(static_cast<UITable &>(w).GetTableModel());};
        login.tableGetLastSelectedRow=[](UIWidget &w){return static_cast<int>(static_cast<UITable &>(w).GetLastSelectedRow());};
        login.tableSelectRow=[](UIWidget &w,int row){static_cast<UITable &>(w).SelectRow(row);};
        login.tableLink=[](UIWidget &){};
        int64_t sentId=0; bool selected=false;
        const auto previousSend=login.send;
        login.send=[&](const GameNetworkMessage &m,bool reliable) {
            if(const auto *select=dynamic_cast<const SelectCharacter *>(&m)) {sentId=select->getId(); CHECK(reliable);}
            else if(previousSend) previousSend(m,reliable);
        };
        login.saveMachineOptions=[]{};
        login.setCharacterSelectedFlag=[&](bool b){selected=b;};
        auto *selection=new SwgCuiAvatarSelection(*page); selection->fetch();
        selection->refresh(true);
        CHECK(model->GetRowCount()==1 && selection->prepareSelection(true));
        CHECK(selection->getSelectedAvatar().networkId.getValue()==id);
        selection->requestNext(); CHECK(selection->isSelectionRequestPending());
        selection->update(0.0f);
        CHECK(sentId==id && selected && selection->isWaitingForScene());
        CuiLoadingManager::setFullscreenLoadingEnabled(false);
        selection->release(); login.send=previousSend;
        login.setCharacterSelectedFlag={};
    }
    void testProtocol()
    {
        World world; installWorld(world);
        MessageDispatch::Emitter connection;
        CuiLoginManager::install();
        std::vector<LoginEnumCluster::ClusterData> clusters(1);
        clusters[0].clusterId=7; clusters[0].clusterName="OfflineCluster";
        receive(connection,LoginEnumCluster(clusters,2));
        auto *cluster=CuiLoginManager::findClusterInfo(7); CHECK(cluster!=nullptr);
        cluster->online=true; cluster->setAddress("offline.invalid"); cluster->setPort(44463);
        SwgCuiLoginHost::services().connectToConnectionServer=[](const std::string &,unsigned short,const std::string &){};
        CuiLoginManager::connectToCluster(*cluster); // recording hook, no socket
        CuiCachedAvatarManager::setRootDirectory("creation_network_test_root/");
        UIPage *root=makeMessageBoxRoot(); CHECK(root!=nullptr);
        UIManager::gUIManager().SetRootPage(root);
        CuiMessageBox::install(); Helper::install(); Observer observer;
        auto *creature=world.make("object/creature/player/shared_human_female.iff");
        auto *hair=world.make("object/tangible/hair/human/shared_hair_human_female_s01.iff");
        creature->name=U("Nira Example"); creature->customization="body bytes"; creature->hair=hair; hair->customization="hair bytes";
        Helper::setCreature(creature); Helper::setProfession("artisan");
        Helper::setBiography(U("offline test")); Helper::setStartingPlanet("bestine");
        world.newbieTutorial=true;
        // A random name response is accepted only for the current species and
        // the original ui:name_approved identifier.
        Helper::requestRandomName(true);
        CHECK(world.randomNameRequests.size()==1);
        receive(connection,ClientRandomNameResponse("object/creature/player/twilek_female.iff",U("Wrong Race"),sid("name_approved")));
        CHECK(observer.names==0 && Helper::getRandomName().empty());
        receive(connection,ClientRandomNameResponse("object/creature/player/human_female.iff",U("Invalid Name"),sid("name_declined_in_use")));
        CHECK(observer.names==0 && Helper::getRandomName().empty());
        receive(connection,ClientRandomNameResponse("object/creature/player/human_female.iff",U("Nira Example"),sid("name_approved")));
        CHECK(observer.names==1 && Helper::getRandomName()==U("Nira Example"));
        CHECK(!Helper::finishCreation());
        CHECK(Helper::isWaitingForCreation() && world.createMessages.size()==1);
        if(!world.createMessages.empty()) {
            const auto &m=world.createMessages.back();
            CHECK(m.appearanceData=="body bytes" && m.hairData=="hair bytes");
            CHECK(m.raceTemplate=="object/creature/player/human_female.iff");
            CHECK(m.profession=="artisan" && m.startingLocation=="bestine" && m.newbie);
        }
        // One outstanding creation is not sent twice. A server failure closes
        // its wait box and leaves the active preview available for a retry.
        CHECK(!Helper::finishCreation() && world.createMessages.size()==1);
        receive(connection,ClientCreateCharacterFailed(U("Nira Example"),sid("name_declined_in_use")));
        CHECK(observer.finished.size()==1 && !observer.finished[0]);
        CHECK(!Helper::isWaitingForCreation() && Helper::getCreature()==creature);
        CHECK(CuiLoginManager::getAvatarCount()==0);
        CHECK(!Helper::finishCreation() && world.createMessages.size()==2);
        auto *box=static_cast<CuiMessageBox *>(Helper::getWaitingBox(0)); CHECK(box!=nullptr);
        if(box) {
            auto *close=dynamic_cast<UIWidget *>(box->getInnerPage()->GetObjectFromPath("bg.mmc.close",TUIButton));
            CHECK(close!=nullptr);
            box->OnButtonPressed(close);
        }
        CHECK(observer.aborted==1 && !Helper::isWaitingForCreation());
        // Original Listener handles a late success even after cancel
        // rejecting it as stale would diverge from the original protocol flow.
        auto &login=SwgCuiLoginHost::services();
        int idDuringSave=0; const int originalId=creature->id;
        login.getObjectTemplateName=[&](void *p){idDuringSave=C(p)->id;return C(p)->templateName;};
        login.getCustomizationData=[](void *p){return C(p)->customization;};
        login.getWornItems=[](void *){return std::vector<SwgCuiLoginHost::Services::WornItem>();};
        SwgCuiCreationHost::services().getCreatureNetworkId=[](const void *p){return static_cast<int64_t>(C(p)->id);};
        SwgCuiCreationHost::services().setCreatureNetworkId=[](void *p,int64_t id){C(p)->id=static_cast<int>(id);};
        // Independent Core3 ClientCreateCharacterSuccess.h wire fixture:
        // operand count 2, opcode 0x1db575cc, little-endian uint64 server id.
        const unsigned char core3Success[]={2,0,0xcc,0x75,0xb5,0x1d,1,0,1,0,0,0,0,0};
        const auto success=ClientCreateCharacterSuccess(0x10001).pack();
        CHECK(success.getSize()==sizeof(core3Success) && !std::memcmp(success.getBuffer(),core3Success,sizeof(core3Success)));
        Archive::ByteStream core3Reply; core3Reply.put(core3Success,sizeof(core3Success));
        receivePacked(connection,core3Reply);
        CHECK(idDuringSave==0x10001 && creature->id==originalId);
        CHECK(observer.finished.size()==2 && observer.finished.back());
        CHECK(CuiLoginManager::getAvatarCount()==1);
        std::vector<CuiLoginManager::AvatarInfo> avatars; CuiLoginManager::getAvatars(avatars);
        CHECK(!avatars.empty() && avatars[0].name==creature->name && avatars[0].templateName==creature->templateName);
        testCharacterListSelection(*root,0x10001);
        Helper::purgePool(true); Helper::remove();
        const size_t finished=observer.finished.size();
        receive(connection,ClientCreateCharacterFailed(U("ignored"),sid("name_declined_in_use")));
        CHECK(observer.finished.size()==finished); // receiver unsubscribed
        CuiMessageBox::remove(); UIManager::gUIManager().SetRootPage(nullptr);
        CuiLoginManager::remove(); CuiCachedAvatarManager::setRootDirectory("");
        for(auto *p:world.all) delete p;
    }
    void testActiveWatcher()
    {
        SwgCuiCreationHost::reset(); SwgCuiLoginHost::reset();
        CreationNetworkBindings::install(); CHECK(CreationNetworkBindings::isInstalled());
        Helper::install();
        Object *object=new Object();
        Helper::setCreature(object);
        CHECK(Helper::getCreature()==object);
        CHECK(object->getWatchedByList().getCount()==1);
        Object *replacement=new Object();
        CHECK(Helper::setCreature(replacement)==object);
        CHECK(object->getWatchedByList().getCount()==0 && replacement->getWatchedByList().getCount()==1);
        delete object;
        CHECK(Helper::getCreature()==replacement);
        CreationNetworkBindings::remove(); CHECK(!CreationNetworkBindings::isInstalled());
        CHECK(!SwgCuiCreationHost::services().createCreatureWatcher && !SwgCuiCreationHost::services().setCreatureNetworkId);
        // The active reference owns its saved accessor/deleter even after host
        // layering is removed, just as the original static watcher remains live.
        delete replacement;
        CHECK(Helper::getCreature()==nullptr);
        // Pool intentionally remains raw, as in the original. remove destroys only
        // its vector; do not purge an externally deleted pool entry.
        Helper::remove();
        SwgCuiCreationHost::reset();
    }
}
int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int,const char *text){std::printf("[report] %s\n",text);});
    Unicode::UnicodeNarrowStringVector locales; locales.push_back("en");
    LocalizationManager::install(new NullFileFactory,locales,false);
    DataTableManager::install(false);
    std::puts("creation network: foundation");
    PerThreadData::install(); Transform::install(); MemoryBlockManager::install(false); Object::install(false);
    try { std::puts("creation network: protocol"); testProtocol();
        std::puts("creation network: active watcher"); testActiveWatcher(); }
    catch(const std::exception &e) { ++TestHarness::failures(); std::printf("exception: %s\n",e.what()); }
    std::printf("%d checks, %d failures\n",TestHarness::checks(),TestHarness::failures());
    return TestHarness::failures()?1:0;
}
