// CuiIconManagerObjectProperties.h -- the object values an object icon shows; CuiIconManager::update re-requests the tooltip attributes when they change.
//
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIICONMANAGEROBJECTPROPERTIES_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIICONMANAGEROBJECTPROPERTIES_H
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ClientObject;

class CuiIconManagerObjectProperties
{
public:
    CuiIconManagerObjectProperties();
    explicit CuiIconManagerObjectProperties(const ClientObject &obj);

    void updateFromObject(const ClientObject &obj);
    bool updateAndCompareFromObject(const ClientObject &obj);

    bool operator==(const CuiIconManagerObjectProperties &rhs) const;

    int getDamageTaken() const { return m_damageTaken; }
    int getMaxHitpoints() const { return m_maxHitpoints; }
    int getCondition() const { return m_condition; }
    int getCount() const { return m_count; }
    int getContent() const { return m_content; }
    int getContentMax() const { return m_contentMax; }

private:
    int m_damageTaken;
    int m_maxHitpoints;
    int m_condition;
    int m_count;
    int m_content;
    int m_contentMax;
};

SWG_PORTABLE_LAYOUT(sizeof(int) * 6 == 0x18, "CuiIconManagerObjectProperties is six ints (0x18 bytes in the original)");

#endif
