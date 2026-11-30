// SwgCuiCraftExperiment.cpp -- see SwgCuiCraftExperiment.h.
#include "SwgCuiCraftExperiment.h"

#include "ClientObject.h"
#include "CraftResultMessages.h"
#include "CraftResultHost.h"
#include "CraftWidgets.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsCraft.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "Ftol.h"
#include "SwgCuiCraftExperimentAttrib.h"
#include "SwgCuiInventoryInfo.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UILowerString.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cstdio>

const char *const SwgCuiCraftExperiment::MediatorName = "WS_CraftExperiment";
const char *const SwgCuiCraftExperiment::PagePath = "/Craft.Experiment";

namespace
{
    const char *const cs_mediatorOption = "WS_CraftOption";
    const char *const cs_mediatorCustomize = "WS_CraftCustomize";
}

SwgCuiCraftExperiment::SwgCuiCraftExperiment(UIPage &page)
: CuiMediator("SwgCuiCraftExperiment", page),
  UIEventCallback(),
  m_buttonNext(nullptr),
  m_buttonExperiment(nullptr),
  m_transition(false),
  m_callback(new MessageDispatch::Callback),
  m_attribMediators(new AttribMediatorVector),
  m_attribSample(nullptr),
  m_compositeAttribs(nullptr),
  m_compositePoints(nullptr),
  m_samplePoint(nullptr),
  m_pagePointsCurParent(nullptr),
  m_pageComplexityCur(nullptr),
  m_textPointsCur(nullptr),
  m_textComplexityCur(nullptr),
  m_textRiskPercent(nullptr),
  m_runnerRisk(nullptr),
  m_remainingPoints(0),
  m_updatePoints(false),
  m_effectorRisk(nullptr),
  m_effectorComplexity(nullptr),
  m_mediatorInfo(nullptr),
  m_sessionEnded(false)
{
    // two colour effectors (white, 1.0 seconds, no loop / reverse ...): on the colour; the window never starts the risk one
    m_effectorRisk = CraftResultHost::host().createColorEffector(UIColor::white, 1.0f);
    m_effectorComplexity = CraftResultHost::host().createColorEffector(UIColor::white, 1.0f);
    if (m_effectorRisk)
        m_effectorRisk->Attach(nullptr);
    if (m_effectorComplexity)
        m_effectorComplexity->Attach(nullptr);

    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIButton, m_buttonExperiment, "buttonExperiment", false);
    getCodeDataObject(TUIPage, m_attribSample, "attribSample", false);
    getCodeDataObject(TUIComposite, m_compositeAttribs, "compositeAttribs", false);
    m_runnerRisk = CraftWidgets::findRunner(*this, "runnerRisk", false);
    getCodeDataObject(TUIText, m_textRiskPercent, "textRiskPercent", false);
    getCodeDataObject(TUIPage, m_pageComplexityCur, "ComplexityCur", false);
    getCodeDataObject(TUIText, m_textPointsCur, "textPointsCur", false);
    getCodeDataObject(TUIText, m_textComplexityCur, "textComplexityCur", false);
    getCodeDataObject(TUIComposite, m_compositePoints, "compositePoints", false);
    getCodeDataObject(TUIPage, m_samplePoint, "sampleExpPoint", false);

    UIPage *pageMediatorInfo = nullptr;
    getCodeDataObject(TUIPage, pageMediatorInfo, "pageMediatorInfo", false);
    m_mediatorInfo = new SwgCuiInventoryInfo(*pageMediatorInfo, false);
    m_mediatorInfo->fetch();

    m_textPointsCur->SetPreLocalized(true);
    m_textRiskPercent->SetPreLocalized(true);
    m_textComplexityCur->SetPreLocalized(true);

    m_pagePointsCurParent = m_compositePoints->GetParentWidget();

    registerMediatorObject(*m_pagePointsCurParent, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_buttonExperiment, true);

    m_attribSample->Attach(nullptr);                                                // vtable +0x10
    m_attribSample->GetParent()->RemoveChild(m_attribSample);                       // vtable +0x44

    m_attribSample->SetVisible(false);                                              // vtable +0xb4
    m_samplePoint->SetVisible(false);

    m_compositePoints->Clear();                                                     // vtable +0xf0

    setState(MS_closeable);                                                         // states |= 4
}

