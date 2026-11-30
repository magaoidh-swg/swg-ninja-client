// SwgCuiLoginHost.cpp -- see SwgCuiLoginHost.h.
#include "SwgCuiLoginHost.h"

#include "CuiMediatorFactory.h"

#include <cstdio>

namespace
{
    SwgCuiLoginHost::Services s_services;
    std::set<std::string> s_unimplemented;
    bool s_jediOnly = false;
}

SwgCuiLoginHost::Services &SwgCuiLoginHost::services()
{
    return s_services;
}

void SwgCuiLoginHost::reset()
{
    s_services = Services();
    s_unimplemented.clear();
    s_jediOnly = false;
}

void SwgCuiLoginHost::reportUnimplemented(const char *what)
{
    if (s_unimplemented.insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

const std::set<std::string> &SwgCuiLoginHost::unimplementedReports()
{
    return s_unimplemented;
}

void SwgCuiLoginHost::clearUnimplementedReports()
{
    s_unimplemented.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiLoginHost::startTransition(const char *from, const char *to)
{
    if (s_services.startTransition)
    {
        s_services.startTransition(from, to);
        return;
    }
    CuiMediatorFactory::activate(to, nullptr, true);
    CuiMediatorFactory::deactivate(from, true);
}

void SwgCuiLoginHost::signalTransitionReady(const char *name)
{
    if (s_services.signalTransitionReady)
        s_services.signalTransitionReady(name);
    // no transition mediator: nothing to signal (the original does nothing when is null)
}

void SwgCuiLoginHost::setJediOnlyCharacterCreation(bool b)
{
    s_jediOnly = b;
}

bool SwgCuiLoginHost::getJediOnlyCharacterCreation()
{
    return s_jediOnly;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void *SwgCuiLoginHost::createInfoBox(const Unicode::String &text)
{
    if (s_services.createInfoBox)
        return s_services.createInfoBox(text);
    reportUnimplemented("CuiMessageBox::createInfoBox (hook not installed)");
    return nullptr;
}

void *SwgCuiLoginHost::createCancelBox(const Unicode::String &text)
{
    if (s_services.createCancelBox)
        return s_services.createCancelBox(text);
    reportUnimplemented("CuiMessageBox cancel box (hook not installed)");
    return nullptr;
}

void *SwgCuiLoginHost::createPlainBox(const Unicode::String &text)
{
    if (s_services.createPlainBox)
        return s_services.createPlainBox(text);
    reportUnimplemented("CuiMessageBox plain box (hook not installed)");
    return nullptr;
}

void *SwgCuiLoginHost::createOkCancelBox(const Unicode::String &text)
{
    if (s_services.createOkCancelBox)
        return s_services.createOkCancelBox(text);
    reportUnimplemented("CuiMessageBox::createOkCancelBox (hook not installed)");
    return nullptr;
}

void SwgCuiLoginHost::killBox(void *box)
{
    if (!box)
        return;
    if (s_services.killBox)
        s_services.killBox(box);
    else
        reportUnimplemented("CuiMessageBox::killMe (hook not installed)");
}

void SwgCuiLoginHost::setBoxText(void *box, const Unicode::String &text)
{
    if (!box)
        return;
    if (s_services.setBoxText)
        s_services.setBoxText(box, text);
    else
        reportUnimplemented("CuiMessageBox::setText (hook not installed)");
}

void SwgCuiLoginHost::setBoxButtonsEnabled(void *box, bool enabled)
{
    if (!box)
        return;
    if (s_services.setBoxButtonsEnabled)
        s_services.setBoxButtonsEnabled(box, enabled);
    else
        reportUnimplemented("CuiMessageBox::setButtonsEnabled (hook not installed)");
}

void SwgCuiLoginHost::connectBoxMessages(void *box, MessageDispatch::Receiver &receiver)
{
    if (!box)
        return;
    if (s_services.connectBoxMessages)
        s_services.connectBoxMessages(box, receiver);
    else
        reportUnimplemented("CuiMessageBox::connectReceiver (hook not installed)");
}
