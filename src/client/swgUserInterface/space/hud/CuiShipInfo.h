// CuiShipInfo.h -- the two space debug windows "WS_ShipSelfInfo" (/pda.ShipSelfInfo) and "WS_ShipTargetInfo" (/pda.ShipTargetInfo): a column of text lines built from the
// page's "textSample" inside its "comp" composite: the title, chassis hit points, front / back armour and -- for a ship the player pilots -- front / back shields, the
// capacitor, one line per ammunition consuming weapon, one refire bar per weapon and the missile acquisition / threat line.  CuiShipTargetInfo adds the targeted
// component.  SwgCuiHudWindowManagerSpace opens both when CuiPreferences::getUseSpaceDebugWindows is set.
//
// CuiShipInfo layout (0xb8 bytes): CuiMediator 0x84 | +84 UIComposite *"comp" | +88 HP | +8c armour front | +90 armour back | +94 shield front | +98 shield back | +9c title |
//   +a0 capacitor | +a4 ammunition | +a8 refire | +ac acquire (the UIText clones of "textSample") | +b0 int refire line count (-1) | +b4 int ammunition line count (-1).
//   CuiShipTargetInfo (0xbc): +b8 the targeted component line.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_CUISHIPINFO_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_CUISHIPINFO_H

#include "CuiMediator.h"
#include "SpaceHudHost.h"

#include <string>

class UIComposite;
class UIPage;
class UIText;

class CuiShipInfo : public CuiMediator
{
public:
    enum Line
    {
        L_hp, L_armorFront, L_armorBack, L_shieldFront, L_shieldBack, L_title, L_capacitor, L_ammo, L_refire, L_acquire, L_count
    };

    virtual void update(float deltaTimeSecs) = 0;                               // slot 4 (pure in the base)

    // the lines of `ship` (null hides the composite)
    void updateShip(SpaceHud::ObjectHandle ship);
    void setTitle(const char *title, const char *name);                          // "%s: %s", or only the title for a null name
    void setVisible(bool visible);

    // the texts of the formatters (the buffer through _snprintf, size 0x400), public for the tests
    static std::string formatPair(const char *format, float current, float maximum);       // "%7.2f / %7.2f" of the two floats as doubles
    static std::string formatAmmo(int weaponIndex, int current, int maximum);               // "AMMO [%2d]:  %3d / %3d"
    // the refire bar: `remaining` clamped at 0, the fraction remaining / total clamped to [0, 1] times 10 (__ftol) is the position of the '*'
    static std::string formatRefire(float remaining, float total);
    static std::string formatAcquire(bool acquiring, double secondsUntilAcquisition, int threats);

    UIComposite *getComposite() const { return m_composite; }
    UIText *getLine(Line line) const { return m_lines[line]; }
    int getRefireCount() const { return m_refireCount; }
    int getAmmoCount() const { return m_ammoCount; }

protected:
    CuiShipInfo(const char *mediatorName, UIPage &page);
    virtual ~CuiShipInfo();
    virtual void performActivate();
    virtual void performDeactivate();

    UIText *cloneSampleLine();                                                   // vtable +0x6c of "textSample", pre-localized, shown
    void addLine(UIText *line);                                                  // the composite's vtable +0x40 (AddChild)
    UIText *getSample() const { return m_sample; }

private:
    CuiShipInfo(const CuiShipInfo &);
    CuiShipInfo &operator=(const CuiShipInfo &);

    void setLine(Line line, const std::string &text);                            // UIText::SetLocalText
    bool updateAmmo(SpaceHud::ObjectHandle ship);                                // true: the number of lines changed
    bool updateRefire(SpaceHud::ObjectHandle ship);
    void updateAcquire(SpaceHud::ObjectHandle ship);

    UIComposite *m_composite;                                                    // +84
    UIText *m_lines[L_count];                                                    // +88 .. +ac
    UIText *m_sample;                                                            // the "textSample" (hidden once the clones are made)
    int m_refireCount;                                                           // +b0
    int m_ammoCount;                                                             // +b4
};

class CuiShipSelfInfo : public CuiShipInfo
{
public:
    explicit CuiShipSelfInfo(UIPage &page);
    virtual void update(float deltaTimeSecs);

protected:
    virtual ~CuiShipSelfInfo() {}
};

class CuiShipTargetInfo : public CuiShipInfo
{
public:
    explicit CuiShipTargetInfo(UIPage &page);
    virtual void update(float deltaTimeSecs);

    UIText *getComponentLine() const { return m_component; }

protected:
    virtual ~CuiShipTargetInfo();

private:
    UIText *m_component;                                                         // +b8
};

#endif
