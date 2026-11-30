// CraftResultHost.cpp -- see CraftResultHost.h.  The default Host reports every missing service as UNIMPLEMENTED (once) and answers "nothing there".
#include "CraftResultHost.h"

#include "ClientObject.h"
#include "CuiColorPicker.h"
#include "CuiMessageBox.h"
#include "CustomizationData.h"
#include "ManufactureSchematicObject.h"
#include "ObjectTemplate.h"
#include "PaletteColorCustomizationVariable.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "UIColorEffector.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIWidget.h"
#include "UIPage.h"
#include "UIRunner.h"
#include "Transceiver.h"

#include <algorithm>
#include <cstdio>

namespace
{
    // The Closed receiver of a yes/no box (the original's 0x48 byte receiver on the box's Closed transceiver): runs the window's callback with "completed
    // affirmative" (the completed button is Yes or Ok; the original tests `type != 4 && type != 1` for the negative case) once, then waits to be deleted.
    class YesNoBoxWatcher
    {
    public:
        explicit YesNoBoxWatcher(const std::function<void(bool)> &fn) : m_callback(), m_fn(fn), m_done(false) {}
        MessageDispatch::Callback m_callback;
        std::function<void(bool)> m_fn;
        bool m_done;
        void onClosed(const CuiMessageBox &box)
        {
            if (m_done)
                return;
            m_done = true;
            m_fn(box.completedAffirmative());
        }
    };
    std::vector<YesNoBoxWatcher *> s_watchers;

    void collectWatchers()
    {
        for (size_t i = 0; i < s_watchers.size();)
        {
            if (s_watchers[i]->m_done)
            {
                delete s_watchers[i];
                s_watchers.erase(s_watchers.begin() + static_cast<std::ptrdiff_t>(i));
            }
            else
                ++i;
        }
    }

    void report(const char *what);

    // The default Host's colour picker: the real CuiColorPicker (cuiGame/dialogs; the original's `new 0xdc`) behind the
    // CraftResultHost::ColorPicker face SwgCuiCraftCustomize drives.  The picker itself is a CuiMediator (garbage collected at reference count 0); this face
    // follows the same fetch / release count and deletes itself with the last reference.
    class RealColorPicker : public CraftResultHost::ColorPicker
    {
    public:
        explicit RealColorPicker(UIPage &page) : m_picker(new CuiColorPicker(page)), m_references(0) {}
        virtual void fetch() { ++m_references; m_picker->fetch(); }
        virtual void release()
        {
            m_picker->release();
            if (--m_references <= 0)
                delete this;
        }
        virtual bool isActive() const { return m_picker->isActive(); }                       // state 0x800
        virtual void activate() { m_picker->activate(); }
        virtual void deactivate() { m_picker->deactivate(); }
        // copies the actual watched objects, including local previews with no NetworkId.
        virtual void setLinkedObjects(const std::vector<Watcher<TangibleObject> > &objects, bool update)
        {
            std::vector<Watcher<Object> > related;
            related.reserve(objects.size());
            for (std::vector<Watcher<TangibleObject> >::const_iterator it = objects.begin(); it != objects.end(); ++it)
                related.push_back(Watcher<Object>(it->getPointer()));
            m_picker->setRelatedObjects(related, update);
        }
        virtual void setAutoForceColumns(bool on) { m_picker->setAutoColumns(on); }
        virtual void setTarget(const NetworkId &object, const std::string &variable, int minIndex, int maxIndex)
        {
            m_picker->setTarget(object, variable, minIndex, maxIndex);
        }
        virtual void updateCellSizes() { m_picker->layoutGrid(); }
        virtual int getValue() const { return m_picker->getCurrentIndex(); }
        virtual const std::string &getTargetVariable() const { return m_picker->getVariableName(); }   // +0xac
        CuiColorPicker &picker() const { return *m_picker; }

    private:
        CuiColorPicker *const m_picker;
        int m_references;
    };

    CraftResultHost::Host s_defaultHost;
    CraftResultHost::Host *s_host = &s_defaultHost;
    std::vector<std::string> s_reports;

