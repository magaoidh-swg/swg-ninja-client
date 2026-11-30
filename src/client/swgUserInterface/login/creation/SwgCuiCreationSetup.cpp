// SwgCuiCreationSetup.cpp -- see SwgCuiCreationSetup.h.
#include "SwgCuiCreationSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiAvatarCreation.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiAvatarCustomize2.h"
#include "SwgCuiAvatarLocation2.h"
#include "SwgCuiAvatarSetupProf.h"
#include "SwgCuiAvatarSummary.h"
#include "SwgCuiBiographyEdit.h"

const char *const SwgCuiCreationSetup::MediatorNames::BiographyEdit = "WS_BiographyEdit";
const char *const SwgCuiCreationSetup::MediatorNames::AvatarCreation = "AvatarCreation";
const char *const SwgCuiCreationSetup::MediatorNames::AvatarCustomize = "AvatarCustomize";
const char *const SwgCuiCreationSetup::MediatorNames::AvatarLocation2 = "AvatarLocation2";
const char *const SwgCuiCreationSetup::MediatorNames::AvatarSetupProf = "AvatarSetupProf";
const char *const SwgCuiCreationSetup::MediatorNames::AvatarSummary = "AvatarSummary";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiCreationSetup::installMediators()
{
    add<SwgCuiBiographyEdit>(MediatorNames::BiographyEdit, "/pda.EditBiography", true);
    add<SwgCuiAvatarCreation>(MediatorNames::AvatarCreation, "/AvCre", false);
    add<SwgCuiAvatarCustomize2>(MediatorNames::AvatarCustomize, "/AvCust", false);
    add<SwgCuiAvatarLocation2>(MediatorNames::AvatarLocation2, "/AvLoc2", false);
    add<SwgCuiAvatarSetupProf>(MediatorNames::AvatarSetupProf, "/AvSetupProf", false);
    add<SwgCuiAvatarSummary>(MediatorNames::AvatarSummary, "/AvSum", false);
}

SwgCuiBiographyEdit *SwgCuiCreationSetup::openBiographyEdit(int64_t playerNetworkId)
{
    SwgCuiBiographyEdit *const editor = dynamic_cast<SwgCuiBiographyEdit *>(CuiMediatorFactory::activateInWorkspace(MediatorNames::BiographyEdit, false, true));
    if (editor)
        editor->requestBiography(playerNetworkId);
    return editor;
}

void SwgCuiCreationSetup::installHelper()
{
    SwgCuiAvatarCreationHelper::install();
}

void SwgCuiCreationSetup::removeHelper()
{
    SwgCuiAvatarCreationHelper::remove();
}
