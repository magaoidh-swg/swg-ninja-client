// SwgCuiServerDisconnected.h -- the "server disconnected" page: a bare page in the shared "/Debug" container that is shown on its own when the connection drops.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUISERVERDISCONNECTED_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUISERVERDISCONNECTED_H

#include "CuiMediator.h"

class UIPage;

class SwgCuiServerDisconnected : public CuiMediator
{
public:
    static const char *const MediatorName;      // "ServerDisconnected" (the CuiMediatorFactory name; also the page-group member name)

    explicit SwgCuiServerDisconnected(UIPage &page);        // registers the member in the group of the page's parent

protected:
    virtual ~SwgCuiServerDisconnected();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiServerDisconnected();
    SwgCuiServerDisconnected(const SwgCuiServerDisconnected &);
    SwgCuiServerDisconnected &operator=(const SwgCuiServerDisconnected &);
};

#endif
