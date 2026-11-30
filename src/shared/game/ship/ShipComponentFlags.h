// ShipComponentFlags.h -- component flag bits kept in ShipComponentData::m_flags and in the ShipObject component flag map.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCOMPONENTFLAGS_H
#define SWG_SHARED_GAME_SHIP_SHIPCOMPONENTFLAGS_H

namespace ShipComponentFlags
{
    enum Flags
    {
        F_disabled = 0x0001,
        F_lowPower = 0x0002,
        F_active = 0x0004,
        F_demolished = 0x0008,
        F_reverse_engineered = 0x0010,
        F_shieldsFront = 0x0020,
        F_shieldsBack = 0x0040,
        F_disabledNeedsPower = 0x0080
    };
}

#endif
