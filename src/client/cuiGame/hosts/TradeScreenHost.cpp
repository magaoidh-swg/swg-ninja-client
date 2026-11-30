// TradeScreenHost.cpp -- the production SwgCuiTradeHost: the secure trade window (SwgCuiTrade and its two panels) and the resource splitter over the inventory container view
// and the item info view, the radial menu range table and the resource type labels.  The members the library default already answers from the reconstructed classes (player
// money / name, the partner facts, the info box, the system message, the split source and the split command) are inherited unchanged.
#include "SwgCuiTradeHost.h"

#include "ClientObject.h"
#include "InventoryHost.h"
#include "RadialMenuRanges.h"
#include "ResourceTypeManager.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiInventoryInfo.h"
#include "UIPage.h"

namespace
{
    // new SwgCuiInventoryContainer(page, 0) + fetch; the destructor releases it
    class ContainerView : public SwgCuiTradeContainerView
    {
    public:
        explicit ContainerView(UIPage &page) : m_container(new SwgCuiInventoryContainer(page, SwgCuiInventoryContainer::T_inventorySelf)) { m_container->fetch(); }
        virtual ~ContainerView() { m_container->release(); }
        virtual void activate() { m_container->activate(); }
        virtual void deactivate() { m_container->deactivate(); }
        virtual void setContainerProvider(SwgCuiContainerProvider *provider) { m_container->setContainerProvider(provider); }
        virtual UIWidget *getVolumePage()
        {
            InventoryVolumePage *const volume = m_container->getVolumePage();
            return volume ? &volume->volumePage() : nullptr;
        }
        SwgCuiInventoryContainer &container() { return *m_container; }

    private:
        SwgCuiInventoryContainer *m_container;
    };

    // new SwgCuiInventoryInfo(page, 0) + fetch
    class InfoView : public SwgCuiTradeInfoView
    {
    public:
        explicit InfoView(UIPage &page) : m_info(new SwgCuiInventoryInfo(page, false)) { m_info->fetch(); }
        virtual ~InfoView() { m_info->release(); }
        virtual void activate() { m_info->activate(); }
        virtual void deactivate() { m_info->deactivate(); }
        virtual void connectToSelection(SwgCuiTradeContainerView &container)                                  // the container's selection transceiver (container + 0xbc)
        {
            if (ContainerView *const view = dynamic_cast<ContainerView *>(&container))
                m_info->connectToSelection(view->container().getTransceiverSelection());
        }
        virtual void disconnectFromSelection(SwgCuiTradeContainerView &container)
        {
            if (ContainerView *const view = dynamic_cast<ContainerView *>(&container))
                m_info->disconnectFromSelection(view->container().getTransceiverSelection());
        }

    private:
        SwgCuiInventoryInfo *m_info;
    };

    class ProductionTradeHost : public SwgCuiTradeHost
    {
    public:
        bool getRangeForMenuType(int menuType, float &range) override { return RadialMenuRanges::getRangeForMenuType(menuType, range); }
        SwgCuiTradeContainerView *createContainerView(UIPage &page) override { return new ContainerView(page); }
        SwgCuiTradeInfoView *createInfoView(UIPage &page) override { return new InfoView(page); }
        Unicode::String getResourceTypeLabel(const NetworkId &resourceType) override
        {
            Unicode::String label;
            ResourceTypeManager::createTypeDisplayLabel(resourceType, label);
            return label;
        }
    };

    ProductionTradeHost s_tradeHost;
}

void ScreenHostsInternal::installTradeHost() { SwgCuiTradeHost::setHost(&s_tradeHost); }
void ScreenHostsInternal::removeTradeHost() { SwgCuiTradeHost::setHost(nullptr); }
bool ScreenHostsInternal::isTradeHostInstalled() { return &SwgCuiTradeHost::get() == &s_tradeHost; }
