// CuiMediatorFactory.cpp -- see CuiMediatorFactory.h.
#include "CuiMediatorFactory.h"

#include "CuiManager.h"
#include "CuiMessageBox.h"

#include <cstring>
#include <map>

#ifdef _MSC_VER
#define SWG_STRICMP _stricmp
#define SWG_STRNICMP _strnicmp
#else
#include <strings.h>
#define SWG_STRICMP strcasecmp
#define SWG_STRNICMP strncasecmp
#endif

namespace
{
    // std::map comparator used by the original (is the CRT _stricmp)
    struct MediatorCompareNoCase
    {
        bool operator()(const std::string &a, const std::string &b) const { return SWG_STRICMP(a.c_str(), b.c_str()) < 0; }
    };

    typedef std::map<std::string, CuiMediatorFactory::ConstructorBase *, MediatorCompareNoCase> MediatorMap;
    typedef std::map<std::string, CuiMediator *, MediatorCompareNoCase> MediatorsActivatedMap;

    MediatorMap *s_mediators = nullptr;
    MediatorsActivatedMap *s_mediatorActivatedThisFrame = nullptr;
    bool s_deleting = false;

    CuiWorkspaceHost *gameWorkspace()
    {
        return CuiMediatorHost::services().getGameWorkspace ? CuiMediatorHost::services().getGameWorkspace() : nullptr;
    }
}

bool CuiMediatorFactory::ms_installed = false;

void CuiMediatorFactory::install()
{
    s_mediators = new MediatorMap;
    s_mediatorActivatedThisFrame = new MediatorsActivatedMap;
    ms_installed = true;
}

void CuiMediatorFactory::deleteMediators()
{
    s_deleting = true;
    for (MediatorMap::const_iterator it = s_mediators->begin(); it != s_mediators->end(); ++it)
        if (it->second)
            it->second->detachMediator();                                             // vtable +0x14
    s_deleting = false;
}

void CuiMediatorFactory::remove()
{
    if (!s_mediators)
        return;                                                                       // (not installed: the original is never called in this state)
    deleteMediators();
    for (MediatorMap::iterator it = s_mediators->begin(); it != s_mediators->end(); ++it)
        delete it->second;                                                            // vtable +0x10 (deleting destructor)
    delete s_mediators;
    s_mediators = nullptr;
    delete s_mediatorActivatedThisFrame;
    s_mediatorActivatedThisFrame = nullptr;
    ms_installed = false;
}

CuiMediatorFactory::ConstructorBase *CuiMediatorFactory::findConstructor(const char *namePtr)
{
    const MediatorMap::const_iterator it = s_mediators->find(namePtr);
    return it != s_mediators->end() ? it->second : nullptr;
}

CuiMediator *CuiMediatorFactory::create(const char *namePtr, UIPage &page)
{
    if (s_deleting)
        return nullptr;
    ConstructorBase *const ctor = findConstructor(namePtr);
    return ctor ? ctor->create(page) : nullptr;
}

CuiMediator *CuiMediatorFactory::get(const char *namePtr, bool create)
{
    if (s_deleting)
        return nullptr;
    ConstructorBase *const ctor = findConstructor(namePtr);
    if (!ctor)
        return nullptr;
    if (!ctor->isDuplicateOnly())
        return ctor->get(create);
    return getInWorkspace(namePtr, create, false, true);
}

bool CuiMediatorFactory::isValidName(const char *namePtr)
{
    return s_mediators->find(namePtr) != s_mediators->end();
}

CuiMediator *CuiMediatorFactory::activate(const char *namePtr, const char *previousMediatorNamePtr, bool create)
{
    ConstructorBase *const ctor = findConstructor(namePtr);
    if (ctor && ctor->isDuplicateOnly())
        return activateInWorkspace(namePtr, false, true);

    CuiMediator *const mediator = get(namePtr, create);
    if (mediator)
    {
        mediator->setPreviousMediator(previousMediatorNamePtr);
        mediator->activate(nullptr);
        CuiManager::raiseToTop();
        CuiMediator *const console = get("Console", false);   // CuiMediatorTypes::Console
        if (console && console->isActive())
            console->getPage().SetFocus();
        CuiMessageBox::ensureFocus();
    }
    return mediator;
}

bool CuiMediatorFactory::deactivate(const char *namePtr, bool create)
{
    ConstructorBase *const ctor = findConstructor(namePtr);
    if (ctor && ctor->isDuplicateOnly())
        return deactivateInWorkspace(namePtr) != nullptr;

    CuiMediator *const mediator = get(namePtr, create);
    if (!mediator)
        return false;
    mediator->deactivate();
    return true;
}

bool CuiMediatorFactory::toggle(const char *namePtr)
{
    CuiMediator *const mediator = get(namePtr, false);
    if (mediator && mediator->isActive())
    {
        deactivate(namePtr, true);
        return false;
    }
    activate(namePtr, nullptr, true);
    return true;
}

void CuiMediatorFactory::deactivateAll()
{
    for (MediatorMap::const_iterator it = s_mediators->begin(); it != s_mediators->end(); ++it)
        if (!it->second->isDuplicateOnly())
            if (CuiMediator *const mediator = it->second->get(false))
                mediator->deactivate();
}

