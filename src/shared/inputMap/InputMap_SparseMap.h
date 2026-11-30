// InputMap_SparseMap.h -- one shift state's bindings, stored sparsely (id -> command) and expanded into InputMap::Map on activation.
#ifndef SWG_SHARED_INPUTMAP_INPUTMAP_SPARSEMAP_H
#define SWG_SHARED_INPUTMAP_INPUTMAP_SPARSEMAP_H

#include "InputMap.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct InputMap::SparseMap
{
    struct Entry
    {
        int            id;
        const Command *cmd;
    };
    typedef Entry Button;
    typedef Entry Axis;
    typedef Entry Slider;
    typedef Entry PovHat;

    struct Joystick
    {
        uint32  numberOfJoystickButtons;
        Button *joystickButton;
        uint32  numberOfJoystickAxis;
        Axis   *joystickAxis;
        uint32  numberOfJoystickSliders;
        Slider *joystickSlider;
        uint32  numberOfJoystickPovHats;
        PovHat *joystickPovHat;

        Joystick();
        ~Joystick();
    };

    SparseMap *next;
    uint32     shiftState;
    bool       absorbDefaultShiftMaps;
    uint32     numberOfKeys;
    Button    *key;
    uint32     numberOfMouseButtons;
    Button    *mouseButton;
    Joystick   joystick[MAX_JOYSTICKS];

    SparseMap();
    ~SparseMap();

    void load_0006(const InputMap &imap, Iff &iff);
    void write_0006(class IffWriter &iff) const;
    bool addBinding(const BindInfo &binfo, const Command *cmd);
    void removeBindings(const Command *cmd);
    const Command *getCommandByBinding(const BindInfo &binfo) const;
    void getCommandBindings(std::vector<BindInfo> &biv, const Command *cmd) const;
    // deep copy of everything except `next` (used by InputMap::getRebindingMap / applyRebindingMapChanges)
    void copyFrom(const SparseMap &rhs);

private:
    SparseMap(const SparseMap &);
    SparseMap &operator=(const SparseMap &);
};

SWG_ORIGINAL_LAYOUT(sizeof(InputMap::SparseMap) == 0x3c, "SparseMap is 0x3c bytes");

#endif
