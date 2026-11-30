// CuiSettings.h -- the per-character window settings file: sizes, locations, strings, binary blobs and integers the CUI screens remember per owner (window class name),
// stored as profiles/<station>/<cluster>/<character id>.uis (IFF FORM UIST > FORM 0003 > RESO + one FORM OWNE per owner).
//
//
// lookups search all four in order.
// Differences from the original: the maps are std::map (the original's tree order is the same sorted order, so the written file is identical); the file is read with the C
// stream functions (the original uses a StdioFile) and validated with IffRead::isStructureValid (the original's).
#ifndef SWG_CLIENT_CUIGAME_SETTINGS_CUISETTINGS_H
#define SWG_CLIENT_CUIGAME_SETTINGS_CUISETTINGS_H

#include "UITypes.h"
#include "Unicode.h"

#include <string>

class Iff;
class IffWriter;

class CuiSettings
{
public:
    static void install();                    // registers the debug flag "ClientUserInterface/settings"; setDirty(false)
    static void remove();                     // clear
    static void clear();                      // every owner of the four maps, the file name, dirty = false
    static void load();
    static void save();
    static void update(float deltaTimeSecs);
    static void setDirty(bool dirty);
    static bool isDirty();                    // no accessor in the original

    static void saveSize(const std::string &owner, const UISize &size);                                       // does not set dirty
    static void saveLocation(const std::string &owner, const UIPoint &location);
    static void saveString(const std::string &owner, const std::string &key, const Unicode::String &value);   // an empty value erases the key
    static void saveData(const std::string &owner, const std::string &key, const std::string &value);         // an empty value erases the key; does not set dirty
    static void saveInteger(const std::string &owner, const std::string &key, int value);
    static void saveBoolean(const std::string &owner, const std::string &key, bool value);

    static bool loadSize(const std::string &owner, UISize &size);
    static bool loadLocation(const std::string &owner, UIPoint &location);
    static bool loadString(const std::string &owner, const std::string &key, Unicode::String &value);
    static bool loadData(const std::string &owner, const std::string &key, std::string &value);
    static bool loadInteger(const std::string &owner, const std::string &key, int &value);
    static bool loadBoolean(const std::string &owner, const std::string &key, bool &value);

    static void clearDataForOwner(const std::string &owner);
    static void resetForPlayer();                              // when there is a file name, the next save truncates the file
    static bool isResettingForPlayer();                        // no accessor in the original
    static void setPrefixString(const std::string &prefixString);
    static bool isNewPlayer();

    // ---- the pieces of load / save that do not touch the file system (the differential test drives them with a byte image) -----------------------------------------------
    // profiles/<station>/<cluster>/<character id>.uis from the player path; false without one
    static bool createFilename(std::string &filename);
    // after `FORM 0003` is the current block of an open FORM UIST: the resolution check and every OWNE form into the first map
    static void loadVersion0003(Iff &iff);
    // FORM UIST > FORM 0003 > RESO (width, height) + every owner of the first map
    static void saveVersion0003(IffWriter &iff);
    static const std::string &getCurrentFilename();
};

#endif
