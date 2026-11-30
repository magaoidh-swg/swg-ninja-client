// SwgCuiStructurePlacement.h -- the structure placement mode ("StructurePlacement", page "/Placement"): while it is active the HUD is hidden and the overhead
// StructurePlacementCamera shows the footprint of the structure under the mouse.  Page Up / Page Down or the right mouse button turn the structure by 90 degrees, Escape
// cancels, the left mouse button places it when the lots under the footprint allow it: online with the "placeStructure <deed id> <x> <z> <rotation>" command, offline by
// creating the structure object on the spot.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTUREPLACEMENT_H
#define SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTUREPLACEMENT_H

#include "CuiMediator.h"
#include "LotType.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

#include <string>

class Object;
class ObjectTemplate;
class StructureFootprint;
struct UIMessage;
class Vector;

class SwgCuiStructurePlacement : public UIEventCallback, public CuiMediator
{
public:
    static const char *const MediatorName;      // "StructurePlacement"
    static const char *const PagePath;          // "/Placement"
    static const char *const HudMediatorName;   // "HudGround"

    explicit SwgCuiStructurePlacement(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);    // UIEventCallback slot 0: false = the message is consumed
    virtual void performActivate();
    virtual void performDeactivate();

    // the structure of `structureSharedObjectTemplateName` (a building or installation template) is shown for the deed; false (and cleaned up) when the name is empty
    // the template does not exist, is not a tangible template, or has no usable appearance
    bool setData(const NetworkId &deedNetworkId, const char *structureSharedObjectTemplateName);

    // The rotation part of OnMessage: Page Up turns the structure back (RT_0 -> RT_270), Page Down or the right mouse button turns it forward (RT_270 -> RT_0); a key down /
    // right mouse down message only.  True when the rotation was touched (the camera is then told, setRotation).
    static bool updateRotation(RotationType &rotation, const UIMessage &msg);

    // what a successful click does (public for the tests)
    static void clientCreate(const ObjectTemplate *objectTemplate, const Vector &createLocation, RotationType rotationType);
    static std::string makePlaceStructureParameters(const NetworkId &deedNetworkId, const Vector &position, RotationType rotationType);   // "%s %1.2f %1.2f %i"
    static void serverCreate(const NetworkId &deedNetworkId, const Vector &position, RotationType rotationType);

    // ---- state, for the tests -----------------------------------------------------------------------------------------------------------------------------
    RotationType getRotationType() const { return m_rotationType; }
    int getOldView() const { return m_oldView; }
    const char *getStructureSharedObjectTemplateName() const { return m_structureSharedObjectTemplateName; }
    const NetworkId &getDeedNetworkId() const { return m_deedNetworkId; }
    const ObjectTemplate *getStructureObjectTemplate() const { return m_structureObjectTemplate; }
    const StructureFootprint *getStructureFootprint() const { return m_structureFootprint; }
    Object *getStructureObject() const { return m_structureObject; }

    void cleanup();

protected:
    virtual ~SwgCuiStructurePlacement();

private:
    SwgCuiStructurePlacement(const SwgCuiStructurePlacement &);
    SwgCuiStructurePlacement &operator=(const SwgCuiStructurePlacement &);

    char *m_structureSharedObjectTemplateName;      // +0x88
    NetworkId m_deedNetworkId;                      // +0x90
    int m_oldView;                                  // +0x98
    const ObjectTemplate *m_structureObjectTemplate;    // +0x9c
    const StructureFootprint *m_structureFootprint; // +0xa0
    Object *m_structureObject;                      // +0xa4
    RotationType m_rotationType;                    // +0xa8
};

#endif
