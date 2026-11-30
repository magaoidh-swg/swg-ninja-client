// CuiIconManager.cpp -- see CuiIconManager.h.
#include "CuiIconManager.h"

#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "Crc.h"
#include "CuiDragInfo.h"
#include "CuiIconHost.h"
#include "CuiIconManagerCallback.h"
#include "CuiIconManagerObjectProperties.h"
#include "CuiIconViewer.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "LocalMachineOptionManager.h"
#include "ObjectAttributeManager.h"
#include "ResourceContainerObject.h"
#include "TangibleObject.h"
#include "UIButtonStyle.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIPalette.h"
#include "UIRectangleStyle.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "UIWidgetStyle.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"

#include <cstdlib>
#include <cstring>
#include <map>

#ifdef _MSC_VER
#define SWG_STRNICMP _strnicmp
#define SWG_STRICMP _stricmp
#else
#include <strings.h>
#define SWG_STRNICMP strncasecmp
#define SWG_STRICMP strcasecmp
#endif

namespace
{
    // statics of the original
    const unsigned long kResourceContainerObjectTag = 0x52434354;   // 'RCCT'
    const unsigned long kWaypointObjectTag = 0x53574159;            // 'SWAY'
    const unsigned long kMissionObjectTag = 0x534d534f;             // 'SMSO'
    const unsigned int kConditionInsured = 0x4;                     // (condition >> 2) & 1

    const std::string s_fontPathLarge("default_16");
    const std::string s_fontPathSmall("default_12");
    const std::string s_defaultString("default");
    const std::string s_droidCommandKey("droid+droidcommand_");
    const std::string s_waypointOverlayPath("/Styles.New.active.rs_default");
    const std::string s_cmdClientSocial("CMD_clientSocial");
    const std::string s_cmdClientMood("CMD_clientMood");

    // the crc of "jedi" (a static initialiser in the original); computed on first use so that the crc table of another TU exists
    uint32_t jediDisplayGroup()
    {
        static const uint32_t value = Crc::normalizeAndCalculate("jedi");
        return value;
    }

    typedef std::map<int, std::string> StyleMap;
    typedef std::map<int, StyleMap> StyleMapMap;
    StyleMapMap s_stylePathMap;

    typedef std::map<CuiDragInfo, UIImageStyle *> ImageStyleCache;
    typedef std::map<int, ImageStyleCache> ImageStyleCacheMap;
    ImageStyleCacheMap s_imageStyleCache;

    typedef std::map<CuiDragInfo, UIButtonStyle *> ButtonStyleCache;
    typedef std::map<int, ButtonStyleCache> ButtonStyleCacheMap;
    ButtonStyleCacheMap s_buttonStyleCache;

    typedef std::map<int, UIImageStyle *> FallbackStyleMap;
    FallbackStyleMap s_fallback;
    typedef std::map<int, UIButtonStyle *> FallbackButtonStyleMap;
    FallbackButtonStyleMap s_fallbackButton;

    struct ObjectInfo
    {
        CuiIconManagerCallback *callback;
        NetworkId containedById;
        int lastAttribUpdate;
        bool lastActive;
        bool initialized;
        int lastContent1;
        int lastContent2;
        bool minimalTooltip;
        bool lastInsured;
        CuiIconManagerObjectProperties objectProperties;

        explicit ObjectInfo(CuiIconManagerCallback *c = nullptr, bool minimal = true)
        : callback(c), containedById(), lastAttribUpdate(0), lastActive(false), initialized(false), lastContent1(-1), lastContent2(-1), minimalTooltip(minimal),
          lastInsured(false), objectProperties()
        {
        }

        ObjectInfo(CuiIconManagerCallback *c, Object &obj, bool minimal)
        : callback(c), containedById(), lastAttribUpdate(0), lastActive(false), initialized(false), lastContent1(-1), lastContent2(-1), minimalTooltip(minimal),
          lastInsured(false), objectProperties()
        {
            const ContainedByProperty *const containedBy = obj.getContainedByProperty();
            if (containedBy)
                containedById = containedBy->getContainedByNetworkId();
            const ClientObject *const clientObject = obj.asClientObject();
            if (clientObject)
                objectProperties.updateFromObject(*clientObject);
        }

        // the copy forgets what the icon showed (initialized, lastActive and the content values are reset)
        ObjectInfo(const ObjectInfo &rhs)
        : callback(rhs.callback), containedById(rhs.containedById), lastAttribUpdate(rhs.lastAttribUpdate), lastActive(false), initialized(false),
          lastContent1(-1), lastContent2(-1), minimalTooltip(rhs.minimalTooltip), lastInsured(rhs.lastInsured), objectProperties(rhs.objectProperties)
        {
        }

        ObjectInfo &operator=(const ObjectInfo &rhs)
        {
            if (this != &rhs)
            {
                callback = rhs.callback;
                containedById = rhs.containedById;
                lastAttribUpdate = rhs.lastAttribUpdate;
                initialized = false;
                lastActive = rhs.lastActive;
                lastContent1 = -1;
                lastContent2 = -1;
                minimalTooltip = rhs.minimalTooltip;
                lastInsured = rhs.lastInsured;
                objectProperties = rhs.objectProperties;
            }
            return *this;
        }
    };

    typedef std::multimap<CuiIconViewer *, ObjectInfo> ViewerMap;
    typedef std::map<int, ViewerMap> ViewerMapMap;
    ViewerMapMap s_viewerMapMap;

    bool s_installed = false;
    int s_activeStyleMap = 0;

