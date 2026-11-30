// StaticObject.cpp -- see StaticObject.h.
#include "StaticObject.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectExternals.h"
#include "SharedObjectTemplate.h"

StaticObject::StaticObject(const SharedObjectTemplate *newTemplate)
    : ClientObject(newTemplate, ClientObjectExternals::hooks().getTangibleNotTargetableNotification())
{
    // `if (!tool application) { if (template->getOnlyVisibleInTools()) skip }`: the appearance of objects that are only visible in tools is not created
    if (newTemplate && (ClientObjectExternals::hooks().isToolApplication() || !newTemplate->getOnlyVisibleInTools()))
    {
        const std::string &appearanceName = newTemplate->getAppearanceFilename();
        if (!appearanceName.empty())
            setAppearance(AppearanceTemplateList::createAppearance(appearanceName.c_str()));
    }

    if (Property *const collision = ClientObjectExternals::hooks().createClientCollisionProperty(*this))
        addProperty(*collision);
}

StaticObject::~StaticObject() {}

StaticObject *StaticObject::asStaticObject() { return this; }
const StaticObject *StaticObject::asStaticObject() const { return this; }

void StaticObject::endBaselines()
{
    ClientObject::endBaselines();
    if (const ClientDataFile *const clientData = getClientData())
        ClientObjectExternals::hooks().clientDataFileApplyStaticEndBaselines(clientData, *this, true);
}
