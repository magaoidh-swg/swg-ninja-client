// SwgCuiToolbarHost.cpp -- see SwgCuiToolbarHost.h.
#include "SwgCuiToolbarHost.h"

#include "Log.h"
#include "UIEffector.h"
#include "UIWidget.h"

#include <cstdio>

namespace
{
    SwgCuiToolbarHost::Services s_services;
    std::set<std::string> s_unimplemented;
}

SwgCuiToolbarHost::Services &SwgCuiToolbarHost::services()
{
    return s_services;
}

void SwgCuiToolbarHost::reset()
{
    s_services = Services();
    s_unimplemented.clear();
}

void SwgCuiToolbarHost::reportUnimplemented(const char *what)
{
    // into the client log, as SwgCuiCoreHost::reportUnimplemented does (stderr reaches no log in the live client)
    if (s_unimplemented.insert(what).second)
        Log::write("UNIMPLEMENTED: %s", what);
}

const std::set<std::string> &SwgCuiToolbarHost::unimplementedReports()
{
    return s_unimplemented;
}

void SwgCuiToolbarHost::clearUnimplementedReports()
{
    s_unimplemented.clear();
}

void SwgCuiToolbarHost::executeEffector(UIBaseObject *effector, UIWidget *target)        // UIWidget::ExecuteEffector
{
    if (!effector)
        return;
    if (s_services.executeEffector)
        s_services.executeEffector(*effector);
    else if (target && effector->IsA(TUIEffector))
        target->ExecuteEffector(static_cast<UIEffector &>(*effector));
}

void SwgCuiToolbarHost::cancelEffector(UIBaseObject *effector, UIWidget *target)         // UIWidget::CancelEffector
{
    if (!effector)
        return;
    if (s_services.cancelEffector)
        s_services.cancelEffector(*effector);
    else if (target && effector->IsA(TUIEffector))
        target->CancelEffector(static_cast<UIEffector &>(*effector));
}

void SwgCuiToolbarHost::settingsSaveInteger(const std::string &owner, const std::string &name, int value)      // CuiSettings
{
    if (s_services.settingsSaveInteger)
        s_services.settingsSaveInteger(owner, name, value);
    else
        reportUnimplemented("CuiSettings::saveInteger (hook not installed)");
}

void SwgCuiToolbarHost::settingsSaveData(const std::string &owner, const std::string &name, const std::string &value)
{
    if (s_services.settingsSaveData)
        s_services.settingsSaveData(owner, name, value);
    else
        reportUnimplemented("CuiSettings::saveData (hook not installed)");
}

bool SwgCuiToolbarHost::settingsLoadInteger(const std::string &owner, const std::string &name, int &value)
{
    if (s_services.settingsLoadInteger)
        return s_services.settingsLoadInteger(owner, name, value);
    reportUnimplemented("CuiSettings::loadInteger (hook not installed)");
    return false;
}

bool SwgCuiToolbarHost::settingsLoadData(const std::string &owner, const std::string &name, std::string &value)
{
    if (s_services.settingsLoadData)
        return s_services.settingsLoadData(owner, name, value);
    reportUnimplemented("CuiSettings::loadData (hook not installed)");
    return false;
}

void SwgCuiToolbarHost::addAction(const std::string &id, Action *action)                                       // CuiActionManager::addAction
{
    if (s_services.addAction)
        s_services.addAction(id, action, false);
    else
        reportUnimplemented("CuiActionManager::addAction (hook not installed)");
}

void SwgCuiToolbarHost::removeAction(Action *action)
{
    if (s_services.removeAction)
        s_services.removeAction(action);
    else
        reportUnimplemented("CuiActionManager::removeAction (hook not installed)");
}

void SwgCuiToolbarHost::performAction(const std::string &id, const Unicode::String &params)
{
    if (s_services.performAction)
        s_services.performAction(id, params);
    else
        reportUnimplemented("CuiActionManager::performAction (hook not installed)");
}