    void report(const char *what)
    {
        if (std::find(s_reports.begin(), s_reports.end(), what) == s_reports.end())
        {
            s_reports.push_back(what);
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
        }
    }
}

CraftResultHost::Host &CraftResultHost::host()
{
    return *s_host;
}

void CraftResultHost::setHost(Host *host)
{
    s_host = host ? host : &s_defaultHost;
}

const std::vector<std::string> &CraftResultHost::unimplementedReports()
{
    return s_reports;
}

void CraftResultHost::clearUnimplementedReports()
{
    s_reports.clear();
}

// ---- derived CuiCraftManager queries -------------------------------------------------------------------------------------------------------

bool CraftResultHost::findManufactureSchematicAttributeValues(int index, StringId &id, float &minValue, float &maxValue, float &currentValue, float &resourceMaxValue)
{
    if (!host().hasManufactureSchematic())
        return false;
    // this, index, name, min, max, resourceMax, cur: the original passes its out parameters (min, max, cur, resourceMax) in that order
    return host().getExperimentAttribData(index, id, minValue, maxValue, resourceMaxValue, currentValue);
}

bool CraftResultHost::canExperiment()
{
    bool hasAttributes = false;
    if (host().hasManufactureSchematic())
        hasAttributes = host().getExperimentAttribCount() != 0;
    return host().findCurrentStage() == Crafting::CS_experiment && hasAttributes;
}

bool CraftResultHost::isCrafting()
{
    return host().findCurrentStage() != 0;
}

// ---- the default Host --------------------------------------------------------------------------------------------------------------------------

int CraftResultHost::Host::findCurrentStage()
{
    report("CraftResultHost::findCurrentStage (CuiCraftManager::findCurrentStage): no crafting session");
    return 0;
}

int CraftResultHost::Host::getFinalState()
{
    return m_finalState;
}

void CraftResultHost::Host::setFinalState(int state)
{
    m_finalState = state;
}

int CraftResultHost::Host::findCraftingLevel()
{
    report("CraftResultHost::findCraftingLevel (CuiCraftManager::findCraftingLevel): 0");
    return 0;
}

int CraftResultHost::Host::findPlayerCurrentExperimentPoints(bool)
{
    report("CraftResultHost::findPlayerCurrentExperimentPoints (CuiCraftManager): 0");
    return 0;
}

ManufactureSchematicObject *CraftResultHost::Host::getManufactureSchematic()
{
    report("CraftResultHost::getManufactureSchematic (CuiCraftManager): none");
    return nullptr;
}

bool CraftResultHost::Host::hasManufactureSchematic()
{
    return getManufactureSchematic() != nullptr;
}

int CraftResultHost::Host::getExperimentAttribCount()
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic ? schematic->getExperimentAttribCount() : 0;
}

float CraftResultHost::Host::getExperimentMod()
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic ? schematic->getExperimentMod() : 0.0f;
}

bool CraftResultHost::Host::getExperimentAttribData(int index, StringId &name, float &minValue, float &maxValue, float &resourceMaxValue, float &currentValue)
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic && schematic->getExperimentAttribData(index, name, minValue, maxValue, resourceMaxValue, currentValue);
}

int CraftResultHost::Host::getCustomizationCount()
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic ? schematic->getCustomizationCount() : 0;
}

bool CraftResultHost::Host::getCustomizationInfo(int n, std::string &name, int &minIndex, int &index, int &maxIndex)
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic && schematic->getCustomizationInfo(n, name, minIndex, index, maxIndex);
}

int CraftResultHost::Host::getCustomAppearanceCount()
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic ? schematic->getCustomAppearanceCount() : 0;
}

bool CraftResultHost::Host::getCustomAppearanceName(int n, std::string &name)
{
    ManufactureSchematicObject *const schematic = getManufactureSchematic();
    return schematic && schematic->getCustomAppearanceName(n, name);
}

void CraftResultHost::Host::setObjectName(const Unicode::String &name)
{
    if (ManufactureSchematicObject *const schematic = getManufactureSchematic())
        schematic->setObjectName(name);
}

void CraftResultHost::Host::setCount(int count)
{
    if (ManufactureSchematicObject *const schematic = getManufactureSchematic())
        schematic->setCount(count);
}

