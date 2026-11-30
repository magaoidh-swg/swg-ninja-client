// DialogsScreenHost.cpp -- the production CuiDialogsHost: the colour picker / hue object (customization palette variables), the volume page widget, the notepad's profile
// directory, the transition sounds, the backdrop's frame counters and the conversation menu's anchor over the reconstructed customization data, UIVolumePage, Game, Audio, Graphics
// and CuiObjectTextManager.  The music fade (SoundManager) is not reconstructed and keeps logging.
#include "CuiDialogsHost.h"

#include "CuiObjectTextManager.h"
#include "Audio.h"
#include "Camera.h"
#include "ClientObject.h"
#include "Clock.h"
#include "CustomizationData.h"
#include "Game.h"
#include "Graphics.h"
#include "NetworkIdManager.h"
#include "PaletteArgb.h"
#include "PaletteColorCustomizationVariable.h"
#include "ScreenHostsInternal.h"
#include "ShipObject.h"
#include "TangibleCustomization.h"
#include "UIVolumePage.h"

namespace
{
    // a PaletteColorCustomizationVariable of an object as the colour picker uses it; keeps the customization data (reference) and the palette (fetchPalette)
    class PaletteVariable : public CuiPaletteVariable
    {
    public:
        PaletteVariable(CustomizationData *data, PaletteColorCustomizationVariable *variable) : m_data(data), m_variable(variable), m_palette(variable->fetchPalette()) {}
        virtual ~PaletteVariable()
        {
            if (m_palette)
                m_palette->release();
            m_data->release();
        }
        virtual int getValue() const { return m_variable->getValue(); }                                // vtable +0x1c
        virtual void setValue(int value) { m_variable->setValue(value); }                              // vtable +0x20
        virtual void getRange(int &minimum, int &maximum) const { m_variable->getRange(minimum, maximum); }   // vtable +0x24
        virtual int getPaletteEntryCount() const { return m_palette ? m_palette->getEntryCount() : 0; }
        std::string getPaletteName() const override { return m_palette ? m_palette->getName().getString() : std::string(); }
        virtual UIColor getPaletteEntry(int index) const
        {
            if (!m_palette)
                return UIColor();
            const PackedArgb &argb = m_palette->getEntry(index);
            return UIColor(argb.getR(), argb.getG(), argb.getB(), argb.getA());
        }

    private:
        CustomizationData *m_data;
        PaletteColorCustomizationVariable *m_variable;
        const PaletteArgb *m_palette;
    };

    UIVolumePage *asVolumePage(UIWidget &widget) { return dynamic_cast<UIVolumePage *>(&widget); }

    class ProductionDialogsHost : public CuiDialogsHost
    {
    public:
        CuiPaletteVariable *findPaletteVariable(const NetworkId &object, const std::string &fullName) override
        {
            bool found = false;
            return findPaletteVariable(object, fullName, found);
        }

        CuiPaletteVariable *findPaletteVariable(const NetworkId &object, const std::string &fullName, bool &found) override
        {
            const Object *const o = NetworkIdManager::getObjectById(object);
            found = false;
            return o ? findPaletteVariable(*o, fullName, found) : nullptr;
        }

        CuiPaletteVariable *findPaletteVariable(const Object &object, const std::string &fullName) override
        {
            bool found = false;
            return findPaletteVariable(object, fullName, found);
        }

        CuiPaletteVariable *findPaletteVariable(const Object &object, const std::string &fullName, bool &found) override
        {
            found = false;
            CustomizationData *const data = TangibleCustomization::fetchCustomizationData(object);
            if (!data)
                return nullptr;
            CustomizationVariable *const base = data->findVariable(fullName);
            found = base != nullptr;
            PaletteColorCustomizationVariable *const variable = dynamic_cast<PaletteColorCustomizationVariable *>(base);
            if (!variable)
            {
                data->release();
                return nullptr;
            }
            return new PaletteVariable(data, variable);
        }