SwgCuiCraftExperiment::~SwgCuiCraftExperiment()
{
    m_mediatorInfo->release();
    m_mediatorInfo = nullptr;

    delete m_callback;
    m_callback = nullptr;

    releaseMediators();

    delete m_attribMediators;
    m_attribMediators = nullptr;

    m_attribSample->Detach(nullptr);                                                // vtable +0x14
    m_attribSample = nullptr;

    m_buttonNext = nullptr;
    m_buttonExperiment = nullptr;
    m_compositeAttribs = nullptr;
    m_pageComplexityCur = nullptr;
    m_remainingPoints = 0;
    m_textPointsCur = nullptr;
    m_textComplexityCur = nullptr;
    m_pagePointsCurParent = nullptr;

    if (m_effectorRisk)
        m_effectorRisk->Detach(nullptr);
    if (m_effectorComplexity)
        m_effectorComplexity->Detach(nullptr);
    m_effectorRisk = nullptr;
    m_effectorComplexity = nullptr;
}

void SwgCuiCraftExperiment::performActivate()
{
    m_sessionEnded = false;

    if (!CraftResultHost::isCrafting())
    {
        onSessionEnded(true);
        return;
    }

    m_buttonNext->SetEnabled(true);
    CuiManager::requestPointer(true);
    m_mediatorInfo->activate();
    CraftResultHost::host().runnerToggleAll(*m_runnerRisk, false);

    releaseMediators();

    m_remainingPoints = CraftResultHost::host().findPlayerCurrentExperimentPoints(true);

    populateAttribs();
    updateAttribs();
    updatePoints();

    m_transition = false;

    m_callback->connect(*this, &SwgCuiCraftExperiment::onCustomize, static_cast<CraftMessages::Customize *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftExperiment::onExperiment, static_cast<CraftMessages::Experiment *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftExperiment::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftExperiment::onComplexityChange, static_cast<ClientObject::Messages::ComplexityChange *>(nullptr));

    setIsUpdating(true);
}

void SwgCuiCraftExperiment::performDeactivate()
{
    CuiManager::requestPointer(false);
    setIsUpdating(false);

    m_callback->disconnect(*this, &SwgCuiCraftExperiment::onCustomize, static_cast<CraftMessages::Customize *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftExperiment::onExperiment, static_cast<CraftMessages::Experiment *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftExperiment::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftExperiment::onComplexityChange, static_cast<ClientObject::Messages::ComplexityChange *>(nullptr));

    releaseMediators();
    m_mediatorInfo->deactivate();
    m_compositeAttribs->Clear();                                                    // vtable +0xf0
}

void SwgCuiCraftExperiment::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonNext)
    {
        if (m_remainingPoints == 0)
        {
            m_buttonNext->SetEnabled(false);
            CraftResultHost::host().customize();
            return;
        }

        // unspent points: ask before going on
        CuiStringVariablesData data;
        data.digit_i = m_remainingPoints;
        UIString text;
        CuiStringVariablesManager::process(CuiStringIdsCraft::confirm_exp_done_prose(), data, text);
        CraftResultHost::host().createYesNoBox(text, [this](bool affirmative) { onMessageBoxClosedNext(affirmative); });
        m_buttonNext->SetEnabled(false);
    }
    else if (context == m_buttonExperiment)
    {
        std::vector<std::pair<int, int> > attribExp;
        attribExp.reserve(m_attribMediators->size());
        int i = 0;
        for (AttribMediatorVector::const_iterator it = m_attribMediators->begin(); it != m_attribMediators->end(); ++it, ++i)
            attribExp.push_back(std::make_pair(i, (*it)->getExp()));
        CraftResultHost::host().experiment(attribExp);
    }
}

