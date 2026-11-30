// SwgCuiExamine.cpp -- see SwgCuiExamine.h.
#include "SwgCuiExamine.h"

#include "CuiManager.h"
#include "Object.h"
#include "SwgCuiInventoryInfo.h"
#include "Transceiver.h"
#include "UIPage.h"

const char *const SwgCuiExamine::MediatorName = "WS_Examine";
const char *const SwgCuiExamine::PagePath = "/pda.examine";

SwgCuiExamine::SwgCuiExamine(UIPage &page)
: CuiMediator("SwgCuiExamine", page),
  UIEventCallback(),
  m_info(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_object(new Watcher<Object>)
{
    setState(MS_closeable);                                         // states |= 4
    setState(MS_closeDeactivates);                                  // states |= 0x4000

    UIPage *infoPage = nullptr;
    getCodeDataObject(TUIPage, infoPage, "info", false);            // TUIPage is type 0x19; FATAL "Unable to find CodeData object" when the page is missing
    m_info = new SwgCuiInventoryInfo(*infoPage, false);
    m_info->fetch();
}

SwgCuiExamine::~SwgCuiExamine()
{
    delete m_callback;
    m_callback = nullptr;
    if (m_info)
        m_info->release();
    m_info = nullptr;
    delete m_object;
    m_object = nullptr;
}

Object *SwgCuiExamine::getObject() const
{
    return m_object->getPointer();
}

void SwgCuiExamine::setObject(Object *object)
{
    *m_object = object;
    m_info->setObject(object, true);
}

void SwgCuiExamine::performActivate()
{
    m_info->activate();
    CuiManager::requestPointer(true);
    setObject(m_object->getPointer());
    setIsUpdating(true);
}

void SwgCuiExamine::performDeactivate()
{
    m_info->deactivate();
    CuiManager::requestPointer(false);
    setIsUpdating(false);
}

void SwgCuiExamine::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (!m_info->getObject())
        closeNextFrame();
}
