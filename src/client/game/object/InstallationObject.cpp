// InstallationObject.cpp -- see InstallationObject.h.
#include "InstallationObject.h"

#include "ClientObjectExternals.h"
#include "CrcString.h"

namespace
{
    // the command is queued for the server
    void sendCommand(const char *command, const NetworkId &target, const Unicode::String &params)
    {
        ClientObjectExternals::hooks().enqueueCommand(CrcString::normalizeAndCalculate(command), target, params);
    }
}

InstallationObject::InstallationObject(const SharedObjectTemplate *newTemplate)
    : TangibleObject(newTemplate), m_activated(false), m_power(0.0f), m_powerRate(0.0f), m_turretObject(0)
{
    addSharedVariable(m_activated);   // +0x3c8
    addSharedVariable(m_power);       // +0x3e0
    addSharedVariable(m_powerRate);   // +0x3f4
    if (ClientSynchronizedUi *const ui = ClientObjectExternals::hooks().createInstallationSynchronizedUi(*this))
        setSynchronizedUi(ui);
}

InstallationObject::~InstallationObject() {}

void InstallationObject::setHarvesterActive(Object &, bool active)
{
    sendCommand(active ? "harvesterActivate" : "harvesterDeactivate", getNetworkId(), Unicode::String());
}

void InstallationObject::listenToHarvester(Object &, bool listen)
{
    sendCommand(listen ? "synchronizedUiListen" : "synchronizedUiStopListening", getNetworkId(), Unicode::String());
}

void InstallationObject::getHarvesterResourceData(Object &)
{
    sendCommand("harvesterGetResourceData", getNetworkId(), Unicode::String());
}

// the parameter string is the resource pool id as text
void InstallationObject::selectHarvesterResource(Object &, const NetworkId &resourcePoolId)
{
    const std::string id = resourcePoolId.getValueString();
    sendCommand("harvesterSelectResource", getNetworkId(), Unicode::String(id.begin(), id.end()));   // narrow to wide
}