bool SwgCuiCraftExperiment::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_pagePointsCurParent && msg.Type == UIMessage::LeftMouseDown)
    {
        recoverAllExperimentPoints();
        return false;
    }
    return true;
}

void SwgCuiCraftExperiment::onMessageBoxClosedNext(bool affirmative)
{
    if (!affirmative)
    {
        m_buttonNext->SetEnabled(true);
        return;
    }
    CraftResultHost::host().customize();
}

void SwgCuiCraftExperiment::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    if (!m_transition)
    {
        if (m_updatePoints)
        {
            m_updatePoints = false;
            updatePoints();
        }
        return;
    }

    m_transition = false;
    deactivate();

    if (CraftResultHost::host().canManufacture())
    {
        CuiMediatorFactory::activateInWorkspace(cs_mediatorOption, false, true);
        return;
    }
    CraftResultHost::host().setFinalState(CraftResultHost::FS_proto);
    CuiMediatorFactory::activateInWorkspace(cs_mediatorCustomize, false, true);
}

void SwgCuiCraftExperiment::recoverAllExperimentPoints()
{
    for (AttribMediatorVector::iterator it = m_attribMediators->begin(); it != m_attribMediators->end(); ++it)
        (*it)->setExp(0);
}

void SwgCuiCraftExperiment::onCustomize(const int &)
{
    m_transition = true;
}

void SwgCuiCraftExperiment::onExperiment(const int &)
{
    // force an attribute re-fetch for the info
    m_mediatorInfo->setObject(m_mediatorInfo->getObject(), true);
    updateAttribs();
    updatePoints();
}

void SwgCuiCraftExperiment::releaseMediators()
{
    for (AttribMediatorVector::iterator it = m_attribMediators->begin(); it != m_attribMediators->end(); ++it)
        (*it)->release();
    m_attribMediators->clear();

    UIBaseObject::UIObjectList children;
    m_compositeAttribs->GetChildren(children);                                      // vtable +0x50
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        m_compositeAttribs->RemoveChild(*it);                                       // vtable +0x44
}