    UIColor s_colorTextNormal;
    UIColor s_colorTextMagic;
    UIColor s_colorTextInsured;
    UIColor s_colorEquipped;
    UIColor s_colorDisabled;

    const UILowerString s_palColorTextNormal("text1");
    const UILowerString s_palColorTextMagic("textMagic");
    const UILowerString s_palColorTextInsured("textInsured");
    const UILowerString s_palColorEquipped("equipped");
    const UILowerString s_palColorDisabled("disabledObject");
    const UILowerString s_propPalBgTint("PalBgTint");
    const UILowerString s_propSavePalBgTint("SavePalBgTint");

    // the eleven option flags
    bool ms_entangleResistance = false;
    bool ms_coldResist = false;
    bool ms_conductivity = false;
    bool ms_decayResist = false;
    bool ms_flavor = false;
    bool ms_heatResist = false;
    bool ms_malleability = false;
    bool ms_potentialEnergy = false;
    bool ms_overallQuality = false;
    bool ms_shockResistance = false;
    bool ms_toughness = false;

    UIPage *rootPage()
    {
        return UIManager::gUIManager().GetRootPage();
    }

    UIBaseObject *objectFromPath(const std::string &path)
    {
        UIPage *const root = rootPage();
        return root ? root->GetObjectFromPath(path.c_str()) : nullptr;
    }

    // the original casts the object found at a path to the style type without looking at it; a path that names another kind of object would crash it
    UIImageStyle *imageStyleFromPath(const std::string &path)
    {
        UIBaseObject *const object = objectFromPath(path);
        return (object && object->IsA(TUIImageStyle)) ? static_cast<UIImageStyle *>(object) : nullptr;
    }

    UIButtonStyle *buttonStyleFromPath(const std::string &path)
    {
        UIBaseObject *const object = objectFromPath(path);
        return (object && object->IsA(TUIButtonStyle)) ? static_cast<UIButtonStyle *>(object) : nullptr;
    }

    ImageStyleCache &getImageStyleCache() { return s_imageStyleCache[s_activeStyleMap]; }
    ButtonStyleCache &getButtonStyleCache() { return s_buttonStyleCache[s_activeStyleMap]; }
    ViewerMap &getActiveViewMap() { return s_viewerMapMap[s_activeStyleMap]; }

    UIImageStyle *getFallbackStyle()
    {
        const FallbackStyleMap::const_iterator it = s_fallback.find(s_activeStyleMap);
        return it != s_fallback.end() ? it->second : nullptr;
    }

    UIButtonStyle *getFallbackButtonStyle()
    {
        const FallbackButtonStyleMap::const_iterator it = s_fallbackButton.find(s_activeStyleMap);
        return it != s_fallbackButton.end() ? it->second : nullptr;
    }

    const std::string &stylePath(CuiIconManager::StyleList list)
    {
        const StyleMap &styleMap = s_stylePathMap[s_activeStyleMap];
        const StyleMap::const_iterator it = styleMap.find(static_cast<int>(list));
        return it != styleMap.end() ? it->second : s_defaultString;
    }

    // damaged gear of these categories is drawn as disabled
    bool canBeDisabled(const TangibleObject &obj)
    {
        const NetworkId &id = obj.getNetworkId();
        if (id == NetworkId::cms_invalid || ClientObject::isFakeNetworkId(id))
            return false;
        const unsigned int gameObjectType = static_cast<unsigned int>(obj.getGameObjectType());
        return GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_weapon) || GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_armor) ||
               GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_jewelry) || GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_clothing) ||
               GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_tool) || GameObjectTypes::isTypeOf(gameObjectType, GameObjectTypes::GOT_component_saber_crystal);
    }

    void fillStyleMap(int scene, const char *const (&paths)[CuiIconManager::isl_count])
    {
        StyleMap &styleMap = s_stylePathMap[scene];
        for (int i = 0; i < static_cast<int>(CuiIconManager::isl_count); ++i)
            styleMap[i] = paths[i];
    }

    // the text of a count / content: "n", or "nk" from 1000 on (the integer divided by 1000)
    void formatQuantity(Unicode::String &out, int quantity)
    {
        if (quantity < 1000)
            UIUtils::FormatInteger(out, quantity);
        else
        {
            UIUtils::FormatInteger(out, quantity / 1000);
            out.push_back('k');
        }
    }

    const Object *containedByObject(const Object &object)   // ContainerInterface::getContainedByObject
    {
        const ContainedByProperty *const prop = object.getContainedByProperty();
        return prop ? prop->getContainedBy() : nullptr;
    }

    // swaps PalBgTint into SavePalBgTint (equipped / disabled backgrounds)
    void savePalBgTint(UIWidget &widget)
    {
        UIString palBgTint;
        if (widget.GetProperty(s_propPalBgTint, palBgTint))
        {
            widget.SetProperty(s_propSavePalBgTint, palBgTint);
            widget.RemoveProperty(s_propPalBgTint);
        }
    }

    void applyWaypointOverlay(CuiIconViewer &viewer, ObjectInfo &info, bool active)
    {
        if (active)
        {
            if (!info.lastActive || !info.initialized)
            {
                UIBaseObject *const object = UIManager::gUIManager().GetObjectFromPath(s_waypointOverlayPath.c_str(), TUIRectangleStyle);
                viewer.setOverlay(object ? static_cast<UIRectangleStyle *>(object) : nullptr);
            }
        }
        else if (info.lastActive || !info.initialized)
            viewer.setOverlay(nullptr);
        info.lastActive = active;
    }
}

