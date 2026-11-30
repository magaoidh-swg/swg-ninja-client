// WorldSnapshotReaderWriter.cpp -- see WorldSnapshotReaderWriter.h.
#include "WorldSnapshotReaderWriter.h"
#include "CrcString.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "Quaternion.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include <cstddef>
#include <cstdio>
#include <cstring>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_NODE = TAG_STR("NODE");
    const Tag TAG_NODS = TAG_STR("NODS");
    const Tag TAG_OTNL = TAG_STR("OTNL");
    const Tag TAG_WSNP = TAG_STR("WSNP");
    const Tag TAG_DATA = TAG_STR("DATA");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");

    MemoryBlockManager *s_nodeMemoryBlockManager = 0;
    WorldSnapshotReaderWriter::Node::DetailLevelChangedFunction s_detailLevelChanged = 0;
    float s_detailLevelBias = 0.0f;

    void removeNodeAtExit() { WorldSnapshotReaderWriter::Node::remove(); }
}

// ---------------------------------------------------------------------------------------------------------------------
// Node: statics
// ---------------------------------------------------------------------------------------------------------------------
// the block manager is created
void WorldSnapshotReaderWriter::Node::install()
{
    s_nodeMemoryBlockManager = new MemoryBlockManager("WorldSnapshotReaderWriter::Node memoryBlockManager", false, memoryBlockElementSize<WorldSnapshotReaderWriter::Node>(0x60), 0x80, 0, 0);
    LocalMachineOptionManager::registerOption(s_detailLevelBias, "SharedUtility/WorldSnapshot", "detailLevelBias");
    ExitChain::add(&removeNodeAtExit, "WorldSnapshotReaderWriter::Node::install");
}

void WorldSnapshotReaderWriter::Node::remove()
{
    delete s_nodeMemoryBlockManager;
    s_nodeMemoryBlockManager = 0;
}

bool WorldSnapshotReaderWriter::Node::isInstalled() { return s_nodeMemoryBlockManager != 0; }
MemoryBlockManager *WorldSnapshotReaderWriter::Node::getMemoryBlockManager() { return s_nodeMemoryBlockManager; }
float WorldSnapshotReaderWriter::Node::getDetailLevelBias() { return s_detailLevelBias; }

void WorldSnapshotReaderWriter::Node::setDetailLevelBias(float detailLevelBias)
{
    s_detailLevelBias = detailLevelBias;
    if (s_detailLevelChanged)
        s_detailLevelChanged();
}

void WorldSnapshotReaderWriter::Node::setDetailLevelChangedFunction(DetailLevelChangedFunction function)
{
    s_detailLevelChanged = function;
}

// the original dereferences a null manager when Node::install has not run
void *WorldSnapshotReaderWriter::Node::operator new(size_t)
{
    if (!s_nodeMemoryBlockManager)
        UtilityDiag::fatal("WorldSnapshotReaderWriter::Node::operator new: Node::install has not been called");
    return s_nodeMemoryBlockManager->allocate(false);
}

void *WorldSnapshotReaderWriter::Node::operator new(size_t, void *where) { return where; }

void WorldSnapshotReaderWriter::Node::operator delete(void *pointer)
{
    if (pointer)
        s_nodeMemoryBlockManager->free(pointer);
}

void WorldSnapshotReaderWriter::Node::operator delete(void *, void *) {}

void WorldSnapshotReaderWriter::Node::verifyLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_deleted) == 0x00, "Node::deleted");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_networkIdInt) == 0x04, "Node::networkId");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_containedByNetworkIdInt) == 0x08, "Node::containedBy");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_objectTemplateNameIndex) == 0x0c, "Node::objectTemplateNameIndex");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_cellIndex) == 0x10, "Node::cellIndex");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_transform_p) == 0x14, "Node::transform");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_radius) == 0x44, "Node::radius");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_portalLayoutCrc) == 0x48, "Node::portalLayoutCrc");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_parent) == 0x4c, "Node::parent");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_nodeList) == 0x50, "Node::children");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_spatialSubdivisionHandle) == 0x54, "Node::spatialSubdivisionHandle");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_distanceSquaredTo) == 0x58, "Node::distanceSquaredTo");
    SWG_ORIGINAL_LAYOUT(offsetof(Node, m_inWorld) == 0x5c, "Node::inWorld");
}

