// SlotRule.h -- boolean rules over the slots of a SlottedContainer (used to decide whether a worn item turns a customization variable on).
//
#ifndef SWG_CLIENT_GAME_CUSTOMIZATION_SLOTRULE_H
#define SWG_CLIENT_GAME_CUSTOMIZATION_SLOTRULE_H

class Iff;
class SlotId;

// what SlotRule::test needs from a SlottedContainer
class SlotRuleContainer
{
public:
    virtual ~SlotRuleContainer() {}
    virtual bool hasSlot(SlotId const &slotId) const = 0;
    virtual bool isSlotEmpty(SlotId const &slotId, int &errorCode) const = 0;   // errorCode: 0 success, 4 / 5 for a missing slot / object
};

class SlotRule
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static SlotRule *create(Iff &iff);

    virtual ~SlotRule();
    virtual bool test(SlotRuleContainer const &container) const = 0;           // slot 1

protected:
    SlotRule();
private:
    SlotRule(SlotRule const &);
    SlotRule &operator=(SlotRule const &);
};

#endif