const UILowerString CuiIconManager::Properties::ModifyBackgroundOpacity("ModifyBackgroundOpacity");

void CuiIconManager::install()
{
    // scene 0: "/styles.icon.*", scene 1: "/styles.space.icon.*" (the list order of the enum)
    static const char *const kGround[isl_count] = {
        "/styles.icon.mood.", "/styles.icon.social.", "/styles.icon.ui.", "/styles.icon.command.", "/styles.icon.state.", "/styles.icon.posture.",
        "/styles.icon.music.", "/styles.icon.faction.", "/styles.icon.jedi.", "default", "/styles.icon.fallback", "/styles.icon.button.neutral.style",
        "/styles.icon.button.combat1.style", "/styles.icon.button.combat2.style", "/styles.icon.button.combat3.style", "/styles.icon.button.social.style",
        "/styles.icon.button.ui.style", "/styles.icon.button.3d.style", "/styles.icon.button.inv.style", "/styles.icon.droid."
    };
    static const char *const kSpace[isl_count] = {
        "/styles.space.icon.mood.", "/styles.space.icon.social.", "/styles.space.icon.ui.", "/styles.space.icon.command.", "/styles.space.icon.state.",
        "/styles.space.icon.posture.", "/styles.space.icon.music.", "/styles.space.icon.faction.", "/styles.space.icon.jedi.", "default",
        "/styles.space.icon.fallback", "/styles.space.icon.button.neutral.style", "/styles.space.icon.button.combat1.style",
        "/styles.space.icon.button.combat2.style", "/styles.space.icon.button.combat3.style", "/styles.space.icon.button.social.style",
        "/styles.space.icon.button.ui.style", "/styles.space.icon.button.3d.style", "/styles.space.icon.button.inv.style", "/styles.space.icon.droid."
    };
    fillStyleMap(0, kGround);
    fillStyleMap(1, kSpace);

    s_installed = true;

    CurrentUserOptionManager::registerOption(ms_entangleResistance, "ClientUserInterface", "entangleResistance");
    CurrentUserOptionManager::registerOption(ms_coldResist, "ClientUserInterface", "coldResist");
    CurrentUserOptionManager::registerOption(ms_conductivity, "ClientUserInterface", "conductivity");
    CurrentUserOptionManager::registerOption(ms_decayResist, "ClientUserInterface", "decayResist");
    CurrentUserOptionManager::registerOption(ms_flavor, "ClientUserInterface", "flavor");
    CurrentUserOptionManager::registerOption(ms_heatResist, "ClientUserInterface", "heatResist");
    CurrentUserOptionManager::registerOption(ms_malleability, "ClientUserInterface", "malleability");
    CurrentUserOptionManager::registerOption(ms_potentialEnergy, "ClientUserInterface", "potentialEnergy");
    CurrentUserOptionManager::registerOption(ms_overallQuality, "ClientUserInterface", "overallQuality");
    CurrentUserOptionManager::registerOption(ms_shockResistance, "ClientUserInterface", "shockResistance");
    CurrentUserOptionManager::registerOption(ms_toughness, "ClientUserInterface", "toughness");
}

void CuiIconManager::remove()
{
    for (ImageStyleCacheMap::iterator scene = s_imageStyleCache.begin(); scene != s_imageStyleCache.end(); ++scene)
    {
        for (ImageStyleCache::iterator it = scene->second.begin(); it != scene->second.end(); ++it)
            if (it->second)
                it->second->Detach(nullptr);
    }
    s_imageStyleCache.clear();

    for (ButtonStyleCacheMap::iterator scene = s_buttonStyleCache.begin(); scene != s_buttonStyleCache.end(); ++scene)
    {
        for (ButtonStyleCache::iterator it = scene->second.begin(); it != scene->second.end(); ++it)
            if (it->second)
                it->second->Detach(nullptr);
    }
    s_buttonStyleCache.clear();

    for (FallbackStyleMap::iterator it = s_fallback.begin(); it != s_fallback.end(); ++it)
        if (it->second)
            it->second->Detach(nullptr);
    s_fallback.clear();

    for (FallbackButtonStyleMap::iterator it = s_fallbackButton.begin(); it != s_fallbackButton.end(); ++it)
        if (it->second)
            it->second->Detach(nullptr);
    s_fallbackButton.clear();

    s_installed = false;
}

bool CuiIconManager::isInstalled() { return s_installed; }

UIImageStyle *CuiIconManager::getFallback()
{
    UIImageStyle *fallbackStyle = getFallbackStyle();
    if (fallbackStyle)
        return fallbackStyle;

    fallbackStyle = imageStyleFromPath(stylePath(isl_fallback));
    if (fallbackStyle)
    {
        if (s_fallback.insert(std::make_pair(s_activeStyleMap, fallbackStyle)).second)
            fallbackStyle->Attach(nullptr);
    }
    return fallbackStyle;
}

UIButtonStyle *CuiIconManager::getFallbackButton()
{
    UIButtonStyle *fallbackButtonStyle = getFallbackButtonStyle();
    if (fallbackButtonStyle)
        return fallbackButtonStyle;

    fallbackButtonStyle = buttonStyleFromPath(stylePath(isl_fallback_btn));
    if (fallbackButtonStyle)
    {
        if (s_fallbackButton.insert(std::make_pair(s_activeStyleMap, fallbackButtonStyle)).second)
            fallbackButtonStyle->Attach(nullptr);
    }
    return fallbackButtonStyle;
}