// ---------------------------------------------------------------------------------------------------------------------
// Node: instance
// ---------------------------------------------------------------------------------------------------------------------
WorldSnapshotReaderWriter::Node::Node()
    : m_deleted(false), m_networkIdInt(0), m_containedByNetworkIdInt(0), m_objectTemplateNameIndex(0), m_cellIndex(0),
      m_transform_p(), m_radius(0.0f), m_portalLayoutCrc(0), m_parent(0), m_nodeList(0), m_spatialSubdivisionHandle(0),
      m_distanceSquaredTo(0.0f), m_inWorld(false)
{
}

// parent = 0; delete every child (explicit destructor + block free), clear and delete the list; handle = 0
WorldSnapshotReaderWriter::Node::~Node()
{
    m_parent = 0;
    if (m_nodeList)
    {
        for (size_t i = 0; i < m_nodeList->size(); ++i)
            delete (*m_nodeList)[i];
        m_nodeList->clear();
        delete m_nodeList;
        m_nodeList = 0;
    }
    m_spatialSubdivisionHandle = 0;
}

void WorldSnapshotReaderWriter::Node::setDeleted()
{
    m_spatialSubdivisionHandle = 0;
    m_deleted = true;
}
void WorldSnapshotReaderWriter::Node::setNetworkIdInt(int v) { m_networkIdInt = v; }
void WorldSnapshotReaderWriter::Node::setContainedByNetworkIdInt(int v) { m_containedByNetworkIdInt = v; }
void WorldSnapshotReaderWriter::Node::setObjectTemplateNameIndex(int v) { m_objectTemplateNameIndex = v; }
void WorldSnapshotReaderWriter::Node::setCellIndex(int v) { m_cellIndex = v; }
void WorldSnapshotReaderWriter::Node::setTransform_p(const Transform &t) { m_transform_p = t; }
void WorldSnapshotReaderWriter::Node::setRadius(float v) { m_radius = v; }
void WorldSnapshotReaderWriter::Node::setPortalLayoutCrc(uint32_t v) { m_portalLayoutCrc = v; }

bool WorldSnapshotReaderWriter::Node::isDeleted() const { return m_deleted; }
int WorldSnapshotReaderWriter::Node::getNetworkIdInt() const { return m_networkIdInt; }
int WorldSnapshotReaderWriter::Node::getContainedByNetworkIdInt() const { return m_containedByNetworkIdInt; }
int WorldSnapshotReaderWriter::Node::getObjectTemplateNameIndex() const { return m_objectTemplateNameIndex; }
int WorldSnapshotReaderWriter::Node::getCellIndex() const { return m_cellIndex; }
const Transform &WorldSnapshotReaderWriter::Node::getTransform_p() const { return m_transform_p; }
float WorldSnapshotReaderWriter::Node::getRadius() const { return m_radius; }
uint32_t WorldSnapshotReaderWriter::Node::getPortalLayoutCrc() const { return m_portalLayoutCrc; }

int WorldSnapshotReaderWriter::Node::getNumberOfNodes() const
{
    return m_nodeList ? static_cast<int>(m_nodeList->size()) : 0;
}

const WorldSnapshotReaderWriter::Node *WorldSnapshotReaderWriter::Node::getNode(int nodeIndex) const
{
    return (*m_nodeList)[static_cast<size_t>(nodeIndex)];
}

const WorldSnapshotReaderWriter::Node *WorldSnapshotReaderWriter::Node::getParent() const { return m_parent; }

int WorldSnapshotReaderWriter::Node::getTotalNumberOfNodes() const
{
    int total = 1;
    for (int i = 0; i < getNumberOfNodes(); ++i)
        total += getNode(i)->getTotalNumberOfNodes();
    return total;
}

// radius below 512 is blended towards 512 by the clamped detail level bias
//   r + (512 - r) * clamp(bias, 0, 1)         (evaluated in this order, all float under the retail 24-bit x87)
Sphere WorldSnapshotReaderWriter::Node::getSphere() const
{
    float radius = getRadius();
    if (radius < 512.0f)
    {
        // clamp exactly as the original: 0 only for an ordered bias < 0 and 1 only for an ordered bias > 1 -- a NaN
        // bias falls through to the bias itself
        float bias;
        if (s_detailLevelBias < 0.0f)
            bias = 0.0f;
        else if (s_detailLevelBias > 1.0f)
            bias = 1.0f;
        else
            bias = s_detailLevelBias;
        const float span = 512.0f - radius;
        const float scaled = span * bias;
        radius = scaled + radius;
    }
    const Vector center = m_transform_p.getPosition_p();
    if (radius < 0.0f)
        UtilityDiag::warning("Sphere has negative radius!");     // WarningStrictFatal
    return Sphere(center, radius);
}

