// CuiConsentManager.cpp -- see CuiConsentManager.h.
#include "CuiConsentManager.h"

#include "CuiConsent.h"
#include "CuiMediatorHost.h"
#include "UIPage.h"
#include "UITypes.h"

#include <map>
#include <utility>

namespace
{
    typedef std::map<int, CuiConsentManager::CallbackFunction> ConsentMap;
    typedef std::map<int, CuiConsent *> WidgetMap;

    ConsentMap s_consentMap;           // the callback of every local request waiting for its answer
    WidgetMap s_widgetMap;             // the window of every request, by id
    WidgetMap s_placementMap;          // the window at every placement slot
    int s_nextId = 0;

    CuiWorkspaceHost *getGameWorkspace()
    {
        CuiMediatorHost::Services &host = CuiMediatorHost::services();
        if (!host.getGameWorkspace)
        {
            CuiMediatorHost::reportUnimplemented("CuiConsentManager: CuiWorkspace::getGameWorkspace (CuiMediatorHost::getGameWorkspace) is not installed: no consent window is shown");
            return nullptr;
        }
        return host.getGameWorkspace();
    }
}

int CuiConsentManager::askLocalConsent(const Unicode::String &question, CallbackFunction callback)
{
    const int newId = s_nextId++;
    s_consentMap.insert(std::make_pair(newId, callback));
    showConsentWindow(question, newId, true);
    return newId;
}

void CuiConsentManager::showConsentWindow(const Unicode::String &question, int id, bool clientOnly)
{
    CuiWorkspaceHost *const workspace = getGameWorkspace();
    if (!workspace)
        return;
    CuiConsent *const consent = CuiConsent::createInto(workspace->getPage());      // the workspace's page, +0x18
    if (!consent)
    {
        CuiMediatorHost::reportUnimplemented("CuiConsentManager::showConsentWindow: the page /PDA.Consent could not be copied into the game workspace (the image would crash here)");
        return;
    }
    consent->setQuestion(question);
    consent->setId(id);
    consent->setClientOnly(clientOnly);
    consent->activate();
    consent->setStickyVisible(true);
    consent->setEnabled(true);
    workspace->addMediator(*consent);
    s_widgetMap.insert(std::make_pair(id, consent));

    int placement = 0;
    while (s_placementMap.find(placement) != s_placementMap.end())           // the lowest open placement
        ++placement;
    s_placementMap.insert(std::make_pair(placement, consent));
    setWindowAtPlacement(consent, placement);
}

void CuiConsentManager::setWindowAtPlacement(CuiConsent *consent, int placement)
{
    const UIScalar position = (placement % 10 + 5) * 20;                     // 100 + 20 * (placement % 10) for x and y
    const UIPoint finalPlacement(position, position);
    UIPage &page = consent->getPage();
    if (CuiWorkspaceHost *const workspace = consent->getContainingWorkspace())      // +0x2c
        workspace->autoPositionMovingRect(page, UIRect(finalPlacement, page.GetSize()), false);
    else
        page.SetLocation(finalPlacement, false);
}

void CuiConsentManager::handleResponse(int id, bool response)
{
    const ConsentMap::iterator found = s_consentMap.find(id);
    if (found == s_consentMap.end())
        return;
    const CallbackFunction func = found->second;
    s_consentMap.erase(found);

    CuiConsent *window = nullptr;
    const WidgetMap::iterator widget = s_widgetMap.find(id);                 // the image reads the node without testing it
    if (widget != s_widgetMap.end())
    {
        window = widget->second;
        s_widgetMap.erase(widget);
    }
    for (WidgetMap::iterator placement = s_placementMap.begin(); placement != s_placementMap.end(); ++placement)
        if (placement->second == window)
        {
            s_placementMap.erase(placement);                                 // the node free - 1
            break;
        }

    if (func)
        func(id, response);
}

void CuiConsentManager::dismissLocalConsentRequest(int id)
{
    const WidgetMap::iterator widget = s_widgetMap.find(id);
    if (widget == s_widgetMap.end())
        return;
    CuiConsent *const window = widget->second;
    s_widgetMap.erase(widget);
    const ConsentMap::iterator callback = s_consentMap.find(id);
    if (callback != s_consentMap.end())
        s_consentMap.erase(callback);
    window->deactivate();
}

int CuiConsentManager::getNextId() { return s_nextId; }
size_t CuiConsentManager::getConsentCount() { return s_consentMap.size(); }
size_t CuiConsentManager::getWidgetCount() { return s_widgetMap.size(); }
size_t CuiConsentManager::getPlacementCount() { return s_placementMap.size(); }

CuiConsent *CuiConsentManager::findWindow(int id)
{
    const WidgetMap::const_iterator widget = s_widgetMap.find(id);
    return widget == s_widgetMap.end() ? nullptr : widget->second;
}

void CuiConsentManager::resetForTest()
{
    s_consentMap.clear();
    s_widgetMap.clear();
    s_placementMap.clear();
    s_nextId = 0;
}