        int volumePageGetSelectedIndex(UIWidget &volumePage) override { UIVolumePage *const v = asVolumePage(volumePage); return v ? v->GetLastSelectedIndex() : -1; }
        void volumePageSetSelectedIndex(UIWidget &volumePage, int index) override { if (UIVolumePage *const v = asVolumePage(volumePage)) v->SetSelectionIndex(index); }
        void volumePageSetCellSize(UIWidget &volumePage, const UISize &cellSize) override { if (UIVolumePage *const v = asVolumePage(volumePage)) v->SetCellSize(cellSize); }
        void volumePageSetCellPadding(UIWidget &volumePage, const UISize &padding) override { if (UIVolumePage *const v = asVolumePage(volumePage)) v->SetCellPadding(padding); }
        void volumePageGetItems(UIWidget &volumePage, std::vector<UIWidget *> &out) override                                                                              // vtable +0x50
        {
            out.clear();
            UIVolumePage *const v = asVolumePage(volumePage);
            if (!v)
                return;
            UIBaseObject::UIObjectList children;
            v->GetChildren(children);
            for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
                if (UIWidget *const widget = dynamic_cast<UIWidget *>(*i))
                    out.push_back(widget);
        }
        void volumePageUpdateLayout(UIWidget &volumePage) override { volumePage.Link(); }                                                                                   // vtable +0x68

        bool getProfileDirectoryName(std::string &out) override
        {
            std::string clusterName;
            Unicode::String playerName;
            NetworkId id;
            out.clear();
            return Game::getPlayerPath(out, clusterName, playerName, id);
        }

        void playSound(const std::string &soundFile) override { if (Audio::isInstalled()) Audio::playSound(soundFile.c_str()); }
        int getFrameNumber() override { return Graphics::getFrameNumber(); }
        float getFrameTime() override { return Clock::frameTime(); }

        ConversationAnchorStatus getConversationAnchor(const NetworkId &target, const void *camera, float &x1, float &y1, float &x2, float &y2) override
        {
            x1 = y1 = x2 = y2 = 0.0f;
            const Object *const object = NetworkIdManager::getObjectById(target);
            if (!object)
                return CAS_noObject;
            if (const ClientObject *const client = object->asClientObject())
                if (client->asShipObject())                                                              // vtable +0x74 answered true
                    return CAS_notInWorld;
            const Camera *const cameraObject = static_cast<const Camera *>(camera);
            Vector head = CuiObjectTextManager::getCurrentObjectHeadPoint_o(object);
            head.y = static_cast<float>(head.y * 1.05);
            const Vector headWorld = object->getTransform_o2w().rotateTranslate_l2p(head);
            const Vector headCamera = cameraObject->getTransform_o2w().rotateTranslate_p2l(headWorld);
            float px = 0.0f;
            float py = 0.0f;
            if (!cameraObject->projectInCameraSpace(headCamera, &px, &py, nullptr, false))
                return CAS_offScreen;
            x1 = px;
            y1 = py;
            const Vector position = object->getTransform_o2w().getPosition_p();
            const Vector below(position.x + head.x, position.y + static_cast<float>(head.y * 0.75), position.z + head.z);   // the offsets are added to the world position unrotated, as the original does
            const Vector belowCamera = cameraObject->getTransform_o2w().rotateTranslate_p2l(below);
            float qx = 0.0f;
            float qy = 0.0f;
            if (!cameraObject->projectInCameraSpace(belowCamera, &qx, &qy, nullptr, false))
                return CAS_offScreen;
            x2 = qx;
            y2 = qy;
            return CAS_onScreen;
        }
        bool canSeeTarget(const NetworkId &target) override
        {
            const Object *const object = NetworkIdManager::getObjectById(target);
            float timeFactor = 1.0f;
            return object && CuiObjectTextManager::canSee(object, timeFactor);
        }
    };

    ProductionDialogsHost s_dialogsHost;
}

void ScreenHostsInternal::installDialogsHost() { CuiDialogsHost::setHost(&s_dialogsHost); }
void ScreenHostsInternal::removeDialogsHost() { CuiDialogsHost::setHost(nullptr); }
bool ScreenHostsInternal::isDialogsHostInstalled() { return &CuiDialogsHost::get() == &s_dialogsHost; }
