// WorldSnapshotReaderWriter.h -- static world placement tree read from "snapshot/<scene>.ws" (FORM WSNP).
//
// WorldSnapshotReaderWriter (sizeof 0x10: four owned pointers)
//   +0 vector<Node *> roots, +4 vector<char *> object template names, +8 hash_map<uint32 crc, uint index>, +0xc map<int, Node *>
//   ctor dtor (clear, then frees the four containers)
//   load(char const *scene)  : snprintf-style "snapshot/%s.ws" (string), Iff::open(optional) -> clear
//                                        load(Iff), then every node of every tree is inserted into the id map (explicit stack,
//                                        roots pushed in order, popped from the back, children pushed in order)
//   load(Iff &)  : FORM WSNP, version '0000' -> nothing, '0001' -> load_0001, others only format the location
//   load_0001  : FORM 0001 / FORM NODS {FORM NODE...} then chunk OTNL {int32 n; n NUL terminated names}; the crc map
//                           key is the RAW crc of the name
//   save(char const *) -> Iff(0x10000).write(file, true) save(Iff &)
//   clear addObject(int id, int containedById, CrcString const &, int cellIndex, Transform const &
//                           float radius, uint portalLayoutCrc)   (no event name in this build; ids are 32 bit)
//   getNumberOfNodes getNode getTotalNumberOfNodes getNumberOfObjectTemplateNames
//   getObjectTemplateName find (null when absent or deleted) removeNode (marks deleted, keeps the
//   map entry) removeFromWorld
//
// WorldSnapshotReaderWriter::Node (sizeof 0x60, allocated from MemoryBlockManager "WorldSnapshotReaderWriter::Node
//   memoryBlockManager": not shared, element 0x60, 0x80 elements per block)
//   +0 bool deleted, +4 int networkId, +8 int containedById, +0xc int objectTemplateNameIndex, +0x10 int cellIndex,
//   +0x14 Transform (48 bytes; position at +0x20/+0x30/+0x40), +0x44 float radius, +0x48 uint portalLayoutCrc, +0x4c Node *parent,
//   +0x50 vector<Node *> *children, +0x54 void *spatialSubdivisionHandle, +0x58 float distanceSquaredTo, +0x5c bool inWorld
//   ctor (identity transform) dtor (deletes the children) operator new/placement/delete
//   install of the block manager remove (deletes the manager)
//   Node::install : block manager, LocalMachineOptionManager::registerOption(detailLevelBias
//            "SharedUtility/WorldSnapshot", "detailLevelBias"), ExitChain::add(remove, "WorldSnapshotReaderWriter::Node::install")
//   setDetailLevelBias (value, then the changed callback) setDetailLevelChangedFunction
//   setDeleted (spatial handle = 0, deleted = 1).. setters.. getters getNumberOfNodes
//   getNode getParent getTotalNumberOfNodes getSphere spatial handle
//   computeDistanceSquaredTo getDistanceSquaredTo isInWorld addToWorld
//   removeFromWorld (recursive) setParent addNode load save load_0000
// Floating point: the retail client runs the x87 unit in 24-bit precision (FloatingPointUnit::install), so the
// x87 expressions of getSphere / computeDistanceSquaredTo are evaluated here in float.
// Differences: STLport containers are std containers; the original's empty "verify children" loops (they have no effects) are
// not reproduced.
#ifndef SWG_UTILITY_SERVICES_WORLDSNAPSHOTREADERWRITER_H
#define SWG_UTILITY_SERVICES_WORLDSNAPSHOTREADERWRITER_H

#include "Sphere.h"
#include "Transform.h"
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CrcString;
class Iff;
class IffWriter;
class MemoryBlockManager;

class WorldSnapshotReaderWriter
{
public:
    class Node
    {
        friend class WorldSnapshotReaderWriter;

    public:
        typedef void (*DetailLevelChangedFunction)();

        static void install();
        static void remove();
        static bool isInstalled();
        static MemoryBlockManager *getMemoryBlockManager();
        static float getDetailLevelBias();
        static void setDetailLevelBias(float detailLevelBias);
        static void setDetailLevelChangedFunction(DetailLevelChangedFunction function);