std::string CuiIconManager::findIconPath(const CuiDragInfo &info)
{
    switch (info.type)
    {
    case CuiDragInfoTypes::CDIT_object:
        return std::string();

    case CuiDragInfoTypes::CDIT_macro:
    {
        std::string iconName;
        if (CuiIconHost::get().findMacroIcon(info.cmd, iconName))   // ClientMacroManager::findMacroData
        {
            const UIImageStyle *const imageStyle = findIcon(iconName);
            if (imageStyle)
                return imageStyle->GetFullPath();
        }
        return std::string();
    }

    case CuiDragInfoTypes::CDIT_command:
    {
        if (!info.cmd.empty())
            return stylePath(isl_ui) + info.cmd;

        if (info.str.empty())
        {
            Warning("Bad str");
            return std::string();
        }

        std::string cmdCopy = info.str;
        if (cmdCopy[0] == '/')
            cmdCopy.erase(0, 1);

        std::string token;
        size_t endpos = 0;
        if (Unicode::getFirstToken(cmdCopy, 0, endpos, token))   // the separators are " \n\r\t"
        {
            // a social?
            const uint32_t socialId = CuiIconHost::get().getSocialIdForCommandName(token);
            if (socialId)
            {
                std::string socialName;
                if (!CuiIconHost::get().getSocialNameByType(socialId, socialName))
                {
                    Warning("Unable to find social for id: %d (localized %s)", static_cast<int>(socialId), token.c_str());
                    return std::string();
                }
                return stylePath(isl_social) + socialName;
            }

            // a mood?
            const std::string lowerMoodCommand = Unicode::wideToNarrow(Unicode::toLower(CuiIconHost::get().getMoodCommand()));
            if (lowerMoodCommand == Unicode::toLower(token))
            {
                std::string localizedMoodName;
                if (Unicode::getFirstToken(cmdCopy, endpos + 1, endpos, localizedMoodName))
                {
                    if (!SWG_STRICMP(localizedMoodName.c_str(), "none"))
                        return stylePath(isl_mood) + "none";

                    const uint32_t moodId = CuiIconHost::get().getMoodByName(Unicode::narrowToWide(localizedMoodName));
                    if (moodId)
                    {
                        std::string moodName;
                        if (!CuiIconHost::get().getMoodCanonicalName(moodId, moodName))
                        {
                            Warning("Unable to find mood for id: %d (localized %s)", static_cast<int>(moodId), localizedMoodName.c_str());
                            return std::string();
                        }
                        return stylePath(isl_mood) + moodName;
                    }
                }
            }

            // a ui action: strip the parameters
            if (!SWG_STRNICMP(cmdCopy.c_str(), "ui action ", 10))
            {
                const size_t paramStartSpace = cmdCopy.find(' ', 10);
                if (paramStartSpace != std::string::npos)
                    return stylePath(isl_ui) + cmdCopy.substr(10, paramStartSpace - 10);
                Warning("CuiIconManager bad ui action [%s]", cmdCopy.c_str());
            }

            cmdCopy = token;
        }

        // jedi commands, then droid commands, then the plain command icons
        uint32_t displayGroup = 0;
        if (CuiIconHost::get().getCommandDisplayGroup(cmdCopy, displayGroup) && displayGroup == jediDisplayGroup())
            return stylePath(isl_jedi) + cmdCopy;

        if (cmdCopy.find(s_droidCommandKey) != std::string::npos)
            return stylePath(isl_astromech) + std::string("droid") + cmdCopy.erase(0, s_droidCommandKey.size());

        return stylePath(isl_commands) + cmdCopy;
    }

    default:
        break;
    }
    return std::string();
}

UIImageStyle *CuiIconManager::findIconImageStyle(const CuiDragInfo &info)
{
    if (info.type != CuiDragInfoTypes::CDIT_macro)
    {
        const ImageStyleCache &imageStyleCache = getImageStyleCache();
        const ImageStyleCache::const_iterator it = imageStyleCache.find(info);
        if (it != imageStyleCache.end())
            return it->second;
    }

    std::string path = findIconPath(info);

    UIImageStyle *imageStyle = imageStyleFromPath(path);
    if (!imageStyle)
    {
        // the root page may redirect the path (a property named like the path)
        UIPage *const root = rootPage();
        std::string redirectPath;
        if (root && root->GetPropertyNarrow(UILowerString(path), redirectPath) && !redirectPath.empty())
        {
            if (redirectPath[0] == '/')
                path = redirectPath;
            else
            {
                const size_t dotpos = path.rfind('.');
                if (dotpos != std::string::npos)
                {
                    path.erase(dotpos + 1);
                    path.append(redirectPath);
                }
            }
        }
        imageStyle = imageStyleFromPath(path);
    }

    if (!imageStyle)
    {
        imageStyle = getFallback();
        const char *const typeName = CuiDragInfo::getDragTypeString(info.type);
        Warning("Retrieving fallback icon for [%s] cmd=[%s] str=[%s]", typeName ? typeName : "(null)", info.cmd.c_str(), info.str.c_str());
    }

    if (info.type != CuiDragInfoTypes::CDIT_macro)
    {
        if (getImageStyleCache().insert(std::make_pair(info, imageStyle)).second && imageStyle)
            imageStyle->Attach(nullptr);
    }
    return imageStyle;
}

