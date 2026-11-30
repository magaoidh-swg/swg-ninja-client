// SwgCuiAttributeModifiers.h -- the buff window: one icon per active modifier (CuiModifierManager) in a volume page, each with a tooltip that shows the modifier's
// name, description and the remaining time.  The window opens itself the first time a modifier is added (and remembers that it did), and follows the
// "showModifiersWindow" preference.
//
// Original layout (0xa4 bytes): CuiMediator 0x84 | +0x84 UIVolumePage "VolumePage" | +0x88 MessageDispatch::Callback * | +0x8c std::set<ModId> (the modifiers that have
// an icon) | +0x90 a second (unused) tree | +0x94 byte | +0x98 UIImage "sampleicon" | +0x9c bool everBeenOpened | +0xa0 ShowModifiersWindowCallbackReceiver *.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIATTRIBUTEMODIFIERS_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIATTRIBUTEMODIFIERS_H

#include "CuiMediator.h"
#include "CuiModifierManager.h"
#include "Unicode.h"

#include <set>

class UIImage;
class UIVolumePage;
namespace MessageDispatch { class Callback; }

class SwgCuiAttributeModifiers : public CuiMediator
{
public:
    explicit SwgCuiAttributeModifiers(UIPage &page);

    virtual bool close();                                                         // clears the preference, then CuiMediator::close
    virtual void update(float deltaTimeSecs);                                     // refreshes the tooltip of every icon
    virtual void saveSettings() const;
    virtual void loadSettings();

    void onModifierAdded(const CuiModifierManager::ModId &modId);
    void onModifierRemoved(const CuiModifierManager::ModId &modId);
    void onAllModifiersRemoved(bool);
    void onShowModifiersWindowChanged();

    void addIcon(CuiModifierManager::ModId modId);
    void removeIcon(CuiModifierManager::ModId modId);
    void updateTooltip(UIImage &icon);

    // "<d> days, <h> hours, <m> min, <s> sec" from a second count; a unit is written when its value is not zero and the separator ", " only when the NEXT
    // unit is not zero (so "2 days" + "5 min" has no separator when the hours are zero: the original's behaviour)
    static void formatDuration(Unicode::String &out, int seconds);

    UIVolumePage *getVolumePage() const { return m_volumePage; }
    UIImage *getSampleIcon() const { return m_sampleIcon; }
    bool hasEverBeenOpened() const { return m_everBeenOpened; }
    bool hasIcon(CuiModifierManager::ModId modId) const { return m_iconModifiers.find(modId) != m_iconModifiers.end(); }
    size_t getIconCount() const { return m_iconModifiers.size(); }

protected:
    virtual ~SwgCuiAttributeModifiers();

private:
    SwgCuiAttributeModifiers();
    SwgCuiAttributeModifiers(const SwgCuiAttributeModifiers &);
    SwgCuiAttributeModifiers &operator=(const SwgCuiAttributeModifiers &);

    class ShowModifiersWindowCallbackReceiver;

    UIVolumePage *m_volumePage;                          // +0x84  "VolumePage"
    MessageDispatch::Callback *m_callback;               // +0x88
    std::set<CuiModifierManager::ModId> m_iconModifiers;     // +0x8c
    UIImage *m_sampleIcon;                               // +0x98  "sampleicon"
    bool m_everBeenOpened;                               // +0x9c  setting "everBeenOpened"
    ShowModifiersWindowCallbackReceiver *m_preferencesReceiver;   // +0xa0
};

#endif