bool CuiMediatorFactory::attemptRelease(const char *namePtr)
{
    const MediatorMap::const_iterator it = s_mediators->find(namePtr);
    if (it == s_mediators->end())
    {
        Warning("CuiMediatorFactory::attemptRelease failed [%s]", namePtr);
        return false;
    }
    ConstructorBase *const ctor = it->second;
    if (!ctor)
        return false;
    if (CuiMediator *const mediator = ctor->get(false))
        mediator->deactivate();
    ctor->detachMediator();
    return true;
}

void CuiMediatorFactory::addConstructor(const char *namePtr, ConstructorBase *constructor)
{
    // std::map::insert: an existing name keeps its constructor (the new one is not stored)
    s_mediators->insert(std::make_pair(std::string(namePtr), constructor));
}

void CuiMediatorFactory::getMediatorNames(std::vector<std::string> &result)
{
    for (MediatorMap::const_iterator it = s_mediators->begin(); it != s_mediators->end(); ++it)
        result.push_back(it->first);
}

void CuiMediatorFactory::getMediators(std::vector<CuiMediator *> &result)
{
    if (!s_mediators)
        return;
    for (MediatorMap::const_iterator it = s_mediators->begin(); it != s_mediators->end(); ++it)
        if (CuiMediator *const mediator = it->second->get(false))
            result.push_back(mediator);
}

bool CuiMediatorFactory::findMediatorCanonicalName(const std::string &name, std::string &canonicalName)
{
    for (MediatorMap::const_iterator it = s_mediators->begin(); it != s_mediators->end(); ++it)
        if (SWG_STRNICMP(name.c_str(), it->first.c_str(), name.size()) == 0)
        {
            canonicalName.assign(it->first);
            return true;
        }
    return false;
}

CuiMediator *CuiMediatorFactory::activateInWorkspace(const char *namePtr, bool ignoreExisting, bool settingsAutoSizeLocation)
{
    const MediatorsActivatedMap::const_iterator found = s_mediatorActivatedThisFrame->find(namePtr);
    if (found != s_mediatorActivatedThisFrame->end())
        return found->second;

    CuiWorkspaceHost *const workspace = gameWorkspace();
    CuiMediator *const mediator = getInWorkspace(namePtr, true, ignoreExisting, settingsAutoSizeLocation);
    if (!workspace || !mediator)
        return nullptr;

    if (workspace->hasMediator(*mediator) && !mediator->isOpenNextFrame())
        mediator->open();
    else
        mediator->openNextFrame();

    s_mediatorActivatedThisFrame->insert(std::make_pair(std::string(namePtr), mediator));
    return mediator;
}

CuiMediator *CuiMediatorFactory::deactivateInWorkspace(const char *namePtr)
{
    const MediatorsActivatedMap::iterator found = s_mediatorActivatedThisFrame->find(namePtr);
    if (found != s_mediatorActivatedThisFrame->end())
        s_mediatorActivatedThisFrame->erase(found);

    CuiMediator *const mediator = getInWorkspace(namePtr, false, false, true);
    if (mediator)
        mediator->closeNextFrame();
    return mediator;
}

CuiMediator *CuiMediatorFactory::toggleInWorkspace(const char *namePtr)
{
    CuiMediator *const mediator = getInWorkspace(namePtr, false, false, true);
    if (mediator && mediator->isActive())
        return deactivateInWorkspace(namePtr);
    return activateInWorkspace(namePtr, false, true);
}

CuiMediator *CuiMediatorFactory::getInWorkspace(const char *namePtr, bool create, bool ignoreExisting, bool settingsAutoSizeLocation)
{
    CuiWorkspaceHost *const workspace = gameWorkspace();
    if (!workspace)
        return nullptr;
    ConstructorBase *const ctor = findConstructor(namePtr);
    if (!ctor)
        return nullptr;

    if (!ignoreExisting)
        if (CuiMediator *const existing = workspace->findMediatorByType(ctor->getTypeId()))
            return existing;

    CuiMediator *mediator = nullptr;
    if (create)
    {
        mediator = ctor->createInto(workspace->getPage());
        if (mediator)
        {
            workspace->getPage().RemoveChild(&mediator->getPage());
            if (settingsAutoSizeLocation)
                mediator->setSettingsAutoSizeLocation(true, true);
        }
    }
    return mediator;
}

bool CuiMediatorFactory::test(std::string &result)
{
    std::vector<std::string> names;
    getMediatorNames(names);
    for (std::vector<std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
    {
        CuiMediator *const mediator = get(it->c_str(), true);
        mediator->activate(nullptr);
        if (mediator->test(result))
            return true;
        mediator->deactivate();
    }
    deleteMediators();
    return false;
}

void CuiMediatorFactory::clearActivatedThisFrame()
{
    if (s_mediatorActivatedThisFrame)
        s_mediatorActivatedThisFrame->clear();
}

UIPage *CuiMediatorFactory::duplicateInto(UIPage &parent, const char *path)
{
    UIBaseObject *const original = parent.GetObjectFromPath(path, TUIPage);
    if (!original)
    {
        // the UI library's warning callback (installed by CuiManager::install as the engine Warning)
        Warning("UIPage::DuplicateInto - Can't find the page at %s.", path);
        return nullptr;
    }
    UIBaseObject *const copy = original->DuplicateObject();                          // vtable +0x6c
    parent.AddChild(copy);                                                           // vtable +0x40
    parent.MoveChild(copy, UIBaseObject::Top);                                       // vtable +100, direction 2
    copy->Link();                                                                    // vtable +0x68
    return dynamic_cast<UIPage *>(copy);
}
