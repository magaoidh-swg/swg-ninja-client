// CraftResultHost.h -- the seams between the second half of a crafting session (SwgCuiCraftExperiment + Attrib, SwgCuiCraftCustomize, SwgCuiCraftOption,
// SwgCuiCraftSummary) and the parts of the client that other libraries own.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTRESULTHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTRESULTHOST_H

#include "CraftingData.h"
#include "ExamineHost.h"
#include "NetworkId.h"
#include "StringId.h"
#include "UIString.h"
#include "UITypes.h"
#include "Watcher.h"
#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

class ClientObject;
class DraftSchematicInfo;
class ManufactureSchematicObject;
class Object;
class TangibleObject;
class UIBaseObject;
class UIPage;
class UIWidget;

namespace CraftResultHost
{
    // CuiCraftManager::FinalState (the values the screens store with setFinalState)
    enum FinalState
    {
        FS_none = 0,
        FS_proto = 1,
        FS_schem = 2
    };

    // CuiWidget3dObjectListViewer as SwgCuiCraftCustomize drives it, on top of the interface SwgCuiInventoryInfo uses (ExamineHost::ObjectViewer: the camera and
    // pause setters).  The 3D widget package derives its widget from UIWidget AND this interface (widget() returns *this); SwgCuiCraftCustomize finds it with
    // dynamic_cast<ObjectListViewer *> on the "viewer" widget of its page (the original: __RTDynamicCast to CuiWidget3dObjectListViewer).
    class ObjectListViewer : public ExamineHost::ObjectViewer
    {
    public:
        virtual void clearObjects() = 0;
        virtual void addObject(Object &object) = 0;
        virtual void setViewDirty(bool dirty) = 0;
    };

    // CuiColorPicker (a CuiMediator on one "colorPicker%d" page) as SwgCuiCraftCustomize drives it.  The picker is reference counted like every mediator.
    class ColorPicker
    {
    public:
        virtual ~ColorPicker() {}
        virtual void fetch() = 0;
        virtual void release() = 0;                            // deletes the picker with the last reference
        virtual bool isActive() const = 0;                     // state MS_active (0x800), tested
        virtual void activate() = 0;
        virtual void deactivate() = 0;
        virtual void setLinkedObjects(const std::vector<Watcher<TangibleObject> > &objects, bool update) = 0;
        virtual void setAutoForceColumns(bool on) = 0;
        virtual void setTarget(const NetworkId &object, const std::string &variable, int minIndex, int maxIndex) = 0;
        virtual void updateCellSizes() = 0;
        virtual int getValue() const = 0;
        virtual const std::string &getTargetVariable() const = 0;      // the string at +0xac
    };

    class Host
    {
    public:
        Host() : m_finalState(FS_none) {}
        virtual ~Host() {}

        // ---- CuiCraftManager ------------------------------------------------------------------------------------------------------------------
        virtual int findCurrentStage();                                    // Crafting::CraftingStage; 0 = no crafting session
        virtual int getFinalState();
        virtual void setFinalState(int state);
        virtual int findCraftingLevel();
        virtual int findPlayerCurrentExperimentPoints(bool randomizeSinglePlayer);
        virtual ManufactureSchematicObject *getManufactureSchematic();
        virtual ClientObject *getSchematicPrototype();
        virtual bool canManufacture();
        virtual const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc();
        virtual const Unicode::String &getLocalizedAssemblyResult();
        virtual void customize();
        virtual void experiment(const std::vector<std::pair<int, int> > &attribExp);
        virtual void complete(bool confirmed, bool practice);
        virtual void stopCrafting(bool confirmed, bool emitEndedMessage);
        // Game::getSinglePlayer
        virtual bool getSinglePlayer();
        // Random::random (RandomGenerator::random on): only the single player summary uses it
        virtual int randomDraw();

        // the manufacture schematic of the session (ManufactureSchematicObject): every service defaults to the object returned by
        //      getManufactureSchematic(), so a test Host can script them without building an object ----------------------------------------------
        virtual bool hasManufactureSchematic();                                    // getManufactureSchematic() != null
        virtual int getExperimentAttribCount();
        virtual float getExperimentMod();
        virtual bool getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue, float &currentValue);
        virtual int getCustomizationCount();
        virtual bool getCustomizationInfo(int n, std::string &name, int &minIndex, int &index, int &maxIndex);
        virtual int getCustomAppearanceCount();
        virtual bool getCustomAppearanceName(int n, std::string &name);
        virtual void setObjectName(const Unicode::String &name);                   // ClientObject::setObjectName
        virtual void setCount(int count);                                          // IntangibleObject::setCount (the variable at +0x288)
        virtual void setCustomizationInfo(const std::string &variable, int value);
        virtual void setCustomizationAppearance(int n);

