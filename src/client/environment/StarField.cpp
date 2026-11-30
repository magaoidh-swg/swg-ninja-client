// StarField.cpp -- see StarField.h.
#include "StarField.h"

#include "AudioMath.h"
#include "AxialBox.h"
#include "EnvironmentRampImage.h"
#include "MathCommon.h"
#include "RandomGenerator.h"

#include <cmath>

namespace
{
    const float ms_pow2minus30 = 9.313225746154785e-10f;
    const float ms_pow2minus31 = 4.656612873077393e-10f;
    const float ms_ten = 10.0f;

    // the comparison chain: -5.0 <= v ? (0.0 <= v ? (5.0 <= v ? 3 : 2) : 1) : 0
    int axisIndex(float v)
    {
        if (-5.0f <= v)
        {
            if (0.0f <= v)
            {
                if (5.0f <= v)
                    return 3;
                return 2;
            }
            return 1;
        }
        return 0;
    }
}

void StarField::getRandomUnitVector(float result[3], RandomGenerator &generator)
{
    const int32_t r1 = generator.random();
    const float z = static_cast<float>(r1) * ms_pow2minus30 - 1.0f;
    const int32_t r2 = generator.random();
    const float angle = AudioMath::mulFloatByInt(SharedMath::PI_TIMES_2, r2) * ms_pow2minus31;
    const float s = std::sqrt(1.0f - z * z);
    // fcos / fsin evaluate at extended precision, the product with s is rounded once
    result[0] = static_cast<float>(std::cos(static_cast<double>(angle)) * static_cast<double>(s));
    result[1] = static_cast<float>(std::sin(static_cast<double>(angle)) * static_cast<double>(s));
    result[2] = z;
}

std::vector<PackedArgb> StarField::loadStarColors(const char *fileName)
{
    std::vector<PackedArgb> colors;
    if (fileName)
    {
        const std::unique_ptr<EnvironmentRampImage> image = EnvironmentRampImage::load(fileName);
        if (image && image->isValidStarRamp())
        {
            for (int x = 0; x < image->getWidth(); ++x)
                colors.push_back(image->getPixel(x, 0));
            return colors;
        }
    }
    colors.push_back(PackedArgb::solidGray);
    return colors;
}

int StarField::getBinIndex(float x, float y, float z)
{
    return axisIndex(z) + (axisIndex(y) + axisIndex(x) * 4) * 4;
}

StarField::StarField(const std::vector<PackedArgb> &colors, int numberOfStars) :
    m_numberOfStars(numberOfStars)
{
    generate(colors, numberOfStars);
}

StarField::StarField(const char *colorRampFileName, int numberOfStars) :
    m_numberOfStars(numberOfStars)
{
    generate(loadStarColors(colorRampFileName), numberOfStars);
}

void StarField::generate(const std::vector<PackedArgb> &colors, int numberOfStars)
{
    RandomGenerator generator(static_cast<uint32_t>(numberOfStars));       // idnum = -numberOfStars, table cleared
    const int count = static_cast<int>(colors.size());
    for (int i = 0; i < numberOfStars; ++i)
    {
        VectorArgb color(colors[static_cast<size_t>(i % count)]);
        const int32_t r = generator.random();
        color.a = AudioMath::mulFloatByInt(color.a, r) * ms_pow2minus31;
        const PackedArgb packed(color);

        float unit[3];
        getRandomUnitVector(unit, generator);
        StarVertex vertex;
        vertex.x = unit[0] * ms_ten;
        vertex.y = unit[1] * ms_ten;
        vertex.z = unit[2] * ms_ten;
        vertex.color = packed.getArgb();
        m_bins[getBinIndex(vertex.x, vertex.y, vertex.z)].push_back(vertex);
    }
}

Sphere StarField::getBinSphere(int index) const
{
    AxialBox box;
    const std::vector<StarVertex> &bin = m_bins[index];
    for (size_t i = 0; i < bin.size(); ++i)
        box.add(Vector(bin[i].x, bin[i].y, bin[i].z));
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const float centerX = (mn.x + mx.x) * 0.5f;
    const float centerY = (mx.y + mn.y) * 0.5f;
    const float centerZ = (mx.z + mn.z) * 0.5f;
    const float reciprocal = 1.0f / 2.0f;                  // v * (1.0 / divisor)
    const float dx = (mx.x - mn.x) * reciprocal;
    const float dy = (mx.y - mn.y) * reciprocal;
    const float dz = (mx.z - mn.z) * reciprocal;
    const float radius = std::sqrt((dz * dz + dy * dy) + dx * dx);
    return Sphere(Vector(centerX, centerY, centerZ), radius);
}