void CraftResultHost::Host::setCustomizationInfo(const std::string &variable, int value)
{
    if (ManufactureSchematicObject *const schematic = getManufactureSchematic())
        schematic->setCustomizationInfo(variable, value);
}

void CraftResultHost::Host::setCustomizationAppearance(int n)
{
    if (ManufactureSchematicObject *const schematic = getManufactureSchematic())
        schematic->setCustomizationAppearance(n);
}

ClientObject *CraftResultHost::Host::getSchematicPrototype()
{
    report("CraftResultHost::getSchematicPrototype (CuiCraftManager): none");
    return nullptr;
}

bool CraftResultHost::Host::canManufacture()
{
    report("CraftResultHost::canManufacture (CuiCraftManager): false");
    return false;
}

const std::pair<uint32_t, uint32_t> &CraftResultHost::Host::getCurrentDraftSchematicCrc()
{
    static const std::pair<uint32_t, uint32_t> s_none(0, 0);
    report("CraftResultHost::getCurrentDraftSchematicCrc (CuiCraftManager): 0,0");
    return s_none;
}

const Unicode::String &CraftResultHost::Host::getLocalizedAssemblyResult()
{
    static const Unicode::String s_empty;
    report("CraftResultHost::getLocalizedAssemblyResult (CuiCraftManager): empty");
    return s_empty;
}

void CraftResultHost::Host::customize()
{
    report("CraftResultHost::customize (CuiCraftManager::customize)");
}

void CraftResultHost::Host::experiment(const std::vector<std::pair<int, int> > &)
{
    report("CraftResultHost::experiment (CuiCraftManager::experiment)");
}

void CraftResultHost::Host::complete(bool, bool)
{
    report("CraftResultHost::complete (CuiCraftManager::complete)");
}

void CraftResultHost::Host::stopCrafting(bool, bool)
{
    report("CraftResultHost::stopCrafting (CuiCraftManager::stopCrafting)");
}

bool CraftResultHost::Host::getSinglePlayer()
{
    return false;       // the single player debug flag: a retail session never sets it
}

int CraftResultHost::Host::randomDraw()
{
    report("CraftResultHost::randomDraw (RandomGenerator::random on): 0");
    return 0;
}

ClientObject *CraftResultHost::Host::getPlayerDatapad()
{
    report("CraftResultHost::getPlayerDatapad (CuiInventoryManager::getPlayerDatapad): none");
    return nullptr;
}

std::string CraftResultHost::Host::getAppearanceTemplateName(ClientObject &object)
{
    const char *const name = object.getAppearanceTemplateName();
    return name ? std::string(name) : std::string();
}

ClientObject *CraftResultHost::Host::createObjectFromTemplateName(const std::string &templateName)
{
    return dynamic_cast<ClientObject *>(ObjectTemplate::createObject(templateName.c_str()));
}

ClientObject *CraftResultHost::Host::createObjectFromTemplateOf(ClientObject &object)
{
    const ObjectTemplate *const objectTemplate = object.getObjectTemplate();
    return objectTemplate ? dynamic_cast<ClientObject *>(objectTemplate->createObject()) : nullptr;       // template vtable +0x18
}

bool CraftResultHost::Host::hasCustomizationData(ClientObject &object)
{
    CustomizationData *const data = TangibleCustomization::fetchCustomizationData(object);
    if (!data)
        return false;
    data->release();
    return true;
}

bool CraftResultHost::Host::setPaletteVariableValue(ClientObject &object, const std::string &variable, int value)
{
    CustomizationData *const data = TangibleCustomization::fetchCustomizationData(object);
    if (!data)
        return false;
    PaletteColorCustomizationVariable *const palette = dynamic_cast<PaletteColorCustomizationVariable *>(data->findVariable(variable));    // typeinfo
    if (palette)
        palette->setValue(value);
    data->release();
    return palette != nullptr;
}

void CraftResultHost::Host::formatDraftAttribWeights(const DraftSchematicInfo &, Unicode::String &, const Unicode::String &)
{
    report("CraftResultHost::formatDraftAttribWeights (DraftSchematicInfo::formatDraftAttribWeights): empty tooltip");
}