        // ---- the object system ----------------------------------------------------------------------------------------------------------------
        // CuiInventoryManager::getPlayerDatapad
        virtual ClientObject *getPlayerDatapad();
        // proto->getAppearance->getAppearanceTemplateName
        virtual std::string getAppearanceTemplateName(ClientObject &object);
        // ObjectTemplate::createObject(const char *); null when the template does not exist
        virtual ClientObject *createObjectFromTemplateName(const std::string &templateName);
        // object->getObjectTemplate()->createObject() (the template vtable +0x18)
        virtual ClientObject *createObjectFromTemplateOf(ClientObject &object);
        // proto->fetchCustomizationData: is there customization data at all
        virtual bool hasCustomizationData(ClientObject &object);
        // CustomizationData::findVariable + dynamic_cast<PaletteColorCustomizationVariable *> + setValue (vtable +0x20); false when the variable is no palette colour
        virtual bool setPaletteVariableValue(ClientObject &object, const std::string &variable, int value);

        // ---- text -----------------------------------------------------------------------------------------------------------------------------
        // DraftSchematicInfo::formatDraftAttribWeights: the tooltip of an experimentation attribute
        virtual void formatDraftAttribWeights(const DraftSchematicInfo &info, Unicode::String &out, const Unicode::String &attribName);

        // ---- message boxes --------------------------------------------------------------------------------------------------------------------
        // CuiMessageBox::createYesNoBox + its Closed transceiver: `onClosed(true)` when the box completed affirmative (yes / ok: completed
        // button type 4 or 1), `onClosed(false)` otherwise.  The default Host does this with the real CuiMessageBox; it logs UNIMPLEMENTED only when the UI tree has
        // no "/MsgBox" page
        virtual void createYesNoBox(const UIString &text, std::function<void(bool)> onClosed);
        // CuiMessageBox::createInfoBox
        virtual void createInfoBox(const UIString &text);

        // ---- widget classes the UI library does not have --------------------------------------------------------------------------------------
        // UIColorEffector constructor (color, 1.0f, false, true, false); null when the class is not available
        virtual UIBaseObject *createColorEffector(const UIColor &color, float duration);
        // UIColorEffector::SetTargetColor
        virtual void setEffectorTargetColor(UIBaseObject *effector, const UIColor &color);
        // UIManager::CancelEffector then UIManager::ExecuteEffector (onlyOnceThisFrame true) of `effector` on `target`
        virtual void restartEffector(UIBaseObject *effector, UIWidget &target);
        // UIRunner::ToggleAll / SetRunDelayAdvance / SetPaused of the "runnerRisk" widget
        virtual void runnerToggleAll(UIWidget &runner, bool on);
        virtual void runnerSetRunDelayAdvance(UIWidget &runner, int advance);
        virtual void runnerSetPaused(UIWidget &runner, bool paused);
        // CuiColorPicker constructor on a "colorPicker%d" page; the default Host creates the real CuiColorPicker (cuiGame/dialogs) when the page's
        // "volumePage" is a UIVolumePage, otherwise (no UIVolumePage class in the UI library: the installed pages) it reports UNIMPLEMENTED and answers null
        virtual ColorPicker *createColorPicker(UIPage &page);

    private:
        int m_finalState;       // the default Host keeps it; the real CuiCraftManager owns it
    };

    // The installed Host (the default one answers "nothing there" and reports UNIMPLEMENTED once per service).
    Host &host();
    void setHost(Host *host);                            // null restores the default Host
    // the UNIMPLEMENTED reports the default Host has produced (each service once), for tests and the function index
    const std::vector<std::string> &unimplementedReports();
    void clearUnimplementedReports();

    // ---- CuiCraftManager queries that are derived from the Host's primitives (reconstructed here so that they exist once) ------------------------
    // findManufactureSchematicAttributeValues: ManufactureSchematicObject::getExperimentAttribData of the schematic of the session
    bool findManufactureSchematicAttributeValues(int index, StringId &id, float &minValue, float &maxValue, float &currentValue, float &resourceMaxValue);
    // canExperiment: the stage is "experiment" (3) and the manufacture schematic has experimentation attributes
    bool canExperiment();
    bool isCrafting();
}

#endif
