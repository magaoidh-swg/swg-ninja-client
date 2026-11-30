// CellObject.h -- one cell (room) of a building: a ClientObject that carries a CellProperty, receives its cell number from the server (SCLT baseline) and
// hooks itself into the portal property of its building when the baselines end.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CELLOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_CELLOBJECT_H

#include "ClientObject.h"

#include "IndexedTriangleList.h"
#include "Vector.h"

#include <vector>

class CellObject : public ClientObject
{
public:
    explicit CellObject(const SharedObjectTemplate *newTemplate);
    virtual ~CellObject();

    virtual void endBaselines();

    int getCellNumber() const { return m_cellNumber.get(); }
    // the cell number store of the cell object factories (and the snapshot creation): if (cell != m_cellNumber) m_cellNumber.set(cell), the virtual set
    // (AutoDeltaVariable<int> slot 7, +0x1c) that the original calls inline
    void setCell(int cellIndex);
    bool isPublic() const { return m_isPublic; }
    // UpdateCellPermissionMessage (GroundScene) stores the flag that CellProperty's access allowed hook (Game::isCellAccessAllowed) reads
    void setAccessAllowed(bool allowed) { m_isPublic = allowed; }
    // the floor data built by endBaselines (NULL / empty when the cell has no floor mesh)
    const IndexedTriangleList *getFloorTriangles() const { return m_floorTriangles; }
    const std::vector<Vector> *getFloorFreeEdges() const { return m_floorFreeEdges; }
    const std::vector<Vector> *getExitPortalEdges() const { return m_exitPortalEdges; }

    // IndexedTriangleList::addIndexedTriangleList with the default, non merging, list: appends the vertices and the vertex indices (the indices
    // are renumbered to the new vertex positions).  Exposed for the tests.
    static void appendTriangles(IndexedTriangleList &list, const Vector *vertices, size_t vertexCount, const int *indices, size_t indexCount);

private:
    CellObject(const CellObject &);
    CellObject &operator=(const CellObject &);

    void createLights();                    // the light part
    void buildFloorData();                  // the floor part
    void buildExitPortalEdges();            // the portal part
    void applyEnvironment();                // the environment (fog) part

    Archive::AutoDeltaVariable<int> m_cellNumber;          // +0x288
    bool m_isPublic;                                        // +0x29c
    IndexedTriangleList *m_floorTriangles;                 // +0x2a0
    std::vector<Vector> *m_floorFreeEdges;                 // +0x2a4
    std::vector<Vector> *m_exitPortalEdges;                // +0x2a8
};

#endif