void SwgCuiCraftExperiment::updatePoints()
{
    CraftResultHost::Host &host = CraftResultHost::host();

    const int curPoints = host.findPlayerCurrentExperimentPoints(false);
    m_buttonExperiment->SetEnabled(m_remainingPoints < curPoints);

    {
        UIString text;
        UIUtils::FormatLong(text, m_remainingPoints);
        m_textPointsCur->SetLocalText(text);
    }

    {
        // one widget per available point, the first m_remainingPoints (counted from the end of the list) enabled
        const UIBaseObject::UIObjectList &children = m_compositePoints->GetChildrenRef();
        while (static_cast<int>(children.size()) < curPoints)
        {
            UIBaseObject *const duplicate = m_samplePoint->DuplicateObject();       // vtable +0x6c
            m_compositePoints->AddChild(duplicate);                                 // vtable +0x40
            duplicate->Link();                                                      // vtable +0x68
        }

        int count = 0;
        for (UIBaseObject::UIObjectList::const_reverse_iterator it = children.rbegin(); it != children.rend(); ++it, ++count)
        {
            UIWidget *const widget = static_cast<UIWidget *>(*it);
            if (count < curPoints)
            {
                widget->SetVisible(true);                                           // vtable +0xb4
                widget->SetEnabled(count < m_remainingPoints);
            }
            else
                widget->SetVisible(false);
        }

        m_compositePoints->Pack();                                                  // vtable +0xec
    }

    // ---- the risk: the worst attribute plus five percent for every further changed attribute -------------------------------------------------
    int riskMod = 0;
    int numAttributesModified = 0;
    int maxAttributeRisk = 0;

    if (host.hasManufactureSchematic())
        riskMod = SharedMath::ftolLow32(host.getExperimentMod());                   // __ftol

    for (AttribMediatorVector::iterator it = m_attribMediators->begin(); it != m_attribMediators->end(); ++it)
    {
        Attrib *const attrib = *it;
        attrib->setExpPointsAvailable(m_remainingPoints);

        const int exp = attrib->getExp();
        if (exp != 0)
        {
            ++numAttributesModified;
            const int risk = ((exp * 5 - 0x32) * 2) / 2 - riskMod + 100;            // 100 - ((100 - exp * 10) / 2 + riskMod)
            maxAttributeRisk = std::max(maxAttributeRisk, risk);
        }
    }

    if (numAttributesModified > 0)
        maxAttributeRisk += (numAttributesModified - 1) * 5;

    {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%d%%", maxAttributeRisk);
        m_textRiskPercent->SetLocalText(Unicode::narrowToWide(buffer));

        static const UILowerString s_runLoops("RunLoops");
        static const UILowerString s_runAdvance("RunAdvance");
        if (maxAttributeRisk != 0)
        {
            host.runnerSetRunDelayAdvance(*m_runnerRisk, std::max(0, 100 - maxAttributeRisk) * 4);
            m_runnerRisk->SetEnabled(true);
            m_runnerRisk->SetPropertyInteger(s_runLoops, 0);
            m_runnerRisk->SetPropertyInteger(s_runAdvance, 1);
        }
        else
        {
            m_runnerRisk->SetPropertyInteger(s_runAdvance, -1);
            m_runnerRisk->SetPropertyInteger(s_runLoops, 1);
            m_runnerRisk->SetEnabled(false);
        }
        host.runnerSetPaused(*m_runnerRisk, false);
    }
}

int SwgCuiCraftExperiment::fetchPoints(int requestedCount)
{
    const int moved = std::min(m_remainingPoints, requestedCount);
    if (moved != 0)
    {
        m_remainingPoints -= moved;
        m_updatePoints = true;
    }
    return moved;
}

int SwgCuiCraftExperiment::releasePoints(int requestedCount)
{
    const int curPoints = CraftResultHost::host().findPlayerCurrentExperimentPoints(false);
    const int moved = std::min(curPoints - m_remainingPoints, requestedCount);
    if (moved != 0)
    {
        m_remainingPoints += moved;
        m_updatePoints = true;
    }
    return moved;
}

SwgCuiCraftExperiment::Attrib *SwgCuiCraftExperiment::createAttribMediator(int attribIndex)
{
    // DuplicateObject needs a parent
    m_attribSample->SetParent(&getPage());
    UIPage *const attribDuplicate = dynamic_cast<UIPage *>(m_attribSample->DuplicateObject());   // vtable +0x6c, __RTDynamicCast
    m_attribSample->SetParent(nullptr);

    attribDuplicate->SetVisible(true);
    attribDuplicate->SetHeight(m_compositeAttribs->GetHeight());                    // vtable +0x80
    attribDuplicate->SetLocation(0L, 0L, false);
    m_compositeAttribs->AddChild(attribDuplicate);                                  // vtable +0x40
    attribDuplicate->Link();                                                        // vtable +0x68
    attribDuplicate->ForcePackChildren();

    Attrib *const attribMediator = new Attrib(*attribDuplicate, *this);
    attribMediator->fetch();
    attribMediator->activate();

    StringId id;
    float minValue = 0.0f, maxValue = 0.0f, curValue = 0.0f, resourceMaxValue = 0.0f;
    CraftResultHost::findManufactureSchematicAttributeValues(attribIndex, id, minValue, maxValue, curValue, resourceMaxValue);
    attribMediator->setAttrib(attribIndex, id, minValue, maxValue, curValue, resourceMaxValue);

    attribMediator->setExp(0);
    m_attribMediators->push_back(attribMediator);

    return attribMediator;
}

