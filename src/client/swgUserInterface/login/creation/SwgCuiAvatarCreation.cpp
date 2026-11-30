// SwgCuiAvatarCreation.cpp -- see SwgCuiAvatarCreation.h.
#include "SwgCuiAvatarCreation.h"

#include "Crc.h"
#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "StringId.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationUtil.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <limits>
#include <list>
#include <utility>
#include <vector>

namespace
{
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }
    SwgCuiCustomizationHost::Services &chost() { return SwgCuiCustomizationHost::services(); }

    bool s_testJediCreation = false;                                                // DebugFlags "ClientUserInterface" / "testJediCreation"

    const UILowerString kPropMale("appearanceMale");
    const UILowerString kPropFemale("appearanceFemale");
    const UILowerString kPropDefaultViewerPitch("DefaultViewerPitch");
    const UILowerString kPropDefaultViewerYaw("DefaultViewerYaw");

    // StringId(canonical "table:key").localize; without a LocalizationManager the text itself comes back
    Unicode::String localizeCanonical(const std::string &canonical)
    {
        if (!LocalizationManager::isInstalled())
            return Unicode::narrowToWide(canonical);
        return StringId(canonical).localize();
    }
}

void SwgCuiAvatarCreation::setTestJediCreation(bool b) { s_testJediCreation = b; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAvatarCreation::SwgCuiAvatarCreation(UIPage &page)
: CuiMediator("SwgCuiAvatarCreation", page),
  UIEventCallback(),
  m_okButton(nullptr),
  m_cancelButton(nullptr),
  m_avatarList(nullptr),
  m_infoText(nullptr),
  m_avatarNameText(nullptr),
  m_avatar(nullptr),
  m_objectViewer(nullptr),
  m_avatarMap(),
  m_buttonGender(nullptr),
  m_isLoading(false),
  m_gender(G_Female),
  m_autoConnected(false),
  m_purgePoolOnDeactivate(false)
{
    getCodeDataObject(TUIWidget, m_objectViewer, "ViewerWidget", false);
    m_objectViewer->SetLocalTooltip(SwgCuiLoginUtil::uiTextUI("tooltip_viewer_3d_controls"));
    m_objectViewer->SetPropertyFloat(kPropDefaultViewerPitch, chost().viewerGetCameraPitch ? chost().viewerGetCameraPitch(m_objectViewer) : 0.0f);       // viewer +0x128
    m_objectViewer->SetPropertyFloat(kPropDefaultViewerYaw, chost().viewerGetCameraYaw ? chost().viewerGetCameraYaw(m_objectViewer) : 0.0f);             // viewer +0x124

    getCodeDataObject(TUIText, m_infoText, "textInfo", false);
    getCodeDataObject(TUIText, m_avatarNameText, "textName", false);
    getCodeDataObject(TUIButton, m_okButton, "buttonNext", false);
    getCodeDataObject(TUIButton, m_cancelButton, "buttonPrev", false);
    getCodeDataObject(TUIList, m_avatarList, "listSpecies", false);
    getCodeDataObject(TUIButton, m_buttonGender, "buttonGender", false);

    m_avatarNameText->SetPreLocalized(true);
    m_avatarNameText->SetPropertyBoolean(UIText::PropertyName::TextUnroll, false);          // SetTextUnroll
    m_avatarNameText->SetPropertyBoolean(UIText::PropertyName::TextUnrollOnce, true);
    m_infoText->SetPreLocalized(true);
    m_infoText->SetPropertyBoolean(UIText::PropertyName::TextUnroll, false);
    m_infoText->SetPropertyBoolean(UIText::PropertyName::TextUnrollOnce, true);

    bool isMale = false;
    if (m_buttonGender->GetPropertyBoolean(UILowerString("ismale"), isMale))
        m_gender = isMale ? G_Male : G_Female;
    if (m_gender == G_Female)
    {
        m_buttonGender->Press();
        m_gender = G_Male;
    }

    // filter out the species that this account is not allowed to create (the male template decides for both genders)
    if (UIDataSource *const ds = m_avatarList->GetDataSource())
    {
        const std::list<UIData *> data(ds->GetDataList());                          // a copy: the loop removes children
        for (std::list<UIData *>::const_iterator it = data.begin(); it != data.end(); ++it)
        {
            UIData *const entry = *it;
            std::string maleTemplate;
            entry->GetPropertyNarrow(kPropMale, maleTemplate);
            const std::string serverTemplate = SwgCuiAvatarCreationHelper::convertSharedToServer(maleTemplate);
            const uint32_t crc = Crc::calculate(serverTemplate.c_str());
            const uint32_t bits = chost().getGameFeatureBits ? chost().getGameFeatureBits() : 0;
            bool allowed = true;
            if (chost().canCreateCharacter)
                allowed = chost().canCreateCharacter(bits, crc);
            else
                SwgCuiCreationHost::unimplemented("SpeciesRestrictions::canCreateCharacter (SwgCuiCustomizationHost::Services::canCreateCharacter)");
            if (!allowed)
                ds->RemoveChild(entry);                                              // vtable +0x44
        }
    }
}

SwgCuiAvatarCreation::~SwgCuiAvatarCreation()
{
    m_okButton = nullptr;
    m_cancelButton = nullptr;
    m_avatarList = nullptr;
    m_infoText = nullptr;
    m_avatarNameText = nullptr;
    m_avatar = nullptr;
    m_objectViewer = nullptr;
    destroyAvatars();
}

void SwgCuiAvatarCreation::destroyAvatars()
{
    for (AvatarMap::iterator it = m_avatarMap.begin(); it != m_avatarMap.end(); ++it)
        if (it->second && host().destroyCreature)
            host().destroyCreature(it->second);                                      // deleting destructor (vtable +0)
    m_avatarMap.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiAvatarCreation::autoConnectOk() const
{
    return !m_autoConnected && SwgCuiLoginConfig::get().autoConnectToGameServer && SwgCuiLoginConfig::get().autoConnectToCentralServer && CuiLoginManager::getConnectedClusterId() != 0;
}

void SwgCuiAvatarCreation::performActivate()
{
    if (s_testJediCreation)
        SwgCuiAvatarCreationHelper::setCreatingJedi(true);

    m_purgePoolOnDeactivate = false;

    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);

    if (m_avatarList->GetLastSelectedRow() < 0)
        m_avatarList->SelectRow(0);

    m_okButton->AddCallback(this);
    m_cancelButton->AddCallback(this);
    m_avatarList->AddCallback(this);
    m_buttonGender->AddCallback(this);

    float f = 0.0f;
    if (m_objectViewer->GetPropertyFloat(kPropDefaultViewerPitch, f) && host().viewerSetCameraPitch)
        host().viewerSetCameraPitch(m_objectViewer, f);
    if (m_objectViewer->GetPropertyFloat(kPropDefaultViewerYaw, f) && chost().viewerSetCameraYaw)
        chost().viewerSetCameraYaw(m_objectViewer, f, true);

    SwgCuiCreationUtil::viewerSetPaused(m_objectViewer, false);

    m_avatarList->SetFocus();

    if (!autoConnectOk())
    {
        loadAllPlayerModels();
        updateAvatarSelection();
        setIsUpdating(true);
        m_isLoading = true;
    }
    else
    {
        CuiMediatorFactory::activate("AvatarSummary", nullptr, true);
        m_autoConnected = true;
        SwgCuiAvatarCreationHelper::finishCreation(true);
        deactivate();
    }
}

void SwgCuiAvatarCreation::performDeactivate()
{
    setIsUpdating(false);

    if (m_purgePoolOnDeactivate)
    {
        SwgCuiAvatarCreationHelper::purgePool(false);
        m_purgePoolOnDeactivate = false;
    }

    SwgCuiCreationUtil::viewerSetPaused(m_objectViewer, true);
    SwgCuiCreationUtil::viewerClearObjects(m_objectViewer);

    m_okButton->RemoveCallback(this);
    m_cancelButton->RemoveCallback(this);
    m_avatarList->RemoveCallback(this);
    m_buttonGender->RemoveCallback(this);

    destroyAvatars();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCreation::OnButtonPressed(UIWidget *context)
{
    if (context == m_okButton)
    {
        const UIData *const selectedData = m_avatarList->GetDataAtRow(m_avatarList->GetLastSelectedRow());

        std::string avatarTemplateName;
        if (selectedData)
            selectedData->GetPropertyNarrow(m_gender == G_Male ? kPropMale : kPropFemale, avatarTemplateName);

        if (avatarTemplateName.empty())
        {
            CuiMessageBox::createInfoBox(SwgCuiLoginUtil::uiTextUI("avatar_err_no_species_selected"), nullptr, true);
            return;
        }

        void *const object = chost().viewerGetLastObject ? chost().viewerGetLastObject(m_objectViewer) : nullptr;      // dynamic_cast<CreatureObject *>
        if (!object)
            return;

        // the avatar leaves the map: the customization screen owns it from here on
        const AvatarMap::iterator it = m_avatarMap.find(SwgCuiCreationUtil::objectTemplateName(object));
        if (it != m_avatarMap.end())
            m_avatarMap.erase(it);

        SwgCuiAvatarCreationHelper::purgePool(false);
        SwgCuiAvatarCreationHelper::setCreature(object);
        SwgCuiAvatarCreationHelper::setCreatureCustomized(false);
        SwgCuiAvatarCreationHelper::requestRandomName(false);

        // on to the appearance screen
        SwgCuiLoginHost::startTransition("AvatarCreation", "AvatarCustomize");
    }
    else if (context == m_cancelButton)
    {
        SwgCuiAvatarCreationHelper::purgePool(false);

        const bool singlePlayer = SwgCuiLoginHost::services().getSinglePlayer && SwgCuiLoginHost::services().getSinglePlayer();
        SwgCuiLoginHost::startTransition("AvatarCreation", singlePlayer ? "SceneSelection" : "AvatarSelection");
    }
    else if (context == m_buttonGender)
    {
        m_gender = (m_gender == G_Male) ? G_Female : G_Male;
        updateAvatarSelection();
    }
}

bool SwgCuiAvatarCreation::areAllDetailLevelsAvailable()
{
    bool available = true;
    for (AvatarMap::const_iterator it = m_avatarMap.begin(); it != m_avatarMap.end(); ++it)
        if (it->second)
            available = SwgCuiAvatarCreationHelper::areAllDetailLevelsAvailable(it->second) && available;
    return available;
}

void SwgCuiAvatarCreation::loadAllPlayerModels()
{
    if (UIDataSource *const ds = m_avatarList->GetDataSource())
    {
        const UIDataSource::UIDataList &data = ds->GetDataList();
        for (UIDataSource::UIDataList::const_iterator it = data.begin(); it != data.end(); ++it)
        {
            const UIData *const entry = *it;
            const UILowerString *const props[2] = { &kPropMale, &kPropFemale };
            for (int i = 0; i < 2; ++i)
            {
                std::string templateName;
                if (!entry->GetPropertyNarrow(*props[i], templateName))
                    continue;
                const AvatarMap::const_iterator found = m_avatarMap.find(templateName);
                if (found == m_avatarMap.end() || !found->second)
                    m_avatarMap[templateName] = createPlayerModel(templateName);
            }
        }
    }

    // force a load of all assets
    areAllDetailLevelsAvailable();
}

void *SwgCuiAvatarCreation::createPlayerModel(const std::string &templateName)
{
    void *const creature = host().createCreature ? host().createCreature(templateName) : nullptr;
    if (!creature)
    {
        Warning("SwgCuiAvatarCreation failed [%s]", templateName.c_str());
        return nullptr;
    }

    // the avatar's scale is the midpoint of its template's range
    float scaleMin = 0.0f;
    float scaleMax = 0.0f;
    if (chost().getScaleRange && chost().getScaleRange(creature, scaleMin, scaleMax) && host().setScaleFactor)
        host().setScaleFactor(creature, static_cast<float>((static_cast<double>(scaleMax) + static_cast<double>(scaleMin)) * 0.5));

    if (chost().attachCreatureController)
        chost().attachCreatureController(creature);                                // new CreatureController, setController
    if (chost().endBaselines)
        chost().endBaselines(creature);                                             // vtable +0x7c

    // preload all the detail levels of the appearance
    if (chost().preloadDetailLevels)
        chost().preloadDetailLevels(creature, false);

    if (chost().getCharacterCreationLoadoutsEnabled && chost().getCharacterCreationLoadoutsEnabled())
    {
        if (chost().setupLoadout)
            chost().setupLoadout(creature);
        if (chost().setupDefaultHair)
            chost().setupDefaultHair(creature);
    }
    return creature;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCreation::updateAvatarSelection()
{
    const UIData *const selectedData = m_avatarList->GetDataAtRow(m_avatarList->GetLastSelectedRow());

    if (!selectedData)
    {
        if (m_avatar)
            SwgCuiCreationUtil::viewerClearObjects(m_objectViewer);
        SwgCuiCreationUtil::clearText(*m_avatarNameText);
        SwgCuiCreationUtil::clearText(*m_infoText);
        return;
    }

    UIString selectionName;
    selectedData->GetProperty(UILowerString("LocalText"), selectionName);            // vtable +0x34

    std::string templateName;
    selectedData->GetPropertyNarrow(m_gender == G_Male ? kPropMale : kPropFemale, templateName);

    m_avatarNameText->SetLocalText(selectionName);

    if (m_avatar)
        SwgCuiCreationUtil::viewerClearObjects(m_objectViewer);

    const AvatarMap::const_iterator found = m_avatarMap.find(templateName);
    if (found != m_avatarMap.end())
        m_avatar = found->second;

    if (!m_avatar)
    {
        m_avatar = createPlayerModel(templateName);
        if (!m_avatar)
        {
            CuiMessageBox::createInfoBox(SwgCuiLoginUtil::uiTextUI("avatar_err_avatar_not_found"), nullptr, true);
            m_avatarList->SelectRow(-1);
            return;
        }
        m_avatarMap[templateName] = m_avatar;
    }

    if (host().resetRotateTranslate)
        host().resetRotateTranslate(m_avatar);                                       // vtable +0x58

    void *const pedestal = SwgCuiAvatarCreationHelper::getPedestal();
    if (!pedestal)
        Warning("No pedestal for SwgCuiAvatarCreation");
    else
    {
        if (host().resetRotateTranslate)
            host().resetRotateTranslate(pedestal);
        SwgCuiCreationUtil::viewerAddObject(m_objectViewer, pedestal);
        // the avatar stands on top of the pedestal's box extent
        const float top = chost().getPedestalBoxTop ? chost().getPedestalBoxTop(pedestal) : std::numeric_limits<float>::quiet_NaN();
        if (top == top && chost().moveInObjectSpace)
        {
            const float height = static_cast<float>(static_cast<double>(top) + static_cast<double>(SwgCuiAvatarCreationHelper::getPedestalOffsetFromTop()));
            chost().moveInObjectSpace(m_avatar, 0.0f * height, 1.0f * height, 0.0f * height);        // Vector::unitY * height
        }
    }

    SwgCuiCreationUtil::viewerAddObject(m_objectViewer, m_avatar);
    SwgCuiCreationUtil::viewerSetViewDirty(m_objectViewer, true);
    SwgCuiCreationUtil::viewerSetCameraForceTarget(m_objectViewer, true);
    SwgCuiCreationUtil::viewerRecomputeZoom(m_objectViewer);
    SwgCuiCreationUtil::viewerSetCameraForceTarget(m_objectViewer, false);
    SwgCuiCreationUtil::viewerSetViewDirty(m_objectViewer, true);

    // the description: the "Description" string id, then the species' skill and its statistic modifiers
    Unicode::String desc;
    std::string descEncoded;
    if (!selectedData->GetPropertyNarrow(UILowerString("Description"), descEncoded))
        desc = Unicode::narrowToWide(std::string("NO DESCRIPTION SPECIFIED"));
    else
        desc = localizeCanonical(descEncoded);
    desc.push_back(static_cast<Unicode::unicode_char_t>('\n'));

    std::string skillName;
    if (!selectedData->GetPropertyNarrow(UILowerString("skill"), skillName))
        Warning("SwgCuiAvatarCreation data [%s] has no skill property", selectedData->GetFullPath().c_str());
    else
    {
        std::vector<std::pair<std::string, int> > modifiers;
        const bool skillExists = chost().getSkillStatisticModifiers && chost().getSkillStatisticModifiers(skillName, modifiers);
        if (!chost().getSkillStatisticModifiers)
            SwgCuiCreationHost::unimplemented("SkillManager::getSkill (SwgCuiCustomizationHost::Services::getSkillStatisticModifiers)");
        else if (!skillExists)
            Warning("SwgCuiAvatarCreation data [%s] has bogus skill property [%s]", selectedData->GetFullPath().c_str(), skillName.c_str());
        else
        {
            Unicode::String tmp;
            if (host().localizeSkillName)
                tmp = host().localizeSkillName(skillName);
            desc.push_back(static_cast<Unicode::unicode_char_t>('\n'));
            desc += tmp;
            desc.push_back(static_cast<Unicode::unicode_char_t>('\n'));

            for (size_t i = 0; i < modifiers.size(); ++i)
            {
                tmp = chost().localizeSkillModName ? chost().localizeSkillModName(modifiers[i].first) : Unicode::String();
                char buf[128];
                std::snprintf(buf, sizeof(buf), "\\#.: \\>240%+d\\>000\n", modifiers[i].second);
                desc += Unicode::narrowToWide(std::string("\\>024\\#pcontrast1 "));
                desc += tmp;
                desc += Unicode::narrowToWide(std::string(buf));
            }
        }
    }

    m_infoText->SetLocalText(SwgCuiLoginUtil::toUIString(desc));
    m_infoText->ScrollToPoint(UIPoint::zero);
    // SetTextUnroll(true), then ResetUnroll: the flag change of the property restarts the unrolling, also when the flag was already set
    m_infoText->SetPropertyBoolean(UIText::PropertyName::TextUnroll, false);
    m_infoText->SetPropertyBoolean(UIText::PropertyName::TextUnroll, true);
}

void SwgCuiAvatarCreation::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_avatarList)
        updateAvatarSelection();
}

void SwgCuiAvatarCreation::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    if (m_isLoading)
    {
        if (m_avatar && !SwgCuiAvatarCreationHelper::areAllDetailLevelsAvailable(m_avatar))
            return;
        m_isLoading = false;
        SwgCuiLoginHost::signalTransitionReady("AvatarCreation");
    }
}
