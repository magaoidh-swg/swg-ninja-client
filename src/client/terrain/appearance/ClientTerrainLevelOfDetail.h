// ClientTerrainLevelOfDetail.h -- the level of detail selector of the client procedural terrain: walks the terrain quad tree each frame, decides per node whether its
// chunk is rendered or whether the node must be split, queues the chunks that are missing and keeps the "has larger neighbour" bits of the selected chunks up to date.
//
// Layout (static_assert in the .cpp is not possible, the members are standard containers; the offsets are those of the original):
//   +0x00 appearance (the Owner)      +0x04 std::vector<Request> * (the chunks to create this frame)    +0x08 const Object * player      +0x0c const Volume * frustum
//   +0x10 bool forceUpdate            +0x14 float maxDistanceSquared     +0x18/+0x1c/+0x20 vector<Node *> current   +0x24/+0x28/+0x2c vector<Node *> next
//   +0x30 float invThreshold          +0x34 int heightBiasScale          +0x38 float forceHigh       +0x3c float forceHighSquared
// Statics (.bss), in this order: heightBiasMax (int), heightBiasFactor (float), threshold (float), forceHighThreshold (float), useHeightBias (byte),
//   float sqrt(2.0), "options initialised" byte.
//
// What the original reads from the appearance (injected here through Owner so that the selector can be tested on its own and so that it does not depend on the
// appearance's construction): the chunk width, Graphics::getFrameNumber and three ClientChunk members: add to the world,
// remove from the world and the neighbour mask.
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINLEVELOFDETAIL_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINLEVELOFDETAIL_H

#include "ClientProceduralTerrainAppearance.h"
#include "TerrainQuadTree.h"

#include <vector>

class Object;
class Volume;

class ClientProceduralTerrainAppearance::LevelOfDetail
{
public:
    typedef TerrainQuadTree::Node Node;
    typedef ProceduralTerrainAppearance::Chunk Chunk;

    // A chunk to create (0x14 bytes in the original vector): quad tree position and size of the chunk, the frame based priority (Graphics::getFrameNumber() + the
    // remaining distance) and the chunk (0 until the chunk worker has created it)
    typedef ClientProceduralTerrainAppearance::ChunkRequest Request;

    class Owner
    {
    public:
        virtual ~Owner() {}
        virtual float getChunkWidthInMeters() const = 0;                       // the appearance's getChunkWidthInMeters (slot 58)
        virtual int getFrameNumber() const = 0;                                // Graphics::getFrameNumber
        virtual void addChunkToWorld(Chunk *chunk) = 0;                        // ClientChunk
        virtual void removeChunkFromWorld(Chunk *chunk) = 0;                   // ClientChunk
        virtual void setChunkNeighborMask(Chunk *chunk, unsigned mask) = 0;    // ClientChunk
    };

    explicit LevelOfDetail(Owner &owner);
    ~LevelOfDetail();

    // ---- static options (the [ClientProceduralTerrainAppearance_LevelOfDetail] machine options) ----
    // The first constructed instance seeds the statics from ConfigClientTerrain and registers them as LocalMachineOptionManager options (when it is installed).
    // resetOptions() forgets that (tests, shutdown): the next constructor does it again.
    static void resetOptions();
    static bool getUseHeightBias();
    static float getThreshold();
    static int getHeightBiasMax();
    static float getHeightBiasFactor();
    static float getForceHighThreshold();

    void setThreshold(float threshold);
    void setHeightBiasMax(int heightBiasMax);
    void setHeightBiasFactor(float factor);
    void setForceHighThreshold(float threshold);
    void setUseHeightBias(bool useHeightBias);
    void setForceUpdate(bool forceUpdate) { m_forceUpdate = forceUpdate; }
    bool getForceUpdate() const { return m_forceUpdate; }

    std::vector<Request> &getRequests() { return m_requests; }               // a pointer to the vector in the original
    const std::vector<Request> &getRequests() const { return m_requests; }

    // what update() stores for the node decisions (the player and the frustum); public so that the decisions can be driven one node at a time
    void setReference(const Object *player, const Volume *frustum)
    {
        m_player = player;
        m_frustum = frustum;
    }

    // the per-instance derived values (for the tests)
    float getMaxDistanceSquared() const { return m_maxDistanceSquared; }
    float getInvThreshold() const { return m_invThreshold; }
    int getHeightBiasScale() const { return m_heightBiasScale; }
    float getForceHigh() const { return m_forceHigh; }
    float getForceHighSquared() const { return m_forceHighSquared; }

    // the size (in minimum chunk widths) that the node should have for the current player position.  `remaining` receives maxDistanceSquared - distanceSquared.
    // A node beyond the maximum distance is flagged "outside build range" and keeps its own size.  Needs the player set by update().
    int getDesiredSize(Node *node, float &remaining) const;

    // queues a request for every quadrant of the node that has no chunk yet (priority = frame number + priorityOffset); returns how many
    int createChildren(Node *node, int priorityOffset);

    // decides the state of one node.  Returns true when the node is settled (selected as a leaf of the render set or deselected because its children
    // are ready), false when the node was selected as a fallback while its children are still to be created.
    bool updateNode(Node *node);

    // one pass over the current node list: updates every node, then resolves the neighbour bits of the selected chunks and queues the children of the
    // deselected nodes for the next pass.  Returns false when some node was not settled.
    bool update();

    // the whole selection for one player position / frustum starting at the top node.  Clears the selection flags of the entire tree first and the request
    // list, then repeats update() until no node is left.  Returns false when some chunk is still missing.
    bool update(const Object *player, const Volume *frustum, Node *topNode);

    // the node selection helpers
    void selectNode(Node *node);                 // the chunk joins the world, the node is selected for render
    void deselectNode(Node *node);               // the chunk leaves the world, the node is deselected
    void deselectChildren(Node *node);           // deselect the whole subtree below the node
    static void pruneSubNodes(Node *node);       // a node more than 2 chunks wide that holds more than one chunk drops everything below its sub nodes

private:
    LevelOfDetail(const LevelOfDetail &);
    LevelOfDetail &operator=(const LevelOfDetail &);

    void updateChunkMask(Node *node);

    Owner &m_owner;                              // +0x00
    std::vector<Request> m_requests;             // +0x04
    const Object *m_player;                      // +0x08
    const Volume *m_frustum;                     // +0x0c
    bool m_forceUpdate;                          // +0x10
    float m_maxDistanceSquared;                  // +0x14
    std::vector<Node *> m_current;               // +0x18
    std::vector<Node *> m_next;                  // +0x24
    float m_invThreshold;                        // +0x30
    int m_heightBiasScale;                       // +0x34
    float m_forceHigh;                           // +0x38
    float m_forceHighSquared;                    // +0x3c
};

#endif