void *WorldSnapshotReaderWriter::Node::getSpatialSubdivisionHandle() const { return m_spatialSubdivisionHandle; }
void WorldSnapshotReaderWriter::Node::setSpatialSubdivisionHandle(void *handle) const { m_spatialSubdivisionHandle = handle; }

// dx is rounded to float (it is stored to memory), dy/dz stay in registers; the sum minus radius^2 is stored.
void WorldSnapshotReaderWriter::Node::computeDistanceSquaredTo(const Vector &position_p) const
{
    const float radius = getRadius();
    const Vector p = m_transform_p.getPosition_p();
    const float dx = position_p.x - p.x;
    const float dy = position_p.y - p.y;
    const float dz = position_p.z - p.z;
    const float yz = dy * dy + dz * dz;          // evaluation order of the x87 sequence: dx^2 + (dy^2 + dz^2)
    const float squared = dx * dx + yz;
    m_distanceSquaredTo = squared - radius * radius;
}

float WorldSnapshotReaderWriter::Node::getDistanceSquaredTo() const { return m_distanceSquaredTo; }
bool WorldSnapshotReaderWriter::Node::isInWorld() const { return m_inWorld; }
void WorldSnapshotReaderWriter::Node::addToWorld() const { m_inWorld = true; }

void WorldSnapshotReaderWriter::Node::removeFromWorld() const
{
    m_inWorld = false;
    for (int i = 0; i < getNumberOfNodes(); ++i)
        getNode(i)->removeFromWorld();
}

void WorldSnapshotReaderWriter::Node::setParent(Node *node) { m_parent = node; }

void WorldSnapshotReaderWriter::Node::addNode(Node *node)
{
    if (!m_nodeList)
        m_nodeList = new std::vector<Node *>();
    m_nodeList->push_back(node);
    node->setParent(this);
}

void WorldSnapshotReaderWriter::Node::load(Iff &iff)
{
    iff.enterForm(TAG_NODE);
    const Tag version = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    // any other version: the original only formats the location (DEBUG_FATAL compiled out)
    iff.exitForm();
}

void WorldSnapshotReaderWriter::Node::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_DATA);

    setNetworkIdInt(iff.read_int32());
    setContainedByNetworkIdInt(iff.read_int32());
    setObjectTemplateNameIndex(iff.read_int32());
    setCellIndex(iff.read_int32());

    const Quaternion q = IffRead::floatQuaternion(iff);
    const Vector position = IffRead::floatVector(iff);
    Transform t;
    q.getTransform(&t);                                        // zeroes the translation
    t.setPosition_p(position);
    setTransform_p(t);

    setRadius(iff.read_float());
    setPortalLayoutCrc(iff.read_uint32());
    iff.exitChunk();

    // children
    while (iff.getNumberOfBlocksLeft() != 0)
    {
        Node *const node = new Node();
        node->load(iff);
        addNode(node);
    }

    // (the original follows with a loop that matches cell indices to children when portalLayoutCrc != 0; it has no effect)
    iff.exitForm();
}

void WorldSnapshotReaderWriter::Node::save(IffWriter &iff) const
{
    iff.insertForm(TAG_NODE);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_DATA);
    iff.insertChunkData(static_cast<int32_t>(getNetworkIdInt()));
    iff.insertChunkData(static_cast<int32_t>(getContainedByNetworkIdInt()));
    iff.insertChunkData(static_cast<int32_t>(getObjectTemplateNameIndex()));
    iff.insertChunkData(static_cast<int32_t>(getCellIndex()));
    const Quaternion q(m_transform_p);
    iff.insertChunkFloatQuaternion(q);
    iff.insertChunkFloatVector(m_transform_p.getPosition_p());
    iff.insertChunkData(getRadius());
    iff.insertChunkData(getPortalLayoutCrc());
    iff.exitChunk();
    for (int i = 0; i < getNumberOfNodes(); ++i)
        getNode(i)->save(iff);
    iff.exitForm();
    iff.exitForm();
}

