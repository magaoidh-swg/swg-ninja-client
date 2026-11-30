// SwgCuiServiceSetup.h -- the mediator registrations of the help screens (package).  SwgCuiMediatorFactorySetup::install makes one Constructor<T> per window with
// CuiMediatorFactory::addConstructor; the ones of this package, in the order of that function
//   "WS_Holocron"  "/pda.help"  duplicate only  Constructor<SwgCuiHolocron>  vtable
//   "WS_TicketListAddComment"  "/PDA.Service.edit"  duplicate only  Constructor<SwgCuiService::TicketList::AddComment> vtable
//   "WS_HarassmentReport"  "/pda.Service.harassment"  duplicate only  Constructor<SwgCuiHarassmentReport>  vtable
// The service window, the ticket submission window and the harassment message have no factory entry: the HUD window manager makes them with their create functions
// SwgCuiService::create, SwgCuiTicketSubmission::create, SwgCuiHarassmentMessage::create.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUISERVICESETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUISERVICESETUP_H

namespace SwgCuiServiceSetup
{
    struct MediatorNames
    {
        static const char *const Holocron;                  // "WS_Holocron"
        static const char *const TicketListAddComment;      // "WS_TicketListAddComment"
        static const char *const HarassmentReport;          // "WS_HarassmentReport"
    };

    void installMediators();
}

#endif
