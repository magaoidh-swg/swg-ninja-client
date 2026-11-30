// SwgCuiExamine.h -- the examine window ("WS_Examine", page /pda.examine): a SwgCuiInventoryInfo on the child page "info", opened by the radial menu's Examine entry.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_SWGCUIEXAMINE_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_SWGCUIEXAMINE_H

#include "CuiMediator.h"
#include "Watcher.h"

class Object;
class SwgCuiInventoryInfo;
class UIPage;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiExamine : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "WS_Examine"
    static const char *const PagePath;          // "/pda.examine"

    explicit SwgCuiExamine(UIPage &page);

    // the object to examine (the Info pane asks the ObjectAttributeManager for its attribute list)
    void setObject(Object *object);
    Object *getObject() const;
    SwgCuiInventoryInfo *getInfo() const { return m_info; }

protected:
    virtual ~SwgCuiExamine();

public:
    virtual void update(float deltaTimeSecs);
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiExamine(const SwgCuiExamine &);
    SwgCuiExamine &operator=(const SwgCuiExamine &);

    SwgCuiInventoryInfo *m_info;                 // +88 (child page "info")
    MessageDispatch::Callback *m_callback;       // +8c
    Watcher<Object> *m_object;                   // +90
};

#endif