// ---------------------------------------------------------------------------------------------------------------------
// WorldSnapshotReaderWriter
// ---------------------------------------------------------------------------------------------------------------------
WorldSnapshotReaderWriter::WorldSnapshotReaderWriter()
    : m_nodeList(new std::vector<Node *>()),
      m_objectTemplateNameList(new std::vector<std::string>()),
      m_objectTemplateCrcMap(new std::unordered_map<uint32_t, uint32_t>()),
      m_networkIdNodeMap(new std::map<int, Node *>())
{
    m_objectTemplateCrcMap->rehash(100);   // initial bucket count (the original passes 100)
}

WorldSnapshotReaderWriter::~WorldSnapshotReaderWriter()
{
    clear();
    delete m_nodeList;
    delete m_objectTemplateNameList;
    delete m_objectTemplateCrcMap;
    delete m_networkIdNodeMap;
}

bool WorldSnapshotReaderWriter::load(const char *sceneName)
{
    char filename[256];
    std::snprintf(filename, sizeof(filename), "snapshot/%s.ws", sceneName);

    Iff iff;
    if (!IffSource::open(filename, iff, true))
        return false;

    clear();
    load(iff);

    // walk every node (explicit stack) and enter it in the network id map
    std::vector<Node *> stack;
    for (int i = 0; i < getNumberOfNodes(); ++i)
        stack.push_back(const_cast<Node *>(getNode(i)));

    while (!stack.empty())
    {
        Node *const node = stack.back();
        stack.pop_back();

        m_networkIdNodeMap->insert(std::make_pair(node->getNetworkIdInt(), node));

        for (int i = 0; i < node->getNumberOfNodes(); ++i)
            stack.push_back(const_cast<Node *>(node->getNode(i)));
    }
    return true;
}

void WorldSnapshotReaderWriter::load(Iff &iff)
{
    if (!iff.enterForm(TAG_WSNP))
        return;

    const Tag version = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    if (version == TAG_0001)
        load_0001(iff);
    // '0000' loads nothing; any other version only formats the location

    iff.exitForm();
}

void WorldSnapshotReaderWriter::load_0001(Iff &iff)
{
    if (!iff.enterForm(TAG_0001))
        return;
    if (!iff.enterForm(TAG_NODS))
    {
        iff.exitForm();
        return;
    }

    while (iff.getNumberOfBlocksLeft() != 0)
    {
        Node *const node = new Node();
        node->load(iff);
        m_nodeList->push_back(node);
    }
    iff.exitForm();      // NODS

    if (iff.enterChunk(TAG_OTNL))
    {
        int n = iff.read_int32();
        while (n > 0)
        {
            const std::string name = IffRead::cString(iff);
            (*m_objectTemplateCrcMap)[CrcString::rawCrc(name.c_str())] = static_cast<uint32_t>(m_objectTemplateNameList->size());
            m_objectTemplateNameList->push_back(name);
            --n;
        }
        iff.exitChunk();
    }
    iff.exitForm();      // 0001
}

bool WorldSnapshotReaderWriter::save(const char *fileName) const
{
    IffWriter iff;
    save(iff);
    return iff.write(fileName, true);
}

void WorldSnapshotReaderWriter::save(IffWriter &iff) const
{
    iff.insertForm(TAG_WSNP);
    iff.insertForm(TAG_0001);
    iff.insertForm(TAG_NODS);
    for (size_t i = 0; i < m_nodeList->size(); ++i)
        (*m_nodeList)[i]->save(iff);
    iff.exitForm();

    iff.insertChunk(TAG_OTNL);
    iff.insertChunkData(static_cast<int32_t>(m_objectTemplateNameList->size()));
    for (size_t i = 0; i < m_objectTemplateNameList->size(); ++i)
        iff.insertChunkString((*m_objectTemplateNameList)[i].c_str());
    iff.exitChunk();

    iff.exitForm();
    iff.exitForm();
}

void WorldSnapshotReaderWriter::clear()
{
    const bool nodeListWasEmpty = m_nodeList->empty();

    for (size_t i = 0; i < m_nodeList->size(); ++i)
        delete (*m_nodeList)[i];
    m_nodeList->clear();

    m_objectTemplateNameList->clear();
    m_objectTemplateCrcMap->clear();

    if (nodeListWasEmpty)
    {
        for (std::map<int, Node *>::iterator it = m_networkIdNodeMap->begin(); it != m_networkIdNodeMap->end(); ++it)
            delete it->second;
    }
    m_networkIdNodeMap->clear();
}