UIImageStyle *CuiIconManager::findIcon(const std::string &styleName)
{
    static const StyleList kSearchOrder[] = { isl_mood, isl_social, isl_ui, isl_commands, isl_jedi, isl_state, isl_posture, isl_music, isl_faction };
    for (size_t i = 0; i < sizeof(kSearchOrder) / sizeof(kSearchOrder[0]); ++i)
    {
        UIImageStyle *const imageStyle = imageStyleFromPath(stylePath(kSearchOrder[i]) + styleName);
        if (imageStyle)
            return imageStyle;
    }
    return nullptr;
}

const std::string &CuiIconManager::getSocialCommand() { return s_cmdClientSocial; }
const std::string &CuiIconManager::getMoodCommand() { return s_cmdClientMood; }

std::string CuiIconManager::findButtonPath(const CuiDragInfo &info)
{
    switch (info.type)
    {
    case CuiDragInfoTypes::CDIT_object:
        return stylePath(isl_object);

    case CuiDragInfoTypes::CDIT_macro:
        return stylePath(isl_ui_btn);

    case CuiDragInfoTypes::CDIT_command:
    {
        if (!info.cmd.empty())
            return stylePath(isl_ui_btn);

        if (info.str.empty())
        {
            Warning("Bad str");
            return stylePath(isl_fallback_btn);
        }

        std::string cmdCopy = info.str;
        if (cmdCopy[0] == '/')
            cmdCopy.erase(0, 1);

        std::string token;
        size_t endpos = 0;
        if (Unicode::getFirstToken(cmdCopy, 0, endpos, token) && !token.empty())
        {
            if (CuiIconHost::get().getSocialIdForCommandName(token))
                return stylePath(isl_social_btn);

            const std::string lowerMoodCommand = Unicode::wideToNarrow(Unicode::toLower(CuiIconHost::get().getMoodCommand()));
            if (lowerMoodCommand == Unicode::toLower(token))
            {
                std::string localizedMoodName;
                if (Unicode::getFirstToken(cmdCopy, endpos + 1, endpos, localizedMoodName))
                    return stylePath(isl_social_btn);
            }

            if (!SWG_STRNICMP(cmdCopy.c_str(), "ui action ", 10))
                return stylePath(isl_ui_btn);

            if (CuiIconHost::get().isCombatCommand(token))
            {
                const char c = token[token.size() - 1];
                if (c == '3')
                    return stylePath(isl_combat3);
                if (c == '2')
                    return stylePath(isl_combat2);
                return stylePath(isl_combat1);
            }
        }
        break;
    }

    default:
        break;
    }
    return stylePath(isl_fallback_btn);
}

UIButtonStyle *CuiIconManager::findButtonStyle(const CuiDragInfo &info)
{
    {
        const ButtonStyleCache &buttonStyleCache = getButtonStyleCache();
        const ButtonStyleCache::const_iterator it = buttonStyleCache.find(info);
        if (it != buttonStyleCache.end())
            return it->second;
    }

    const std::string path = findButtonPath(info);
    UIButtonStyle *const buttonStyle = buttonStyleFromPath(path);

    if (getButtonStyleCache().insert(std::make_pair(info, buttonStyle)).second && buttonStyle)
        buttonStyle->Attach(nullptr);
    return buttonStyle;
}

CuiIconViewer *CuiIconManager::createObjectIcon(ClientObject &obj, const char *dragType)
{
    CuiIconViewer *const viewer = createObjectIcon(static_cast<Object &>(obj), dragType);
    if (viewer)
        viewer->widget().SetName(std::string("IV_") + Unicode::wideToNarrow(obj.getLocalizedName()));
    return viewer;
}

CuiIconViewer *CuiIconManager::createObjectIcon(Object &obj, const char *dragType)
{
    CuiIconViewer *const viewer = CuiIconHost::get().createObjectListViewer();
    if (!viewer)
        return nullptr;

    UIPage *const root = rootPage();
    UIWidget &widget = viewer->widget();

    if (dragType)
        widget.SetPropertyNarrow(UIWidget::PropertyName::DragType, dragType);

    static const UILowerString s_textStyleBottom("TextStyleBottom");
    static const UILowerString s_textStyleTop("TextStyleTop");
    static const UILowerString s_lightAmbientColor("LightAmbientColor");
    widget.SetPropertyNarrow(s_textStyleBottom, s_fontPathSmall);
    widget.SetPropertyNarrow(s_textStyleTop, s_fontPathSmall);

    widget.SetParent(root);
    {
        UIBaseObject *const styleObject = root ? root->GetObjectFromPath(stylePath(isl_inv).c_str(), TUIButtonStyle) : nullptr;
        if (styleObject)
            static_cast<UIButtonStyle *>(styleObject)->ApplyToWidget(widget);
        widget.Link();
    }
    widget.SetParent(nullptr);

    if (CuiIconHost::get().hasSpriteAppearance(obj))
        widget.SetPropertyNarrow(s_lightAmbientColor, "#ffffff");

    widget.SetBackgroundColor(UIColor::white);
    widget.SetBackgroundTint(UIColor::white);

    viewer->setAlterObjects(false);
    viewer->addObject(obj);
    viewer->setCameraPitch(0.4f);
    viewer->setCameraLookAtCenter(true);
    viewer->setDragYawOk(false);
    viewer->setPaused(false);
    widget.SetDragable(false);
    widget.SetContextCapable(true, false);
    widget.SetContextCapable(true, true);
    viewer->setRotateSpeed(CuiIconHost::get().getRotateInventoryObjects() ? 1.0f : 0.0f);
    viewer->setCameraLodBias(2.0f);
    viewer->setCameraForceTarget(true);
    viewer->setAutoZoomOutOnly(true);
    viewer->setCameraTransformToObj(true);
    viewer->setCameraLodBiasOverride(false);
    viewer->setDrawName(true);

    if (dragType)
    {
        widget.SetDragable(true);
        UIBaseObject *const duplicate = widget.DuplicateObject();
        CuiIconViewer *const dragWidget = dynamic_cast<CuiIconViewer *>(duplicate);
        if (dragWidget)
        {
            UIWidget &dragWidgetBase = dragWidget->widget();
            dragWidgetBase.SetName("Dragger");
            dragWidgetBase.SetParent(root);
            dragWidgetBase.Link();
            dragWidgetBase.SetParent(nullptr);

            dragWidget->setAlterObjects(false);
            dragWidget->addObject(obj);
            dragWidgetBase.SetLocation(UIPoint::zero);
            dragWidgetBase.SetSize(UISize(64, 64));
            dragWidget->setPaused(false);
            dragWidget->setCameraForceTarget(true);
            dragWidget->setAutoZoomOutOnly(true);
            dragWidget->setCameraTransformToObj(true);

            viewer->setCustomDragWidget(dragWidget);
        }
    }
    return viewer;
}

