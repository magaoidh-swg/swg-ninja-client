// CuiDataDrivenPageManager.h -- creates, updates and closes the server driven (SUI) pages from the SuiCreatePageMessage / SuiUpdatePageMessage / SuiForceClosePage messages.
#ifndef SWG_CLIENT_CUIGAME_SUI_CUIDATADRIVENPAGEMANAGER_H
#define SWG_CLIENT_CUIGAME_SUI_CUIDATADRIVENPAGEMANAGER_H

#include "SuiPageData.h"

namespace MessageDispatch
{
    class Receiver;
    class MessageBase;
}

namespace SuiWire
{
    struct PageData;
}

class CuiDataDrivenPage;

namespace CuiDataDrivenPageManager
{
    void install();
    void remove();
    bool isInstalled();

    // "Bad DataDriven page name <%s> given" (Warning) and nothing else when the template page does not exist.  Otherwise a copy of the template page becomes
    // a CuiDataDrivenPage that is added to the game workspace, activated, enabled and focused.  A page with the same id that is already open is replaced in the map
    // (and not released), exactly like the original.
    void createPage(const SuiPageData &pageData);
    void closePage(int pageId);                                    // removePage(page, false) when the id is known
    void updatePage(const SuiPageData &pageData);                  // the page of the data's id (when open) processes the commands
    // takes the page out of the map; closeOnly = false also closes it through its workspace; then releases it
    void removePage(CuiDataDrivenPage &page, bool closeOnly);
    void closeAll();                                               // closePage for the first entry until the map is empty

    CuiDataDrivenPage *findPage(int pageId);
    int getPageCount();

    // the wire form -> the full class (the bytes SuiWire::put writes are the bytes SuiPageData::get reads)
    SuiPageData toPageData(const SuiWire::PageData &wire);

    // what the Listener does with a received message (the Listener itself is installed by install)
    void handleMessage(const MessageDispatch::MessageBase &message);
    MessageDispatch::Receiver *getReceiver();                      // for tests
}

#endif