void WorldSnapshotReaderWriter::addObject(int networkIdInt, int containedByNetworkIdInt, const CrcString &objectTemplateName,
                                          int cellIndex, const Transform &transform_p, float radius, uint32_t portalLayoutCrc)
{
    uint32_t objectTemplateNameIndex;
    const uint32_t crc = objectTemplateName.getCrc();
    std::unordered_map<uint32_t, uint32_t>::const_iterator found = m_objectTemplateCrcMap->find(crc);
    if (found != m_objectTemplateCrcMap->end())
    {
        objectTemplateNameIndex = found->second;
    }
    else
    {
        objectTemplateNameIndex = static_cast<uint32_t>(m_objectTemplateNameList->size());
        (*m_objectTemplateCrcMap)[crc] = objectTemplateNameIndex;
        m_objectTemplateNameList->push_back(std::string(objectTemplateName.getString()));
    }

    Node *const node = new Node();
    node->setNetworkIdInt(networkIdInt);
    node->setContainedByNetworkIdInt(containedByNetworkIdInt);
    node->setObjectTemplateNameIndex(static_cast<int>(objectTemplateNameIndex));
    node->setCellIndex(cellIndex);
    node->setTransform_p(transform_p);
    node->setRadius(radius);
    node->setPortalLayoutCrc(portalLayoutCrc);

    m_networkIdNodeMap->insert(std::make_pair(networkIdInt, node));     // a duplicate id keeps the first entry

    if (containedByNetworkIdInt == 0)
    {
        m_nodeList->push_back(node);
    }
    else
    {
        std::map<int, Node *>::iterator parent = m_networkIdNodeMap->find(containedByNetworkIdInt);
        if (parent == m_networkIdNodeMap->end())
        {
            // the original stops the process here; UtilityDiag::fatal throws, so do not leak the half-added node
            std::map<int, Node *>::iterator own = m_networkIdNodeMap->find(networkIdInt);
            if (own != m_networkIdNodeMap->end() && own->second == node)
                m_networkIdNodeMap->erase(own);
            delete node;
            UtilityDiag::fatal("WorldSnapshotReaderWriter::addObject: Contained object %d with unknown container %d!",
                               networkIdInt, containedByNetworkIdInt);
        }
        parent->second->addNode(node);
    }
}

int WorldSnapshotReaderWriter::getNumberOfNodes() const { return static_cast<int>(m_nodeList->size()); }
const WorldSnapshotReaderWriter::Node *WorldSnapshotReaderWriter::getNode(int nodeIndex) const { return (*m_nodeList)[static_cast<size_t>(nodeIndex)]; }

int WorldSnapshotReaderWriter::getTotalNumberOfNodes() const
{
    int total = 0;
    for (int i = 0; i < getNumberOfNodes(); ++i)
        total += getNode(i)->getTotalNumberOfNodes();
    return total;
}

int WorldSnapshotReaderWriter::getNumberOfObjectTemplateNames() const { return static_cast<int>(m_objectTemplateNameList->size()); }

const char *WorldSnapshotReaderWriter::getObjectTemplateName(int objectTemplateNameIndex) const
{
    return (*m_objectTemplateNameList)[static_cast<size_t>(objectTemplateNameIndex)].c_str();
}

WorldSnapshotReaderWriter::Node *WorldSnapshotReaderWriter::find(int networkIdInt)
{
    std::map<int, Node *>::const_iterator it = m_networkIdNodeMap->find(networkIdInt);
    if (it != m_networkIdNodeMap->end() && !it->second->isDeleted())
        return it->second;
    return 0;
}

const WorldSnapshotReaderWriter::Node *WorldSnapshotReaderWriter::find(int networkIdInt) const
{
    return const_cast<WorldSnapshotReaderWriter *>(this)->find(networkIdInt);
}

// the node is only marked; its map entry stays
void WorldSnapshotReaderWriter::removeNode(int networkIdInt)
{
    std::map<int, Node *>::iterator it = m_networkIdNodeMap->find(networkIdInt);
    if (it != m_networkIdNodeMap->end())
        it->second->setDeleted();
}

void WorldSnapshotReaderWriter::removeFromWorld()
{
    for (int i = 0; i < getNumberOfNodes(); ++i)
        getNode(i)->removeFromWorld();
}