void CuiIconManager::registerObjectIcon(CuiIconViewer &viewer, CuiIconManagerCallback *callback, bool minimalTooltip)
{
    Object *const object = viewer.getLastObject();
    if (!object)
    {
        getActiveViewMap().insert(std::make_pair(&viewer, ObjectInfo(callback, minimalTooltip)));
    }
    else
    {
        getActiveViewMap().insert(std::make_pair(&viewer, ObjectInfo(callback, *object, minimalTooltip)));
        ObjectAttributeManager::requestUpdate(object->getNetworkId());
    }
    viewer.widget().Attach(nullptr);
}

void CuiIconManager::unregisterObjectIcon(CuiIconViewer &viewer)
{
    ViewerMap &viewerMap = getActiveViewMap();
    for (ViewerMap::iterator it = viewerMap.find(&viewer); it != viewerMap.end(); it = viewerMap.find(&viewer))
    {
        viewer.widget().Detach(nullptr);
        viewerMap.erase(it);
    }
}

void CuiIconManager::unregisterIconsForPage(UIPage &page)
{
    const UIBaseObject::UIObjectList &children = page.GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject *const child = *it;
        if (!child || !child->IsA(TUIWidget))
            continue;
        CuiIconViewer *const viewer = dynamic_cast<CuiIconViewer *>(child);
        if (viewer)
            unregisterObjectIcon(*viewer);
    }
}

void CuiIconManager::updateColors()
{
    const UIPalette *const pal = UIPalette::GetDefaultPalette();
    if (!pal)
        return;

    pal->GetColor(s_palColorTextNormal, s_colorTextNormal);
    if (!pal->GetColor(s_palColorTextMagic, s_colorTextMagic))
        s_colorTextMagic = UIColor(0xff, 0xff, 0x00);
    if (!pal->GetColor(s_palColorTextInsured, s_colorTextInsured))
        s_colorTextInsured = UIColor(0x00, 0xff, 0xff);
    if (!pal->GetColor(s_palColorEquipped, s_colorEquipped))
        s_colorEquipped = UIColor::green;
    if (!pal->GetColor(s_palColorDisabled, s_colorDisabled))
        s_colorDisabled = UIColor::red;
}

