// ServiceUiUtil.cpp -- see ServiceUiUtil.h.
#include "ServiceUiUtil.h"

#include "ServiceHost.h"
#include "CuiStringIdsCustomerService.h"
#include "CustomerServiceManager.h"
#include "UIPage.h"

// The beginning of every "report a player" button: the harassment buttons of the holocron, the service window, the ticket submission window
// and the "how to search" page all test the same two conditions before they start the harassment message.
bool ServiceUiUtil::checkCanReportHarassment()
{
    if (CustomerServiceManager::getServiceCategoryList().empty())                  // no connection to the customer service server (yet)
    {
        SwgCuiServiceHost::get().createInfoBox(CuiStringIdsCustomerService::server_no_connection().localize());
        return false;
    }
    const unsigned int tickets = static_cast<unsigned int>(CustomerServiceManager::getTicketList().size());
    if (tickets >= static_cast<unsigned int>(CustomerServiceManager::getMaximumNumberOfCustomerServiceTicketsAllowed()))
    {
        SwgCuiServiceHost::get().createInfoBox(CuiStringIdsCustomerService::harassment_ticket_limit().localize());
        return false;
    }
    return true;
}

UIPage *ServiceUiUtil::createWindowPage(UIPage &root, const char *path)
{
    UIBaseObject *const found = root.GetObjectFromPath(path, TUIPage);
    if (!found)
        return nullptr;
    UIPage *const page = static_cast<UIPage *>(found->DuplicateObject());                     // vtable +0x6c
    if (!page)
        return nullptr;
    root.AddChild(page);                                                                      // vtable +0x40
    root.MoveChild(page, UIBaseObject::Top);                                                  // vtable +100 (the child goes to the front)
    page->Link();                                                                             // vtable +0x68
    page->Center();
    return page;
}
