// CombatSpecialMoveVisualData.h -- the table combat/special_move_visuals.iff (form CSMV / 0000): special-move id -> visual appearance name and lifetime.
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_COMBATSPECIALMOVEVISUALDATA_H
#define SWG_CLIENT_GAME_COMBATVISUALS_COMBATSPECIALMOVEVISUALDATA_H

#include <cstdint>

class CrcString;
class Iff;
class TreeFile;

class CombatSpecialMoveVisualData
{
public:
    // The file system the table is read from (the original opens through the global TreeFile).
    static void setFileSystem(const TreeFile *fileSystem);

    static void install(const char *fileName);
    static void remove();
    static bool isInstalled();
    // true when the move id is in the table; name / value are set only then.
    static bool lookup(int moveId, const CrcString *&name, float &value);
    static int  getCount();
    static int  getIdAt(int index);                                // test access: id of the index-th entry in table order
    static const CrcString *getNameAt(int index);
    static uint32_t getValueBitsAt(int index);                     // the float value as stored (4 raw bytes)

private:
    static void load_0000(Iff &iff);
};

#endif
