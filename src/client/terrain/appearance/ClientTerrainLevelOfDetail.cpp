// ClientProceduralTerrainAppearance::LevelOfDetail
#include "ClientTerrainLevelOfDetail.h"

#include "ConfigClientTerrain.h"
#include "LocalMachineOptionManager.h"
#include "Object.h"
#include "Transform.h"
#include "Volume.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    typedef ClientProceduralTerrainAppearance::LevelOfDetail LOD;
    typedef TerrainQuadTree::Node Node;

    // bss
    int   s_heightBiasMax;
    float s_heightBiasFactor;
    float s_threshold;
    float s_forceHighThreshold;
    bool  s_useHeightBias;
    float s_maxDistanceFactor = 0.0f;       // (float)sqrt(2.0), set by the static initialiser below
    bool  s_optionsInitialised;

    struct FactorInit
    {
        FactorInit() { s_maxDistanceFactor = static_cast<float>(std::sqrt(2.0)); }
    } s_factorInit;

    // per quadrant the two neighbour directions that the quadrant borders the parent's neighbours with
    const int kQuadrantDirections[8] = { 0, 3, 0, 1, 2, 1, 2, 3 };

    const char *const kSection = "ClientProceduralTerrainAppearance_LevelOfDetail";

    // truncation of the x87 stack top (the helper, a fistp with the truncating rounding mode)
    int truncate(double v) { return static_cast<int>(v); }

    unsigned char directionBit(int direction) { return static_cast<unsigned char>((1u << direction) & 0xf); }
}

// =====================================================================================================================================
// construction, options
// =====================================================================================================================================

// the vector and the 0x40 byte block are plain members here
LOD::LevelOfDetail(Owner &owner)
    : m_owner(owner),
      m_player(nullptr),
      m_frustum(nullptr),
      m_forceUpdate(true),
      m_maxDistanceSquared(0.0f),
      m_invThreshold(0.0f),
      m_heightBiasScale(0),
      m_forceHigh(0.0f),
      m_forceHighSquared(0.0f)
{
    if (!s_optionsInitialised)
    {
        // first instance: seed the statics from [ClientTerrain] (useHeightBias = !heightBiasDisabled) and register the five machine options
        s_useHeightBias = !ConfigClientTerrain::getHeightBiasDisabled();
        setThreshold(ConfigClientTerrain::getThreshold());
        setHeightBiasMax(ConfigClientTerrain::getHeightBiasMax());
        setHeightBiasFactor(ConfigClientTerrain::getHeightBiasFactor());
        setForceHighThreshold(ConfigClientTerrain::getHighLevelOfDetailThreshold());
        if (LocalMachineOptionManager::isInstalled())
        {
            LocalMachineOptionManager::registerOption(s_useHeightBias, kSection, "useHeightBias");
            LocalMachineOptionManager::registerOption(s_forceHighThreshold, kSection, "forceHighThreshold");
            LocalMachineOptionManager::registerOption(s_threshold, kSection, "threshold");
            LocalMachineOptionManager::registerOption(s_heightBiasFactor, kSection, "heightBiasFactor");
            LocalMachineOptionManager::registerOption(s_heightBiasMax, kSection, "heightBiasMax");
        }
        s_optionsInitialised = true;
    }
    // every instance applies the (possibly option overridden) statics
    setThreshold(s_threshold);
    setHeightBiasMax(s_heightBiasMax);
    setHeightBiasFactor(s_heightBiasFactor);
    setForceHighThreshold(s_forceHighThreshold);
}

// the request elements drop their chunk pointers (no chunk is deleted), the vectors are freed
LOD::~LevelOfDetail()
{
    for (size_t i = 0; i < m_requests.size(); ++i)
        m_requests[i].chunk = nullptr;
}

void LOD::resetOptions() { s_optionsInitialised = false; }

bool LOD::getUseHeightBias() { return s_useHeightBias; }
float LOD::getThreshold() { return s_threshold; }
int LOD::getHeightBiasMax() { return s_heightBiasMax; }
float LOD::getHeightBiasFactor() { return s_heightBiasFactor; }
float LOD::getForceHighThreshold() { return s_forceHighThreshold; }

// invThreshold = 1.0f / (chunkWidth * threshold)  (x87: fmul, then fdivr by the float constant 1.0, one float store)
void LOD::setThreshold(float threshold)
{
    const X87::Rounder rd;
    s_threshold = threshold;
    const double chunkWidth = static_cast<double>(m_owner.getChunkWidthInMeters());
    m_invThreshold = static_cast<float>(rd(1.0 / rd(chunkWidth * static_cast<double>(s_threshold))));
    m_forceUpdate = true;
}

void LOD::setHeightBiasMax(int heightBiasMax)
{
    s_heightBiasMax = heightBiasMax;
    m_forceUpdate = true;
}