void CuiIconManager::update(float)
{
    updateColors();

    const Object *const player = CuiIconHost::get().getPlayerCreature();   // Game::getPlayerCreature
    if (!player)
        return;

    Unicode::String header;
    Unicode::String desc;
    Unicode::String attribs;
    static Unicode::String s_tooltip;

    ViewerMap &viewMap = getActiveViewMap();
    for (ViewerMap::iterator viewIt = viewMap.begin(); viewIt != viewMap.end(); ++viewIt)
    {
        CuiIconViewer *const viewerPtr = viewIt->first;
        ObjectInfo &info = viewIt->second;
        CuiIconViewer &viewer = *viewerPtr;
        UIWidget &widget = viewer.widget();

        Object *const obj = viewer.getLastObject();
        if (!obj)
            continue;

        bool needsCursorUpdate = false;
        ClientObject *const clientObject = obj->asClientObject();
        TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;

        // ---- the count / content text in the top right corner and the insured marker
        if (clientObject)
        {
            if (static_cast<unsigned long>(clientObject->getObjectType()) == kResourceContainerObjectTag)
            {
                const ResourceContainerObject *const rc = static_cast<const ResourceContainerObject *>(clientObject);
                const int quantity = rc->getQuantity();
                if (quantity != info.lastContent1)
                {
                    header.clear();
                    formatQuantity(header, quantity);

                    int count = 0;
                    int sum = 0;
                    ObjectAttributeManager::AttributeVector attributeVector;
                    if (ObjectAttributeManager::getAttributes(rc->getResourceType(), attributeVector, false, false))
                    {
                        for (ObjectAttributeManager::AttributeVector::const_iterator i = attributeVector.begin(); i != attributeVector.end(); ++i)
                        {
                            const std::string &name = i->first;
                            const int value = std::atoi(Unicode::wideToNarrow(i->second).c_str());
                            if (ms_entangleResistance && name == "entangle_resistance")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_coldResist && name == "res_cold_resist")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_conductivity && name == "res_conductivity")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_decayResist && name == "res_decay_resist")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_flavor && name == "res_flavor")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_heatResist && name == "res_heat_resist")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_malleability && name == "res_malleability")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_potentialEnergy && name == "res_potentialEnergy")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_overallQuality && name == "res_quality")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_shockResistance && name == "res_shock_resistance")
                            {
                                ++count;
                                sum += value;
                            }
                            if (ms_toughness && name == "res_toughness")
                            {
                                ++count;
                                sum += value;
                            }
                        }
                        if (count)
                        {
                            Unicode::String amount;
                            UIUtils::FormatInteger(amount, sum / count);
                            header.push_back('\n');
                            header += Unicode::narrowToWide("\\#pcontrast1 ");
                            header += amount;
                        }
                    }
                    viewer.setText(CuiIconViewer::TOT_topRight, header, s_colorTextNormal);
                    info.lastContent1 = quantity;
                }
            }
            else
            {
                const int gameObjectType = clientObject->getGameObjectType();
                const bool stackable = gameObjectType == GameObjectTypes::GOT_misc_food || gameObjectType == GameObjectTypes::GOT_misc_drink ||
                                       gameObjectType == GameObjectTypes::GOT_misc_pharmaceutical || gameObjectType == GameObjectTypes::GOT_weapon_ranged_thrown ||
                                       gameObjectType == GameObjectTypes::GOT_weapon_heavy_mine || gameObjectType == GameObjectTypes::GOT_misc_factory_crate ||
                                       gameObjectType == GameObjectTypes::GOT_tool_crafting || (tangible && tangible->getCount() > 0);
                if (stackable)
                {
                    if (tangible)
                    {
                        const int quantity = tangible->getCount();
                        if (info.lastContent1 != quantity)
                        {
                            header.clear();
                            if (quantity != 0)
                                formatQuantity(header, quantity);
                            viewer.setText(CuiIconViewer::TOT_topRight, header, s_colorTextNormal);
                            info.lastContent1 = quantity;
                        }
                    }
                }
                else if (gameObjectType != GameObjectTypes::GOT_data_manufacturing_schematic)
                {
                    const VolumeContainer *const volumeContainer = static_cast<const VolumeContainer *>(clientObject->getVolumeContainerProperty());
                    if (volumeContainer)
                    {
                        const int quantity = volumeContainer->getCurrentVolume();
                        if (info.lastContent1 != quantity)
                        {
                            header.clear();
                            formatQuantity(header, quantity);
                            viewer.setText(CuiIconViewer::TOT_topRight, header, s_colorTextNormal);
                            info.lastContent1 = quantity;
                        }
                    }
                }
            }

            if (tangible)
            {
                const bool isInsured = (tangible->getCondition() & kConditionInsured) != 0;
                if (!isInsured)
                {
                    if (!info.initialized || info.lastInsured)
                    {
                        viewer.setText(CuiIconViewer::TOT_topLeft, Unicode::String(), s_colorTextInsured);
                        info.lastInsured = false;
                    }
                }
                else if (!info.initialized || !info.lastInsured)
                {
                    static const Unicode::String s_insuredString = Unicode::narrowToWide("(i)");
                    viewer.setText(CuiIconViewer::TOT_topLeft, s_insuredString, s_colorTextInsured);
                    info.lastInsured = true;
                }
            }
        }

        // ---- the background: the container changed, the damage changed, or the first update
        NetworkId containedById;
        const ContainedByProperty *const containedByProp = obj->getContainedByProperty();
        if (containedByProp)
            containedById = containedByProp->getContainedByNetworkId();

        if (!info.initialized || !(containedById == info.containedById) || (tangible && info.objectProperties.getDamageTaken() != tangible->getDamageTaken()))
        {
            info.containedById = containedById;
            needsCursorUpdate = true;

            bool modifyBgOpacity = true;
            widget.GetPropertyBoolean(CuiIconManager::Properties::ModifyBackgroundOpacity, modifyBgOpacity);

            bool normalBackground = true;
            if (tangible)
            {
                const Object *const parent = containedByObject(*tangible);
                if (player == parent)
                {
                    savePalBgTint(widget);
                    if (modifyBgOpacity)
                        widget.SetBackgroundOpacity(0.8f);
                    widget.SetBackgroundTint(s_colorEquipped);
                    normalBackground = false;
                }
                else if (tangible->getDamageTaken() >= tangible->getMaxHitPoints() && canBeDisabled(*tangible))
                {
                    savePalBgTint(widget);
                    if (modifyBgOpacity)
                        widget.SetBackgroundOpacity(0.8f);
                    widget.SetBackgroundTint(s_colorDisabled);
                    normalBackground = false;
                }
            }

            if (normalBackground)
            {
                if (modifyBgOpacity)
                    widget.SetBackgroundOpacity(0.0f);

                UIString palBgTint;
                if (widget.GetProperty(s_propSavePalBgTint, palBgTint))
                {
                    widget.SetProperty(s_propPalBgTint, palBgTint);
                    widget.RemoveProperty(s_propSavePalBgTint);
                }
                else if (!widget.HasProperty(s_propPalBgTint))
                    widget.SetBackgroundTint(UIColor::white);
            }
        }

        // ---- waypoints show their active state as an overlay; a mission shows the state of its waypoint
        const unsigned long objectType = static_cast<unsigned long>(obj->getObjectType());
        if (objectType == kWaypointObjectTag)
        {
            const bool active = static_cast<const ClientWaypointObject *>(obj)->isWaypointActive();
            applyWaypointOverlay(viewer, info, active);
            needsCursorUpdate = true;
        }

        if (objectType == kMissionObjectTag)
        {
            const Container *const container = static_cast<const Container *>(obj->getContainerProperty());   // ContainerInterface::getContainer
            if (!container)
                return;   // the original leaves the whole update here

            for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
            {
                Object *const contained = (*i).getObject();
                ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(contained);
                if (waypoint)
                {
                    applyWaypointOverlay(viewer, info, waypoint->isWaypointActive());
                    break;
                }
            }
            needsCursorUpdate = true;
        }

        // ---- the tooltip
        s_tooltip.clear();
        const NetworkId &objId = obj->getNetworkId();
        bool tooltipOk = false;
        if (!(objId == NetworkId::cms_invalid))
        {
            if (clientObject && info.objectProperties.updateAndCompareFromObject(*clientObject))
            {
                info.lastAttribUpdate = 0;
                ObjectAttributeManager::requestUpdate(objId);
            }
            tooltipOk = CuiIconHost::get().formatDescriptionIfNewer(objId, header, desc, attribs, info.minimalTooltip, info.lastAttribUpdate);
        }
        else if (!obj->isInWorld() && objectType != kWaypointObjectTag && clientObject)
        {
            tooltipOk = CuiIconHost::get().formatDraftSchematicDescriptionIfNewer(*clientObject, header, desc, attribs, info.minimalTooltip, info.lastAttribUpdate);
        }

        if (tooltipOk)
        {
            s_tooltip.append(header);
            s_tooltip.push_back('\n');
            s_tooltip.append(attribs);

            if (info.callback && clientObject)
                info.callback->overrideTooltip(*clientObject, s_tooltip);

            widget.SetLocalTooltip(s_tooltip);
        }

        // ---- the cursor
        if (needsCursorUpdate && clientObject)
        {
            UICursor *cursor = CuiIconHost::get().findDefaultCursor(*clientObject);
            if (info.callback)
                info.callback->overrideCursor(*clientObject, cursor);
            viewer.setMouseCursor(cursor);
        }

        info.initialized = true;
    }
}