void SwgCuiCraftExperiment::updateAttribs()
{
    for (AttribMediatorVector::iterator it = m_attribMediators->begin(); it != m_attribMediators->end(); ++it)
    {
        Attrib *const attribMediator = *it;
        const int attribIndex = attribMediator->getIndex();                         // +0xf4

        StringId id;
        float minValue = 0.0f, maxValue = 0.0f, curValue = 0.0f, resourceMaxValue = 0.0f;
        CraftResultHost::findManufactureSchematicAttributeValues(attribIndex, id, minValue, maxValue, curValue, resourceMaxValue);
        attribMediator->setAttrib(attribIndex, id, minValue, maxValue, curValue, resourceMaxValue);
    }

    updateComplexity();

    m_mediatorInfo->setObject(CraftResultHost::host().getSchematicPrototype(), true);
}

void SwgCuiCraftExperiment::updateComplexity()
{
    ClientObject *const proto = CraftResultHost::host().getSchematicPrototype();
    if (!proto)
        return;

    const int complexity = SharedMath::ftolLow32(proto->getComplexity());          // __ftol

    UIWidget *const parent = static_cast<UIWidget *>(m_pageComplexityCur->GetParent());
    const long parentHeight = parent->GetHeight();
    static const UILowerString s_marginValue("marginValue");
    UIRect margin;
    parent->GetPropertyRect(s_marginValue, margin);
    const long usableHeight = parentHeight - margin.bottom - margin.top;

    m_pageComplexityCur->SetHeight((usableHeight * complexity) / 100);              // vtable +0x80
    m_pageComplexityCur->SetLocation(m_pageComplexityCur->GetLocation().x, parentHeight - m_pageComplexityCur->GetHeight() - margin.bottom, false);

    // the bar blends from cyan (empty) to violet (complex): UIColor::lerp(cyan, violet, complexity * 0.01f)
    const X87::Rounder r;
    const float t = static_cast<float>(r(static_cast<double>(complexity) * static_cast<double>(0.01f)));
    CraftResultHost::host().setEffectorTargetColor(m_effectorComplexity, CraftWidgets::lerpColor(UIColor::cyan, UIColor::violet, t));
    CraftResultHost::host().restartEffector(m_effectorComplexity, *m_pageComplexityCur);

    UIString text;
    UIUtils::FormatLong(text, complexity);
    m_textComplexityCur->SetLocalText(text);
}

void SwgCuiCraftExperiment::populateAttribs()
{
    // releaseMediators () has already been called
    if (!CraftResultHost::host().getSinglePlayer())
    {
        if (!CraftResultHost::host().hasManufactureSchematic())
            return;

        const int attributeCount = CraftResultHost::host().getExperimentAttribCount();
        for (int i = 0; i < attributeCount; ++i)
            createAttribMediator(i);
    }
    else
    {
        // the single player test attributes
        createAttribMediator(0)->setAttrib(0, StringId("attr", "one"), 0.05f, 1.0f, 0.2f, 0.9f);        // "attr", "one"
        createAttribMediator(1)->setAttrib(1, StringId("attr", "two"), 0.0f, 0.5f, 0.05f, 0.3f);
        createAttribMediator(2)->setAttrib(2, StringId("attr", "three"), 0.05f, 0.7f, 0.3f, 0.6f);
    }

    m_compositeAttribs->ForcePackChildren();
}

void SwgCuiCraftExperiment::onSessionEnded(const bool &)
{
    m_sessionEnded = true;
    closeNextFrame();
}

bool SwgCuiCraftExperiment::close()
{
    CraftResultHost::host().stopCrafting(m_sessionEnded, false);
    return true;
}

void SwgCuiCraftExperiment::onComplexityChange(const ClientObject &object)
{
    if (CraftResultHost::host().getSchematicPrototype() == &object)
        updateComplexity();
}
