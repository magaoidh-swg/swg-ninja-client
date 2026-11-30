// Original Pre-CU SpeciesRestrictions.
#ifndef SWG_SPECIES_RESTRICTIONS_H
#define SWG_SPECIES_RESTRICTIONS_H
#include <cstdint>
class SpeciesRestrictions
{
public:
    static bool canCreateCharacter(uint32_t gameFeatureBits, uint32_t serverTemplateCrc);
    static void clear(); // reconstruction lifecycle/test support
};
#endif
