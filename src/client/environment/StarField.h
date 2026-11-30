// StarField.h -- the data half of StarAppearance: the deterministic star positions / colours of a planet's night sky.
//
#ifndef SWG_CLIENT_ENVIRONMENT_STARFIELD_H
#define SWG_CLIENT_ENVIRONMENT_STARFIELD_H

#include "Colors.h"
#include "Sphere.h"

#include <cstdint>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class RandomGenerator;

struct StarVertex
{
    float x;
    float y;
    float z;
    uint32_t color;         // PackedArgb
};

SWG_PORTABLE_LAYOUT(sizeof(StarVertex) == 0x10, "star vertex is 16 bytes (the bin vectors are indexed with >> 4)");

class StarField
{
public:
    static const int cms_numberOfBins = 64;

    static void getRandomUnitVector(float result[3], RandomGenerator &generator);
    static std::vector<PackedArgb> loadStarColors(const char *fileName);
    // the bin index of a position (the 3x4 comparison chain)
    static int getBinIndex(float x, float y, float z);

    // generates the stars; `colors` must not be empty
    StarField(const std::vector<PackedArgb> &colors, int numberOfStars);
    // loadStarColors(fileName) + the above
    StarField(const char *colorRampFileName, int numberOfStars);

    const std::vector<StarVertex> &getBin(int index) const { return m_bins[index]; }
    // the bounding sphere of a non-empty bin
    Sphere getBinSphere(int index) const;
    int getNumberOfStars() const { return m_numberOfStars; }

private:
    void generate(const std::vector<PackedArgb> &colors, int numberOfStars);

    std::vector<StarVertex> m_bins[cms_numberOfBins];
    int m_numberOfStars;
};

#endif
