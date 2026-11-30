// SocialScreenHost.cpp -- the production SocialHost: the mail, group and group loot screens.  The members the library default already answers from the reconstructed classes
// (the player's group / id / look-at target, the object menu, the ground member status) are inherited; this adds the space interface test, the lottery window's container viewer
// and the lottery selection message.
// It also binds the mail attachment icon (SwgCuiAttachmentList::Renderable::fetchIcon over a host owned list: the Renderable keeps the attachment copy and the client
// waypoint object the icon shows), the attachment of a dragged waypoint (AttachmentData::set(Object)) and the datapad waypoint of an attachment.
// The member status of the space interface is SwgCuiStatusSpace.
#include "SocialHost.h"

#include "AttachmentData.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "Game.h"
#include "GameNetwork.h"
#include "ControllerPayloads.h"
#include "Location.h"
#include "ObjControllerMessages.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiAttachmentList.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiStatusSpace.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "WaypointData.h"

#include <memory>
#include <vector>

namespace
{
    // new SwgCuiInventoryContainer(page, 0) in the lottery window's "ContainerPage"
    class LotteryViewer : public SocialHost::LotteryViewer
    {
    public:
        explicit LotteryViewer(UIPage &page) : m_container(new SwgCuiInventoryContainer(page, SwgCuiInventoryContainer::T_inventorySelf)) { m_container->fetch(); }
        virtual ~LotteryViewer() { m_container->release(); }
        virtual CuiMediator &getMediator() { return *m_container; }
        virtual void setProvider(SwgCuiContainerProvider *provider) { m_container->setContainerProvider(provider); }
        virtual void setFilter(SwgCuiInventoryContainerFilter *filter) { m_container->setFilter(filter); }
        virtual void getSelectedObjects(std::vector<Object *> &out) const                                                            // viewer +0xb0
        {
            out.clear();
            const SwgCuiInventoryContainer::ObjectWatcherVector &selection = m_container->getSelection();
            for (size_t i = 0; i < selection.size(); ++i)
                if (selection[i].getPointer())
                    out.push_back(selection[i].getPointer());
        }

    private:
        SwgCuiInventoryContainer *m_container;
    };

    class ProductionSocialHost : public SocialHost
    {
    public:
        bool isSpaceInterface() override { return Game::isSpaceInterface(); }

        // a member in the space interface gets SwgCuiStatusSpace (operator new(0x108)); the ground one stays the default's
        SwgCuiMfdStatus *createMemberStatus(bool space, UIPage &page) override
        {
            if (space)
                return new SwgCuiStatusSpace(page);
            return SocialHost::createMemberStatus(space, page);
        }

        // ---- the mail attachments ------------------------------------------------------------------------------------------------------------------------------
        // on a new Renderable of the host's list (makes the copy of the attachment and, for a waypoint, the client waypoint object through
        // ClientWaypointObject::createClientWaypoint); `draggable` registers the icon with the list's default icon callback.  The list also keeps that callback alive.
        UIWidget *createAttachmentWidget(const AttachmentData &attachment, bool draggable) override
        {
            SwgCuiAttachmentList::Renderable *const renderable = list().push_back(attachment);
            UIWidget *const widget = renderable->fetchIcon(draggable);
            if (!widget)
            {
                eraseRenderable(renderable);
                return nullptr;
            }
            Icon icon;
            icon.widget = widget;
            icon.renderable = renderable;
            m_icons.push_back(icon);
            return widget;
        }

        // the window dropped the icons of `page`: the Renderables of the icons that sit on it go (the waypoint object each one showed is deleted with it)
        void releaseAttachmentWidgets(UIPage &page) override
        {
            for (size_t i = 0; i < m_icons.size();)
            {
                if (m_icons[i].widget->GetParent() == &page)
                {
                    eraseRenderable(m_icons[i].renderable);
                    m_icons.erase(m_icons.begin() + static_cast<std::ptrdiff_t>(i));
                }
                else
                    ++i;
            }
        }

        void releaseAll()
        {
            for (size_t i = 0; i < m_icons.size(); ++i)
                eraseRenderable(m_icons[i].renderable);
            m_icons.clear();
            delete m_list;
            m_list = nullptr;
        }

        // the waypoint of the attachment goes into the datapad (the server command "requestWaypointAtPosition" in a network game)
        void createWaypointInDatapad(const WaypointDataBase &waypoint) override { ClientWaypointObject::requestWaypoint(waypoint); }

        // a ClientWaypointObject becomes the attachment of its location -- a WaypointDataBase with the object's coordinates, the scene crc of its planet, no cell and the
        // object's own name, packed at position 0 and unpacked into the attachment (clear, take the first entry, set).  Any other object clears it.
        bool makeAttachmentFromObject(Object &object, AttachmentData &out) override
        {
            out.clear();
            const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(&object);
            if (!waypoint)
                return out.isValid();
            WaypointDataBase data;
            data.m_location = Location(waypoint->getLocation(), NetworkId::cms_invalid, Location::getCrcBySceneName(waypoint->getPlanetName()));
            data.setName(waypoint->getObjectName());
            Unicode::String oob;
            OutOfBandPackager::pack(data, 0, oob);
            if (OutOfBandBase *const entry = OutOfBandPackager::unpackOne(oob, OutOfBandPackager::OT_numTypes))
            {
                out.set(*entry);
                delete entry;
            }
            return out.isValid();
        }

        LotteryViewer *createLotteryViewer(UIPage &containerPage) override { return new ::LotteryViewer(containerPage); }
        void sendLotterySelection(const NetworkId &containerId, const std::vector<NetworkId> &selectedIds) override                 // Controller::appendMessage(0x43f, 0, message, 0x23)
        {
            const Object *const player = Game::getPlayer();
            if (!player || !player->getController() || !GameNetwork::isInstalled())
                return;
            NetworkIdAndListData *const payload = new NetworkIdAndListData;
            payload->networkId = containerId.getValue();
            for (size_t i = 0; i < selectedIds.size(); ++i)
                payload->ids.push_back(selectedIds[i].getValue());
            const ObjControllerMessage wire(0x23, player->getNetworkId().getValue(), std::shared_ptr<ControllerMessageData>(payload));
            GameNetwork::send(wire, true);
        }

    private:
        struct Icon
        {
            UIWidget *widget;
            SwgCuiAttachmentList::Renderable *renderable;
        };

        // the list that owns the Renderables of the icons (its first instance also makes the default icon callback every registered attachment icon needs)
        SwgCuiAttachmentList &list()
        {
            if (!m_list)
                m_list = new SwgCuiAttachmentList;
            return *m_list;
        }

        void eraseRenderable(SwgCuiAttachmentList::Renderable *renderable)
        {
            if (!m_list)
                return;
            const SwgCuiAttachmentList::RenderableVector &all = m_list->get();
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i] == renderable)
                {
                    m_list->erase(static_cast<int>(i));
                    return;
                }
        }

        SwgCuiAttachmentList *m_list = nullptr;
        std::vector<Icon> m_icons;
    };

    ProductionSocialHost s_socialHost;
}

void ScreenHostsInternal::installSocialHost() { SocialHost::setHost(&s_socialHost); }
void ScreenHostsInternal::removeSocialHost()
{
    SocialHost::setHost(nullptr);
    s_socialHost.releaseAll();
}
bool ScreenHostsInternal::isSocialHostInstalled() { return &SocialHost::get() == &s_socialHost; }
