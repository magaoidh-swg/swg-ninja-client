// Species.h -- clientGame Species: the creature species id -> StringId("species", <lower case name>) table and the localized species names.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_SPECIES_H
#define SWG_CLIENT_GAME_RESIDUAL_SPECIES_H

#include "StringId.h"
#include "Unicode.h"

#include <string>

class Species
{
public:
    static const StringId &getStringId(int species);
    static const Unicode::String &getLocalizedName(int species);

    // reconstruction-only
    static bool isInstalled();
    static int  getNumberOfSpecies();                                    // size of the id -> name map (227)
    static bool getName(int species, std::string &name);                 // the id -> lower cased name map filled
    static void resetForTest();                                          // empties the maps (the process state of the image at startup)

private:
    static void install();
};

#endif