void CraftResultHost::Host::createYesNoBox(const UIString &text, std::function<void(bool)> onClosed)
{
    collectWatchers();
    CuiMessageBox *const box = CuiMessageBox::createYesNoBox(text);
    if (!box)
    {
        report("CraftResultHost::createYesNoBox (CuiMessageBox::createYesNoBox): the \"/MsgBox\" page is missing, no box and the callback never runs");
        return;
    }
    YesNoBoxWatcher *const watcher = new YesNoBoxWatcher(onClosed);
    s_watchers.push_back(watcher);
    watcher->m_callback.connect(box->getTransceiverClosed(), *watcher, &YesNoBoxWatcher::onClosed);       // the receiver
}

void CraftResultHost::Host::createInfoBox(const UIString &text)
{
    CuiMessageBox::createInfoBox(text);         // UNIMPLEMENTED in CuiMessageBox itself: logs and returns null
}

UIBaseObject *CraftResultHost::Host::createColorEffector(const UIColor &color, float duration)
{
    return new UIColorEffector(color, duration, false, true, false);     // color, speed, background false, tint true, icon false
}

void CraftResultHost::Host::setEffectorTargetColor(UIBaseObject *effector, const UIColor &color)
{
    if (effector && effector->IsA(TUIColorEffector))
        static_cast<UIColorEffector *>(effector)->SetTargetColor(color);
}

// UIManager::CancelEffector, then UIManager::ExecuteEffector (the duplicate check is off: it was just cancelled)
void CraftResultHost::Host::restartEffector(UIBaseObject *effector, UIWidget &target)
{
    if (!effector || !effector->IsA(TUIEffector))
        return;
    UIEffector *const typed = static_cast<UIEffector *>(effector);
    UIManager::gUIManager().CancelEffector(typed, &target);
    UIManager::gUIManager().ExecuteEffector(typed, &target, true);
}

void CraftResultHost::Host::runnerToggleAll(UIWidget &widget, bool on)
{
    if (UIRunner *runner = dynamic_cast<UIRunner *>(&widget)) runner->ToggleAll(on);
    else report("CraftResultHost::runnerToggleAll: expected UIRunner");
}

void CraftResultHost::Host::runnerSetRunDelayAdvance(UIWidget &widget, int ms)
{
    if (UIRunner *runner = dynamic_cast<UIRunner *>(&widget)) runner->SetRunDelayAdvance(ms);
    else report("CraftResultHost::runnerSetRunDelayAdvance: expected UIRunner");
}

void CraftResultHost::Host::runnerSetPaused(UIWidget &widget, bool paused)
{
    if (UIRunner *runner = dynamic_cast<UIRunner *>(&widget)) runner->SetPaused(paused);
    else report("CraftResultHost::runnerSetPaused: expected UIRunner");
}

CraftResultHost::ColorPicker *CraftResultHost::Host::createColorPicker(UIPage &page)
{
    // CuiColorPicker's constructor takes its "volumePage" CodeData object as a UIVolumePage (type 0x27) and ends in Fatal otherwise.  The UI library has no
    // UIVolumePage class, so on the pages of the installed assets that object is the loader's placeholder: the picker is made only where the volume page is one.
    const UIBaseObject *const codeData = page.GetObjectFromPath("CodeData", TUIData);
    UINarrowString path;
    // CuiMediator::getCodeDataObject falls back to a direct child when
    // CodeData does not specify a path.  The shipped crafting picker uses that case.
    const UIBaseObject *volume = nullptr;
    if (codeData)
        volume = codeData->GetPropertyNarrow(UILowerString("volumePage"), path) ? page.GetObjectFromPath(path.c_str()) : page.GetChild("volumePage");
    if (!volume || !volume->IsA(TUIVolumePage))
    {
        report("CraftResultHost::createColorPicker: CuiColorPicker needs a UIVolumePage \"volumePage\" and the UI library has no UIVolumePage class; "
               "no colour picker");
        return nullptr;
    }
    return new RealColorPicker(page);                                              // `new 0xdc` + CuiColorPicker::CuiColorPicker
}
