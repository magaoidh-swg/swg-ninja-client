// SwgCuiServiceSetup.cpp -- see SwgCuiServiceSetup.h.
#include "SwgCuiServiceSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiHarassmentReport.h"
#include "SwgCuiHolocron.h"
#include "SwgCuiService.h"

const char *const SwgCuiServiceSetup::MediatorNames::Holocron = "WS_Holocron";
const char *const SwgCuiServiceSetup::MediatorNames::TicketListAddComment = "WS_TicketListAddComment";
const char *const SwgCuiServiceSetup::MediatorNames::HarassmentReport = "WS_HarassmentReport";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiServiceSetup::installMediators()
{
    add<SwgCuiHolocron>(MediatorNames::Holocron, "/pda.help", true);
    add<SwgCuiService::TicketList::AddComment>(MediatorNames::TicketListAddComment, "/PDA.Service.edit", true);
    add<SwgCuiHarassmentReport>(MediatorNames::HarassmentReport, "/pda.Service.harassment", true);
}
