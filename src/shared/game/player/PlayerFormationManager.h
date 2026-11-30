// PlayerFormationManager.h -- ship formations: slot offsets of a 20 member group formation per formation name
// (datatables/space/formation/filelist.iff lists FILENAME rows; each datatable/space/formation/<name>.iff has exactly 20 rows X,Y,Z,X2D,Z2D).
//
#ifndef SWG_SHARED_GAME_PLAYER_PLAYERFORMATIONMANAGER_H
#define SWG_SHARED_GAME_PLAYER_PLAYERFORMATIONMANAGER_H

#include "Vector.h"
#include "Vector2d.h"

#include <cstdint>
#include <string>
#include <vector>

class PlayerFormationManager
{
public:
    typedef std::vector<std::string> FormationNameList;

    struct FormationLocation
    {
        Vector m_3d;                                         // +0x00
        Vector2d m_2d;                                       // +0x0c
        bool operator==(const FormationLocation &rhs) const;
        bool operator!=(const FormationLocation &rhs) const;
    };

    static void install();
    static void remove();                                    // clear
    static void loadTables();
    static void getFormationNames(FormationNameList &formationNames);
    static bool isValidFormationName(const std::string &formationName);
    static int getMaximumFormationGroupMembers();
    static bool getPositionOffset(uint32_t formationCrc, int index, Vector &offset);
    static bool getPositionOffset(uint32_t formationCrc, int index, Vector2d &offset);

private:
    PlayerFormationManager();
    static void clear();
    static void loadFormationFile(const std::string &formationFileName);
    static bool getPositionOffsetFormationLocation(uint32_t formationCrc, int index, FormationLocation &formationLocation);
};

#endif