const std::string &CuiIconManager::getFontPathLarge() { return s_fontPathLarge; }
const std::string &CuiIconManager::getFontPathSmall() { return s_fontPathSmall; }
const UIColor &CuiIconManager::getTextColorMagic() { return s_colorTextMagic; }
const UIColor &CuiIconManager::getTextColorNormal() { return s_colorTextNormal; }

void CuiIconManager::setEntangleResistance(bool enabled) { ms_entangleResistance = enabled; }
bool CuiIconManager::getEntangleResistance() { return ms_entangleResistance; }
void CuiIconManager::setColdResist(bool enabled) { ms_coldResist = enabled; }
bool CuiIconManager::getColdResist() { return ms_coldResist; }
void CuiIconManager::setConductivity(bool enabled) { ms_conductivity = enabled; }
bool CuiIconManager::getConductivity() { return ms_conductivity; }
void CuiIconManager::setDecayResist(bool enabled) { ms_decayResist = enabled; }
bool CuiIconManager::getDecayResist() { return ms_decayResist; }
void CuiIconManager::setFlavor(bool enabled) { ms_flavor = enabled; }
bool CuiIconManager::getFlavor() { return ms_flavor; }
void CuiIconManager::setHeatResist(bool enabled) { ms_heatResist = enabled; }
bool CuiIconManager::getHeatResist() { return ms_heatResist; }
void CuiIconManager::setMalleability(bool enabled) { ms_malleability = enabled; }
bool CuiIconManager::getMalleability() { return ms_malleability; }
void CuiIconManager::setPotentialEnergy(bool enabled) { ms_potentialEnergy = enabled; }
bool CuiIconManager::getPotentialEnergy() { return ms_potentialEnergy; }
void CuiIconManager::setOverallQuality(bool enabled) { ms_overallQuality = enabled; }
bool CuiIconManager::getOverallQuality() { return ms_overallQuality; }
void CuiIconManager::setShockResistance(bool enabled) { ms_shockResistance = enabled; }
bool CuiIconManager::getShockResistance() { return ms_shockResistance; }
void CuiIconManager::setToughness(bool enabled) { ms_toughness = enabled; }
bool CuiIconManager::getToughness() { return ms_toughness; }

void CuiIconManager::setActiveStyleMap(int index) { s_activeStyleMap = index; }
int CuiIconManager::getActiveStyleMapIndex() { return s_activeStyleMap; }

const std::string &CuiIconManager::getStylePath(StyleList list) { return stylePath(list); }
size_t CuiIconManager::getRegisteredIconCount() { return getActiveViewMap().size(); }
size_t CuiIconManager::getImageStyleCacheSize() { return getImageStyleCache().size(); }
size_t CuiIconManager::getButtonStyleCacheSize() { return getButtonStyleCache().size(); }

void CuiIconManager::resetForTest()
{
    s_stylePathMap.clear();
    s_imageStyleCache.clear();
    s_buttonStyleCache.clear();
    s_fallback.clear();
    s_fallbackButton.clear();
    s_viewerMapMap.clear();
    s_installed = false;
    s_activeStyleMap = 0;
    ms_entangleResistance = ms_coldResist = ms_conductivity = ms_decayResist = ms_flavor = ms_heatResist = ms_malleability = false;
    ms_potentialEnergy = ms_overallQuality = ms_shockResistance = ms_toughness = false;
    s_colorTextNormal = UIColor();
    s_colorTextMagic = UIColor();
    s_colorTextInsured = UIColor();
    s_colorEquipped = UIColor();
    s_colorDisabled = UIColor();
}
