// CuiIconManager.h -- which icon (image style) and which button style a command, macro or object gets, and the object icon widgets of the inventory screens.
//
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIICONMANAGER_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIICONMANAGER_H

#include "UILowerString.h"
#include "UITypes.h"

#include <string>

class ClientObject;
class CuiDragInfo;
class CuiIconManagerCallback;
class CuiIconViewer;
class Object;
class UIButtonStyle;
class UIImageStyle;
class UIPage;

class CuiIconManager
{
public:
    struct Properties
    {
        static const UILowerString ModifyBackgroundOpacity;   // "ModifyBackgroundOpacity"
    };

    // the lists of the style path table of a scene (the order of the install code)
    enum StyleList
    {
        isl_mood,
        isl_social,
        isl_ui,
        isl_commands,
        isl_state,
        isl_posture,
        isl_music,
        isl_faction,
        isl_jedi,
        isl_def,
        isl_fallback,
        isl_fallback_btn,
        isl_combat1,
        isl_combat2,
        isl_combat3,
        isl_social_btn,
        isl_ui_btn,
        isl_object,
        isl_inv,
        isl_astromech,
        isl_count
    };

    static void install();
    static void remove();
    static bool isInstalled();

    static std::string findIconPath(const CuiDragInfo &info);
    static UIImageStyle *findIconImageStyle(const CuiDragInfo &info);
    static UIImageStyle *findIcon(const std::string &styleName);

    static const std::string &getSocialCommand();                              // "CMD_clientSocial"
    static const std::string &getMoodCommand();                                // "CMD_clientMood"
    static UIImageStyle *getFallback();

    static std::string findButtonPath(const CuiDragInfo &info);
    static UIButtonStyle *findButtonStyle(const CuiDragInfo &info);
    static UIButtonStyle *getFallbackButton();

    static CuiIconViewer *createObjectIcon(ClientObject &obj, const char *dragType);
    static CuiIconViewer *createObjectIcon(Object &obj, const char *dragType);
    static void registerObjectIcon(CuiIconViewer &viewer, CuiIconManagerCallback *callback, bool minimalTooltip = true);
    static void unregisterObjectIcon(CuiIconViewer &viewer);
    static void unregisterIconsForPage(UIPage &page);

    static void update(float deltaTimeSecs);

    static const std::string &getFontPathLarge();                              // "default_16"
    static const std::string &getFontPathSmall();                              // "default_12"
    static const UIColor &getTextColorMagic();
    static const UIColor &getTextColorNormal();

    static void setEntangleResistance(bool enabled);
    static bool getEntangleResistance();
    static void setColdResist(bool enabled);
    static bool getColdResist();
    static void setConductivity(bool enabled);
    static bool getConductivity();
    static void setDecayResist(bool enabled);
    static bool getDecayResist();
    static void setFlavor(bool enabled);
    static bool getFlavor();
    static void setHeatResist(bool enabled);
    static bool getHeatResist();
    static void setMalleability(bool enabled);
    static bool getMalleability();
    static void setPotentialEnergy(bool enabled);
    static bool getPotentialEnergy();
    static void setOverallQuality(bool enabled);
    static bool getOverallQuality();
    static void setShockResistance(bool enabled);
    static bool getShockResistance();
    static void setToughness(bool enabled);
    static bool getToughness();

    static void setActiveStyleMap(int index);
    static int getActiveStyleMapIndex();

    // ---- test support (not in the original)
    static const std::string &getStylePath(StyleList list);                    // the style path of the active scene
    static size_t getRegisteredIconCount();                                    // entries of the viewer map of the active scene
    static size_t getImageStyleCacheSize();                                    // entries of the icon cache of the active scene
    static size_t getButtonStyleCacheSize();
    static void updateColors();
    static void resetForTest();

private:
    CuiIconManager();
};

#endif
