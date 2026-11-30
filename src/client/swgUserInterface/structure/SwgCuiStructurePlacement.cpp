// SwgCuiStructurePlacement.cpp -- see SwgCuiStructurePlacement.h.
#include "SwgCuiStructurePlacement.h"

#include "AppearanceTemplateList.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "ClientLotManagerNotification.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "LotManager.h"
#include "MathCommon.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PortalPropertyTemplate.h"
#include "PortalPropertyTemplateList.h"
#include "RenderWorld.h"
#include "SharedBuildingObjectTemplate.h"
#include "SharedInstallationObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "StructureFootprint.h"
#include "StructurePlacementCamera.h"
#include "SwgCuiStructureHost.h"
#include "TerrainObject.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "Vector.h"
#include "World.h"

#include <cstdio>
#include <cstring>

const char *const SwgCuiStructurePlacement::MediatorName = "StructurePlacement";
const char *const SwgCuiStructurePlacement::PagePath = "/Placement";
const char *const SwgCuiStructurePlacement::HudMediatorName = "HudGround";

// the page and the cancel button are made selectable (UIWidget vtable +0xac)
SwgCuiStructurePlacement::SwgCuiStructurePlacement(UIPage &page)
: UIEventCallback(),
  CuiMediator("SwgCuiStructurePlacement", page),
  m_structureSharedObjectTemplateName(nullptr),
  m_deedNetworkId(),
  m_oldView(0),
  m_structureObjectTemplate(nullptr),
  m_structureFootprint(nullptr),
  m_structureObject(nullptr),
  m_rotationType(RT_0)
{
    getPage().SetSelectable(true);

    UIButton *button = nullptr;
    getCodeDataObject(TUIButton, button, "cancelbutton", false);                // the type test (0xe), Fatal("Unable to find CodeData object")
    button->SetSelectable(true);
}

// The destructor releases the NetworkId and both bases.
SwgCuiStructurePlacement::~SwgCuiStructurePlacement()
{
}

// the offline path -- the structure object is created from its template at the clicked location
void SwgCuiStructurePlacement::clientCreate(const ObjectTemplate *objectTemplate, const Vector &createLocation, RotationType rotationType)
{
    Object *const object = objectTemplate->createObject();                    // vtable +0x18
    if (!object)
        return;

    switch (rotationType)
    {
    case RT_90: object->yaw_o(SharedMath::PI_OVER_2); break;
    case RT_180: object->yaw_o(SharedMath::PI); break;
    case RT_270: object->yaw_o(-SharedMath::PI_OVER_2); break;
    default: break;
    }

    object->setPosition_p(createLocation);                                     // the three stores into the transform and the position notification (vtable +0x50)
    World::snapObjectToTerrain(object, false);
    RenderWorld::addObjectNotifications(*object);

    if (object->getPortalProperty())
        SwgCuiStructureHost::initializePortalSinglePlayer(*object);

    if (ClientObject *const clientObject = dynamic_cast<ClientObject *>(object))
        clientObject->endBaselines();                                          // vtable +0x7c
    object->addToWorld();                                                      // vtable +8
}

// "%s %1.2f %1.2f %i" -- the deed id, the x and z of the location and the rotation
std::string SwgCuiStructurePlacement::makePlaceStructureParameters(const NetworkId &deedNetworkId, const Vector &position, RotationType rotationType)
{
    char buffer[1024];
    std::snprintf(buffer, sizeof(buffer), "%s %1.2f %1.2f %i", deedNetworkId.getValueString().c_str(), static_cast<double>(position.x), static_cast<double>(position.z),
                  static_cast<int>(rotationType));
    return buffer;
}

void SwgCuiStructurePlacement::serverCreate(const NetworkId &deedNetworkId, const Vector &position, RotationType rotationType)
{
    static const uint32_t hash_placeStructure = Crc::normalizeAndCalculate("placeStructure");
    const std::string parameters = makePlaceStructureParameters(deedNetworkId, position, rotationType);
    CuiManagersHost::get().enqueueCommand(hash_placeStructure, NetworkId::cms_invalid, Unicode::narrowToWide(parameters));      // hash, invalid, text, 0, 0
}

// the rotation keys
bool SwgCuiStructurePlacement::updateRotation(RotationType &rotation, const UIMessage &msg)
{
    if (msg.Type != UIMessage::KeyDown && msg.Type != UIMessage::RightMouseDown)
        return false;

    bool updateStructure = false;
    if (msg.Keystroke == UIMessage::PageUp)
    {
        rotation = (rotation == RT_0) ? RT_270 : static_cast<RotationType>(static_cast<int>(rotation) - 1);
        updateStructure = true;
    }
    if (msg.Keystroke == UIMessage::PageDown || msg.Type == UIMessage::RightMouseDown)
    {
        rotation = (rotation == RT_270) ? RT_0 : static_cast<RotationType>(static_cast<int>(rotation) + 1);
        updateStructure = true;
    }
    return updateStructure;
}

