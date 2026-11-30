// CuiCreatureAttributeTable.h -- the attribute table of the character sheet ("pageAttributes"): one row per attribute (health, strength, constitution, action,
// quickness, stamina, mind, focus, willpower) with the value (and " / " the maximum less the wounds when the flag is on), a bar widget (maxvalue /
// currentmaxvalue / value children sized against 1300), the wounds, the modifier and the encumbrance.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_CUICREATUREATTRIBUTETABLE_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_CUICREATUREATTRIBUTETABLE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UITable;
class UIText;

class CuiCreatureAttributeTable : public CuiMediator, public UIEventCallback
{
public:
    enum { AttributeCount = 9 };
    struct Values
    {
        int value[AttributeCount];
        int maximum[AttributeCount];
        int wounds[AttributeCount];
        int unmodifiedMaximum[AttributeCount];
        int encumbrance[AttributeCount];       // the bonus vector, indexed by pool (only [0] .. [2] are read)
    };

    explicit CuiCreatureAttributeTable(UIPage &page);

    void setShowMaximum(bool b) { m_showMaximum = b; }
    void update(const Values &values);

protected:
    virtual ~CuiCreatureAttributeTable() {}

private:
    CuiCreatureAttributeTable();
    CuiCreatureAttributeTable(const CuiCreatureAttributeTable &);
    CuiCreatureAttributeTable &operator=(const CuiCreatureAttributeTable &);

    UITable *m_table;                                                 // +0x88
    UIText *m_text;                                                   // +0x8c
    int m_selectedRow;                                                // +0x90
    bool m_showMaximum;                                               // +0x94
};

#endif