// heightBiasScale = ftol(chunkWidth * heightBiasFactor)
void LOD::setHeightBiasFactor(float factor)
{
    const X87::Rounder rd;
    s_heightBiasFactor = factor;
    m_heightBiasScale = truncate(rd(static_cast<double>(m_owner.getChunkWidthInMeters()) * static_cast<double>(s_heightBiasFactor)));
    m_forceUpdate = true;
}

// forceHigh = chunkWidth * threshold + 0.012345f; forceHighSquared = forceHigh * forceHigh (the float just stored)
void LOD::setForceHighThreshold(float threshold)
{
    const X87::Rounder rd;
    s_forceHighThreshold = threshold;
    m_forceHigh = static_cast<float>(rd(rd(static_cast<double>(m_owner.getChunkWidthInMeters()) * static_cast<double>(s_forceHighThreshold)) + static_cast<double>(0.012345f)));
    m_forceHighSquared = static_cast<float>(rd(static_cast<double>(m_forceHigh) * static_cast<double>(m_forceHigh)));
    m_forceUpdate = true;
}

void LOD::setUseHeightBias(bool useHeightBias)
{
    s_useHeightBias = useHeightBias;
    m_forceUpdate = true;
}

// =====================================================================================================================================
// node selection helpers
// =====================================================================================================================================

void LOD::selectNode(Node *node)
{
    if (node->getChunk())
        m_owner.addChunkToWorld(node->getChunk());                  // ClientChunk
    node->setSelectedForRender(true);
}

void LOD::deselectNode(Node *node)
{
    if (node->getChunk())
        m_owner.removeChunkFromWorld(node->getChunk());             // ClientChunk
    node->setSelectedForRender(false);
}

// recursion over the four sub nodes in index order
void LOD::deselectChildren(Node *node)
{
    for (int i = 0; i < 4; ++i)
    {
        Node *child = node->getSubNode(i);
        if (child)
        {
            deselectNode(child);
            deselectChildren(child);
        }
    }
}

// nodes that are more than 2 chunks wide and hold more than one chunk drop everything below their sub nodes
void LOD::pruneSubNodes(Node *node)
{
    if (node->getSize() > 2 && node->getNumberOfChunks() > 1)
    {
        for (int i = 0; i < 4; ++i)
            if (node->getSubNode(i))
                node->getSubNode(i)->removeSubNodes(true);
    }
}

// =====================================================================================================================================
// the decisions
// =====================================================================================================================================

// in the original the x87 stack carries the "distance beyond the force high distance" across the height bias block
int LOD::getDesiredSize(Node *node, float &remaining) const
{
    const X87::Rounder rd;
    const Vector player = m_player->getTransform_o2w().getPosition_p();
    const float distanceSquared = node->getDistanceSquared(player);                         // stored as float
    const double left = rd(static_cast<double>(m_maxDistanceSquared) - static_cast<double>(distanceSquared));
    remaining = static_cast<float>(left);
    if (left < 0.0)
    {
        node->setOutsideBuildRange(true);
        return node->getSize();
    }

    // beyond the force high distance the desired size grows with the distance, within it the node must be at its smallest
    double beyond;
    if (distanceSquared <= m_forceHighSquared)
        beyond = 0.0;
    else
        beyond = rd(rd(std::sqrt(static_cast<double>(distanceSquared))) - static_cast<double>(m_forceHigh));

    int reduction = 0;
    if (s_useHeightBias && m_heightBiasScale != 0 && node->isBoxExtentInitialized())
    {
        const double height = rd(static_cast<double>(node->getBoxExtent().getMax().y) - static_cast<double>(node->getBoxExtent().getMin().y));
        const int heightSteps = truncate(height) / m_heightBiasScale;
        const int size = node->getSize();
        const int limit = (size * s_heightBiasMax) / 100;
        reduction = (limit < heightSteps ? limit : heightSteps) * size;
    }
    int desired = truncate(rd(beyond * static_cast<double>(m_invThreshold))) - reduction + 1;
    if (desired < 1)
        desired = 1;
    return desired;
}

// quadrant order NE, NW, SW, SE (0..3); the x / z of a request are the chunk space corner of the quadrant
int LOD::createChildren(Node *node, int priorityOffset)
{
    const int half = node->getSize() / 2;
    int count = 0;
    for (int quadrant = 0; quadrant < 4; ++quadrant)
    {
        Node *child = node->getSubNode(quadrant);
        if (child && child->getChunk())
            continue;
        const int x = (quadrant == 2 || quadrant == 1) ? node->getX() : node->getX() + half;
        const int z = (quadrant == 2 || quadrant == 3) ? node->getZ() : node->getZ() + half;
        Request request;
        request.x = x;
        request.z = z;
        request.size = half;
        request.priority = m_owner.getFrameNumber() + priorityOffset;
        request.chunk = nullptr;
        m_requests.push_back(request);
        ++count;
    }
    return count;
}