        static void *operator new(size_t size);
        static void *operator new(size_t size, void *where);
        static void operator delete(void *pointer);
        static void operator delete(void *pointer, void *where);

        Node();
        ~Node();

        void setDeleted();
        void setNetworkIdInt(int networkIdInt);
        void setContainedByNetworkIdInt(int containedByNetworkIdInt);
        void setObjectTemplateNameIndex(int objectTemplateNameIndex);
        void setCellIndex(int cellIndex);
        void setTransform_p(const Transform &transform_p);
        void setRadius(float radius);
        void setPortalLayoutCrc(uint32_t portalLayoutCrc);

        bool isDeleted() const;
        int getNetworkIdInt() const;
        int getContainedByNetworkIdInt() const;
        int getObjectTemplateNameIndex() const;
        int getCellIndex() const;
        const Transform &getTransform_p() const;
        float getRadius() const;
        uint32_t getPortalLayoutCrc() const;

        int getNumberOfNodes() const;
        const Node *getNode(int nodeIndex) const;
        const Node *getParent() const;
        int getTotalNumberOfNodes() const;

        Sphere getSphere() const;
        void *getSpatialSubdivisionHandle() const;
        void setSpatialSubdivisionHandle(void *spatialSubdivisionHandle) const;

        void computeDistanceSquaredTo(const Vector &position_p) const;
        float getDistanceSquaredTo() const;

        bool isInWorld() const;
        void addToWorld() const;
        void removeFromWorld() const;

        // compile-time layout check (offsets are private)
        static void verifyLayout();

    private:
        void setParent(Node *node);
        void addNode(Node *node);
        void load(Iff &iff);
        void save(IffWriter &iff) const;
        void load_0000(Iff &iff);

        Node(const Node &);
        Node &operator=(const Node &);

        bool                 m_deleted;                  // +0x00
        int                  m_networkIdInt;             // +0x04
        int                  m_containedByNetworkIdInt;  // +0x08
        int                  m_objectTemplateNameIndex;  // +0x0c
        int                  m_cellIndex;                // +0x10
        Transform            m_transform_p;              // +0x14
        float                m_radius;                   // +0x44
        uint32_t             m_portalLayoutCrc;          // +0x48
        Node                *m_parent;                   // +0x4c
        std::vector<Node *> *m_nodeList;                 // +0x50
        mutable void        *m_spatialSubdivisionHandle; // +0x54
        mutable float        m_distanceSquaredTo;        // +0x58
        mutable bool         m_inWorld;                  // +0x5c
    };

public:
    WorldSnapshotReaderWriter();
    ~WorldSnapshotReaderWriter();

    bool load(const char *sceneName);
    void load(Iff &iff);
    bool save(const char *fileName) const;
    void save(IffWriter &iff) const;

    void clear();
    void addObject(int networkIdInt, int containedByNetworkIdInt, const CrcString &objectTemplateName, int cellIndex,
                   const Transform &transform_p, float radius, uint32_t portalLayoutCrc);

    int getNumberOfNodes() const;
    const Node *getNode(int nodeIndex) const;
    int getTotalNumberOfNodes() const;
    int getNumberOfObjectTemplateNames() const;
    const char *getObjectTemplateName(int objectTemplateNameIndex) const;
    Node *find(int networkIdInt);
    const Node *find(int networkIdInt) const;
    void removeNode(int networkIdInt);
    void removeFromWorld();

private:
    void load_0001(Iff &iff);

    WorldSnapshotReaderWriter(const WorldSnapshotReaderWriter &);
    WorldSnapshotReaderWriter &operator=(const WorldSnapshotReaderWriter &);

    std::vector<Node *>                    *m_nodeList;                // +0
    std::vector<std::string>               *m_objectTemplateNameList;  // +4
    std::unordered_map<uint32_t, uint32_t> *m_objectTemplateCrcMap;    // +8
    std::map<int, Node *>                  *m_networkIdNodeMap;        // +0xc
};

SWG_ORIGINAL_LAYOUT(sizeof(WorldSnapshotReaderWriter::Node) == 0x60, "Node is 0x60 bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(WorldSnapshotReaderWriter) == 0x10, "WorldSnapshotReaderWriter is four pointers");

#endif
