// CuiDataDrivenPageManager.cpp -- see CuiDataDrivenPageManager.h.
#include "CuiDataDrivenPageManager.h"

#include "ByteStream.h"
#include "CuiDataDrivenPage.h"
#include "CuiMediatorHost.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "Message.h"
#include "Receiver.h"
#include "SuiMessages.h"
#include "UIManager.h"
#include "UIPage.h"

#include <map>

namespace
{
    const char *const cs_createPage = "SuiCreatePageMessage";
    const char *const cs_forceClosePage = "SuiForceClosePage";
    const char *const cs_updatePage = "SuiUpdatePageMessage";
    const char *const cs_sceneChanged = "Game::SCENE_CHANGED";

    std::map<int, CuiDataDrivenPage *> s_pages;
    bool s_installed = false;

    // vtable (deleting destructor, receiveMessage)
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener()                                                      // the Receiver is built there
        {
            connectToMessage(cs_createPage);
            connectToMessage(cs_forceClosePage);
            connectToMessage(cs_updatePage);
            connectToMessage(cs_sceneChanged);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            CuiDataDrivenPageManager::handleMessage(message);
        }
    };

    Listener *s_listener = nullptr;
}

SuiPageData CuiDataDrivenPageManager::toPageData(const SuiWire::PageData &wire)
{
    Archive::ByteStream bytes;
    SuiWire::put(bytes, wire);
    Archive::ReadIterator source = bytes.begin();
    SuiPageData result;
    result.get(source);
    return result;
}

void CuiDataDrivenPageManager::install()
{
    s_listener = new Listener;
    s_installed = true;
}

void CuiDataDrivenPageManager::remove()
{
    delete s_listener;
    s_listener = nullptr;
    s_installed = false;
    for (std::map<int, CuiDataDrivenPage *>::iterator it = s_pages.begin(); it != s_pages.end(); ++it)
        it->second->release();
    s_pages.clear();                                                    // (the original keeps the stale entries)
}

bool CuiDataDrivenPageManager::isInstalled() { return s_installed; }

MessageDispatch::Receiver *CuiDataDrivenPageManager::getReceiver() { return s_listener; }

CuiDataDrivenPage *CuiDataDrivenPageManager::findPage(int pageId)
{
    const std::map<int, CuiDataDrivenPage *>::const_iterator it = s_pages.find(pageId);
    return it == s_pages.end() ? nullptr : it->second;
}

int CuiDataDrivenPageManager::getPageCount() { return static_cast<int>(s_pages.size()); }

void CuiDataDrivenPageManager::createPage(const SuiPageData &pageData)
{
    const std::string &name = pageData.getPageName();
    const int pageId = pageData.getPageId();
    UIBaseObject *const found = UIManager::gUIManager().GetObjectFromPath(name.c_str(), TUIPage);
    if (!found)
    {
        Warning("Bad DataDriven page name <%s> given", name.c_str());
        return;
    }
    UIPage *const copy = dynamic_cast<UIPage *>(found->DuplicateObject());   // vtable slot 27
    if (!copy)
        return;

    CuiDataDrivenPage *const page = new CuiDataDrivenPage(std::string(), *copy, pageId);   // the original passes an empty name
    page->processPageData(pageData);
    s_pages[pageId] = page;
    page->fetch();
    CuiWorkspaceHost *const workspace = CuiMediatorHost::services().getGameWorkspace ? CuiMediatorHost::services().getGameWorkspace() : nullptr;
    if (workspace)
    {
        workspace->addMediator(*page);
        page->activate(nullptr);
        page->setEnabled(true);
        workspace->focusMediator(*page, true);
    }
    copy->Link();                                                       // vtable slot 26
}

void CuiDataDrivenPageManager::closePage(int pageId)
{
    const std::map<int, CuiDataDrivenPage *>::iterator it = s_pages.find(pageId);
    if (it != s_pages.end())
        removePage(*it->second, false);
}

void CuiDataDrivenPageManager::updatePage(const SuiPageData &pageData)
{
    const std::map<int, CuiDataDrivenPage *>::iterator it = s_pages.find(pageData.getPageId());
    if (it != s_pages.end())
        it->second->processPageData(pageData);
}

void CuiDataDrivenPageManager::removePage(CuiDataDrivenPage &page, bool closeOnly)
{
    const int pageId = page.getPageId();
    if (s_pages.find(pageId) != s_pages.end())
    {
        s_pages.erase(pageId);                                          // every node of the id
        if (!closeOnly)
            page.closeThroughWorkspace();
        page.release();
    }
}

void CuiDataDrivenPageManager::closeAll()
{
    while (!s_pages.empty())
        closePage(s_pages.begin()->first);
}

void CuiDataDrivenPageManager::handleMessage(const MessageDispatch::MessageBase &message)
{
    if (message.isType(cs_createPage) || message.isType(cs_updatePage) || message.isType(cs_forceClosePage))
    {
        const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
        if (!envelope)
            return;
        Archive::ReadIterator source = envelope->getReadIterator();
        if (message.isType(cs_createPage))
        {
            const SuiCreatePageMessage create(source);
            createPage(toPageData(create.getPageData()));
        }
        else if (message.isType(cs_forceClosePage))
        {
            const SuiForceClosePage close(source);
            closePage(close.getPageId());
        }
        else
        {
            const SuiUpdatePageMessage update(source);
            updatePage(toPageData(update.getPageData()));
        }
        return;
    }
    if (message.isType(cs_sceneChanged))
        closeAll();
}