bool SwgCuiStructurePlacement::OnMessage(UIWidget *context, const UIMessage &msg)
{
    // another context, or no ground scene (Game::ms_scene, is null): the message passes untouched -- Escape included
    int currentCamera = 0;
    if (context != &getPage() || !SwgCuiStructureHost::getCurrentCameraIndex(currentCamera))
        return true;

    // GroundScene::getCamera(6).  The original always finds the camera when there is a scene; a host that answers the scene but no camera still lets Escape cancel.
    StructurePlacementCamera *const camera = SwgCuiStructureHost::getPlacementCamera();
    if (camera)
        camera->setMouseCoordinates(msg.MouseCoords.x, msg.MouseCoords.y);

    if (updateRotation(m_rotationType, msg) && camera)
        camera->setRotation(m_rotationType);

    if (msg.Type == UIMessage::KeyDown && msg.Keystroke == UIMessage::Escape)
    {
        deactivate();
        return false;
    }

    if (msg.Type == UIMessage::LeftMouseDown && camera)
    {
        const TerrainObject *const terrainObject = TerrainObject::getConstInstance();
        if (!terrainObject)
            return true;

        const Vector createLocation = camera->getCreateLocation();
        const int x = terrainObject->calculateChunkX(createLocation);
        const int z = terrainObject->calculateChunkZ(createLocation);

        const LotManager *const lotManager = World::getConstLotManager();
        float height = createLocation.y;
        if (lotManager && m_structureFootprint && lotManager->canPlace(m_structureFootprint, x, z, m_rotationType, height, true))
        {
            if (SwgCuiStructureHost::isSinglePlayer())
                clientCreate(m_structureObjectTemplate, createLocation, m_rotationType);
            else
                serverCreate(m_deedNetworkId, createLocation, m_rotationType);

            deactivate();
            return false;
        }
    }

    return true;
}

void SwgCuiStructurePlacement::performActivate()
{
    getPage().AddCallback(this);

    setInputToggleActive(false);
    setPointerInputActive(true);

    CuiMediatorFactory::deactivate(HudMediatorName, true);

    int currentCamera = 0;
    if (SwgCuiStructureHost::getCurrentCameraIndex(currentCamera))             // when Game::ms_scene exists
    {
        m_oldView = currentCamera;
        SwgCuiStructureHost::setCurrentCamera(SwgCuiStructureHost::c_placementCameraIndex);
    }

    m_rotationType = RT_0;
}

void SwgCuiStructurePlacement::performDeactivate()
{
    getPage().RemoveCallback(this);

    setPointerInputActive(false);
    setInputToggleActive(true);

    CuiMediatorFactory::activate(HudMediatorName, nullptr, true);

    int currentCamera = 0;
    if (SwgCuiStructureHost::getCurrentCameraIndex(currentCamera))
        SwgCuiStructureHost::setCurrentCamera(m_oldView);

    cleanup();
}

void SwgCuiStructurePlacement::cleanup()
{
    delete[] m_structureSharedObjectTemplateName;
    m_structureSharedObjectTemplateName = nullptr;

    if (m_structureObjectTemplate)
    {
        m_structureObjectTemplate->releaseReference();                         // vtable +8
        m_structureObjectTemplate = nullptr;
    }

    m_structureFootprint = nullptr;

    delete m_structureObject;                                                  // vtable +0
    m_structureObject = nullptr;
}

bool SwgCuiStructurePlacement::setData(const NetworkId &deedNetworkId, const char *structureSharedObjectTemplateName)
{
    cleanup();

    m_deedNetworkId = deedNetworkId;

    if (!structureSharedObjectTemplateName || !*structureSharedObjectTemplateName)
        return false;

    m_structureObjectTemplate = ObjectTemplateList::fetch(structureSharedObjectTemplateName);
    if (!m_structureObjectTemplate)
        return false;

    const SharedTangibleObjectTemplate *const tangibleObjectTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(m_structureObjectTemplate);
    if (!tangibleObjectTemplate)
    {
        cleanup();
        return false;
    }

    const size_t length = std::strlen(structureSharedObjectTemplateName);
    m_structureSharedObjectTemplateName = new char[length + 1];                // the string copy
    std::memcpy(m_structureSharedObjectTemplateName, structureSharedObjectTemplateName, length + 1);

    m_structureFootprint = StructureFootprints::get(m_structureObjectTemplate);   // SharedTangibleObjectTemplate +0x404

    TemporaryCrcString appearanceTemplateName;
    const Tag templateId = tangibleObjectTemplate->getId();                    // vtable +0x2c
    if (templateId == SharedBuildingObjectTemplate::tag)                       // 'SBOT' (0x53424f54)
    {
        const std::string &pobName = tangibleObjectTemplate->getPortalLayoutFilename();
        if (pobName.empty())
        {
            cleanup();
            return false;
        }

        const PersistentCrcString pobCrcName(pobName.c_str(), true);
        if (!SwgCuiStructureHost::treeFileExists(pobCrcName.getString()))      // TreeFile::exists
        {
            cleanup();
            return false;
        }

        PortalPropertyTemplate *const portalPropertyTemplate = PortalPropertyTemplateList::fetch(pobCrcName);
        appearanceTemplateName.set(portalPropertyTemplate->getExteriorAppearanceName(), true);
        portalPropertyTemplate->release();
    }
    else if (templateId == SharedInstallationObjectTemplate::tag)              // 'SIOT' (0x53494f54)
    {
        appearanceTemplateName.set(tangibleObjectTemplate->getAppearanceFilename().c_str(), true);
    }
    else
    {
        cleanup();
        return false;
    }

    m_structureObject = new Object();
    m_structureObject->setAppearance(AppearanceTemplateList::createAppearance(appearanceTemplateName.getString()));
    m_structureObject->addNotification(ClientWorld::getIntangibleNotification());
    RenderWorld::addObjectNotifications(*m_structureObject);

    if (StructurePlacementCamera *const camera = SwgCuiStructureHost::getPlacementCamera())    // Game::ms_scene -> getCamera(6)
    {
        camera->setStructureFootprint(m_structureFootprint);
        camera->setStructureObject(m_structureObject);
    }

    return true;
}