bool LOD::updateNode(Node *node)
{
    if (node->getSize() == 1)
    {
        selectNode(node);
        return true;
    }

    float remaining = 0.0f;
    const int desired = getDesiredSize(node, remaining);
    // nodes whose extent is known and that the frustum does not see keep their remaining distance, every other node doubles it (more time to get the chunks)
    if (!node->isBoxExtentInitialized() || m_frustum->intersects(node->getBoxExtent().getSphere()))
        remaining = static_cast<float>(static_cast<double>(remaining) + static_cast<double>(remaining));

    if (node->isOutsideBuildRange())
    {
        pruneSubNodes(node);
        deselectNode(node);
        deselectChildren(node);
        return true;
    }
    if (desired < node->getSize())
    {
        if (createChildren(node, truncate(remaining)) == 0)
        {
            deselectNode(node);
            return true;
        }
        selectNode(node);
        deselectChildren(node);
        return false;
    }
    pruneSubNodes(node);
    selectNode(node);
    deselectChildren(node);
    return true;
}

// the part of update() that the selected node and the freshly selected children share: tell the chunk about the neighbour bits when they differ
void LOD::updateChunkMask(Node *node)
{
    Chunk *chunk = node->getChunk();
    if (!chunk)
        return;
    const unsigned flags = node->getHasLargerNeighbors();
    for (int direction = 0; direction < 4; ++direction)
    {
        if (((flags >> direction) & 1u) != (chunk->getHasLargerNeighbor(direction) ? 1u : 0u))
        {
            m_owner.setChunkNeighborMask(chunk, flags);                                        // ClientChunk
            return;
        }
    }
}

bool LOD::update()
{
    bool settled = true;
    for (size_t i = 0; i < m_current.size(); ++i)
        settled = updateNode(m_current[i]) && settled;

    for (size_t i = 0; i < m_current.size(); ++i)
    {
        Node *node = m_current[i];
        if (node->isOutsideBuildRange())
            continue;

        if (node->isSelectedForRender())
        {
            // a selected node: larger neighbours are the selected neighbours of its parent along the two directions the node's quadrant touches
            const Node *parent = node->getParent();
            if (parent)
            {
                for (int j = 0; j < 2; ++j)
                {
                    const int direction = kQuadrantDirections[node->getChildIndex() * 2 + j];
                    const Node *neighbor = parent->getNeighbor(direction);
                    if (neighbor && neighbor->isSelectedForRender())
                        node->setHasLargerNeighbor(direction, true);
                }
            }
            updateChunkMask(node);
        }
        else
        {
            // a deselected node: its children inherit the selected neighbours of the node, or are examined in the next pass
            bool neighborSelected[4] = { false, false, false, false };
            for (int direction = 0; direction < 4; ++direction)
            {
                const Node *neighbor = node->getNeighbor(direction);
                if (neighbor && neighbor->isSelectedForRender())
                    neighborSelected[direction] = true;
            }
            for (int quadrant = 0; quadrant < 4; ++quadrant)
            {
                Node *child = node->getSubNode(quadrant);
                if (!child)
                    continue;
                const int firstDirection = kQuadrantDirections[quadrant * 2];
                const int secondDirection = kQuadrantDirections[quadrant * 2 + 1];
                if (!neighborSelected[firstDirection] && !neighborSelected[secondDirection])
                {
                    m_next.push_back(child);
                    continue;
                }
                child->setHasLargerNeighbor(firstDirection, neighborSelected[firstDirection]);
                child->setHasLargerNeighbor(secondDirection, neighborSelected[secondDirection]);
                updateChunkMask(child);
                selectNode(child);
                deselectChildren(child);
            }
        }
    }

    // the next list becomes the current one
    m_current.clear();
    m_current.swap(m_next);
    return settled;
}

bool LOD::update(const Object *player, const Volume *frustum, Node *topNode)
{
    const X87::Rounder rd;
    // every node starts the pass unselected, without larger neighbours and inside the build range
    {
        TerrainQuadTree::Iterator it(topNode);
        for (Node *node = it.getCurNode(); node; node = it.descend())
        {
            node->clearHasLargerNeighbors();
            node->setSelectedForRender(false);
            node->setOutsideBuildRange(false);
        }
    }

    m_player = player;
    m_frustum = frustum;
    {
        const double reach = rd(static_cast<double>(s_maxDistanceFactor) * 2048.0);
        m_maxDistanceSquared = static_cast<float>(rd(reach * reach));
    }
    for (size_t i = 0; i < m_requests.size(); ++i)
        m_requests[i].chunk = nullptr;
    m_requests.clear();

    m_next.clear();
    m_current.clear();
    m_current.push_back(topNode);
    bool settled = true;
    do
    {
        settled = update() && settled;
    } while (!m_current.empty());

    m_player = nullptr;
    m_frustum = nullptr;
    m_forceUpdate = false;
    return settled;
}
