// CuiManagerManager.h -- installs / removes / updates the client's UI managers in the order the original does.
//
// The original is three straight-line lists of calls into ~40 different managers (CuiMediatorFactory, CuiMessageBox, CuiSettings, CuiChatManager ...), most of which
// belong to other libraries.  This reconstruction keeps the ORDER (the part that matters: the managers depend on one another) as the tables below and lets every
// library plug its own install / remove / update function into its slot by the ORIGINAL ADDRESS of that function.  The slots this library owns are wired by
// default:  install / remove (CuiMediatorFactory) and install / remove (CuiMessageBox).  Any other slot that is reached
// without a handler is logged once as "UNIMPLEMENTED: CuiManagerManager step 0x........".
//
// install() ends like the original: it registers the debug flags ClientUserInterface/testSkillSystem and testSkillSystemVerbose and, when the first is set,
// reaches the skill system self test (logged UNIMPLEMENTED: it belongs to the skill system).
//
// remove additionally garbage collects the mediators between the two halves of the remove list: CuiMediator::garbageCollect(true) is
// repeated while the remaining count changes; a non-empty list after that is WARNING "Possibly unable to garbage collect all mediators" followed by
// CuiMediator::debugPrintMediators.
#ifndef SWG_CLIENT_USERINTERFACE_CUIMANAGERMANAGER_H
#define SWG_CLIENT_USERINTERFACE_CUIMANAGERMANAGER_H

#include <functional>
#include <vector>

class UIPage;

namespace CuiManagerManager
{
    enum Phase { Install, Remove, Update };

    // The argument the step receives: the root page (install steps take it) and the frame time (the update steps that take a float
    // take no argument)
    struct StepArgs
    {
        StepArgs() : rootPage(nullptr), elapsedTime(0.0f) {}
        UIPage *rootPage;
        float elapsedTime;
    };
    typedef std::function<void(const StepArgs &)> Handler;

    // The original call order of a phase (addresses of the called functions).  In the Remove list the address 0 marks the mediator garbage collection loop.
    const std::vector<unsigned int> &steps(Phase phase);

    // Plugs `handler` into the step of `phase` whose original function is at `address`; false (and nothing changes) when the original has no such step.
    bool setHandler(Phase phase, unsigned int address, const Handler &handler);
    void clearHandlers();             // back to the defaults (the CuiMediatorFactory and CuiMessageBox slots)

    void install(UIPage *rootPage);
    void remove();
    void update(float elapsedTime);
}

#endif
