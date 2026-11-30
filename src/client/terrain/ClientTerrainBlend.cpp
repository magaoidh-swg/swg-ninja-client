// ClientChunk blend selection, see ClientTerrainBlend.h
#include "ClientTerrainBlend.h"

#include <cstring>

using swg::terrain::Array2d;
using swg::terrain::ShaderInfo;

void ClientTerrainBlend::select(const Array2d<ShaderInfo> &shaderMap, int x, int z, bool useFirstChildOnly, bool disableBlending, Resolver &resolver, Result &result)
{
    std::memset(&result, 0, sizeof(result));

    // the 3 x 3 block, column major: grid[column * 3 + row], column = x-2, x, x+2 and row = z+2, z, z-2 (the order of the original's local array)
    ShaderInfo grid[9];
    for (int column = 0; column < 3; ++column)
        for (int row = 0; row < 3; ++row)
            grid[column * 3 + row] = shaderMap.at(x - 2 + column * 2, z + 2 - row * 2);
    const int CENTRE = 4;

    // layers: sorted by priority, one per priority value.  The original keeps them in a 3 entry stack buffer (a fourth distinct priority would
    // overwrite its own grid and the caller's result); the reconstruction stops at 3, which is the same for all valid data.
    int priorityOfLayer[3] = { 0, 0, 0 };
    int familyOfLayer[3] = { 0, 0, 0 };
    int count = 0;

    if (!disableBlending)
    {
        for (int i = 0; i < 9; ++i)
        {
            if (useFirstChildOnly)
                grid[i].childChoice = 0;
            const int centrePriority = grid[CENTRE].priority;
            if (grid[i].priority <= centrePriority)
                continue;
            const int priority = grid[i].priority;
            const int family = grid[i].familyId;
            int position = 0;
            bool duplicate = false;
            while (position < count)
            {
                if (priorityOfLayer[position] == priority)
                {
                    duplicate = true;
                    break;
                }
                if (priorityOfLayer[position] > priority)
                    break;
                ++position;
            }
            if (duplicate)
                continue;
            if (count >= 3)
                continue;
            for (int k = count; k > position; --k)
            {
                priorityOfLayer[k] = priorityOfLayer[k - 1];
                familyOfLayer[k] = familyOfLayer[k - 1];
            }
            priorityOfLayer[position] = priority;
            familyOfLayer[position] = family;
            ++count;
        }
    }

    resolver.getTextures(grid[CENTRE], result.texture0, result.texture1);       // on the centre
    result.layerCount = count;

    if (count != 0)
    {
        // families of the eight neighbours (idx 0 = north-west ... see the grid above)
        const int f0 = grid[0].familyId, f3 = grid[3].familyId, f6 = grid[6].familyId, f1 = grid[1].familyId;
        const int f7 = grid[7].familyId, f2 = grid[2].familyId, f5 = grid[5].familyId, f8 = grid[8].familyId;

        for (int layer = 0; layer < count; ++layer)
        {
            const int layerFamily = familyOfLayer[layer];
            ShaderInfo info = grid[CENTRE];
            const bool forceFirstChild = useFirstChildOnly || layer != count - 1;
            const void *shader = nullptr;
            int orientation = 0;

            // The decision tree (side neighbours first: three quarter coverage when two adjacent side neighbours are
            // of the family, one half when one side neighbour is, one quarter for a corner neighbour only).
            if (f1 == layerFamily && f3 == layerFamily)
            {
                info = grid[3];
                shader = resolver.getThreeQuarterShader();
                orientation = 0;
            }
            else if (f7 == layerFamily)
            {
                if (f3 == layerFamily)
                {
                    info = grid[3];
                    shader = resolver.getThreeQuarterShader();
                    orientation = 3;
                }
                else if (f5 == layerFamily)
                {
                    info = grid[5];
                    shader = resolver.getThreeQuarterShader();
                    orientation = 2;
                }
                else
                    goto singleSide;
            }
            else
            {
            singleSide:
                if (f1 == layerFamily)
                {
                    if (f5 == layerFamily)
                    {
                        info = grid[5];
                        shader = resolver.getThreeQuarterShader();
                        orientation = 1;
                    }
                    else
                    {
                        info = grid[1];
                        shader = resolver.getOneHalfShader();
                        orientation = 0;
                    }
                }
                else if (f3 == layerFamily)
                {
                    info = grid[3];
                    shader = resolver.getOneHalfShader();
                    orientation = 3;
                }
                else if (f7 == layerFamily)
                {
                    info = grid[7];
                    shader = resolver.getOneHalfShader();
                    orientation = 2;
                }
                else if (f5 == layerFamily)
                {
                    info = grid[5];
                    shader = resolver.getOneHalfShader();
                    orientation = 1;
                }
                else if (f0 == layerFamily)
                {
                    info = grid[0];
                    shader = resolver.getOneQuarterShader();
                    orientation = 0;
                }
                else if (f6 == layerFamily)
                {
                    info = grid[6];
                    shader = resolver.getOneQuarterShader();
                    orientation = 3;
                }
                else if (f8 == layerFamily)
                {
                    info = grid[8];
                    shader = resolver.getOneQuarterShader();
                    orientation = 2;
                }
                else if (f2 == layerFamily)
                {
                    info = grid[2];
                    shader = resolver.getOneQuarterShader();
                    orientation = 1;
                }
            }

            if (forceFirstChild)
                info.childChoice = 0;
            const void *mask = nullptr;
            if (resolver.getMainTexture(shader, mask))                       // shader, 'MAIN', &layerMask[layer]
                result.layerMask[layer] = mask;
            resolver.getTextures(info, result.layerTexture0[layer], result.layerTexture1[layer]);
            result.orientation[layer] = orientation;
        }
    }

    result.shader = resolver.getShader(result);
}
