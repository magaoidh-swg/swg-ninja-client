// DPVS.h -- the public C++ interface of the third-party Hybrid dPVS library (dpvs.dll) as the client uses it.
//
// This header declares ONLY what the executable uses (46 imported entry points, plus the Services / Commander virtual interfaces the exe
// derives from) so that the compiler produces exactly the decorated names the original dpvs.dll exports.  The library is bound at link
// time through an import library generated from dpvs_exports.def and delay-loaded (CMakeLists.txt), so a process can load dpvs.dll from
// the client directory before the first call.
#ifndef SWG_CLIENT_GRAPHICS_DPVS_DPVS_H
#define SWG_CLIENT_GRAPHICS_DPVS_DPVS_H

namespace DPVS
{
    class Vector3  { public: float x, y, z; };
    class Vector3i { public: int i, j, k; };
    class Matrix4x4 { public: float m[4][4]; };                    // library matrix format 1: translation in column 3 (m[0..2][3])

    struct Frustum                                                  // 'U' in the mangled names: struct
    {
        Frustum();                                                  // ??0Frustum@DPVS@@QAE@XZ (imported)
        float left, right, top, bottom, zNear, zFar;                // exe: near-plane left/right/top/bottom, near z, far z
        int   type;                                                 // the exe stores 0 (perspective)
    };

    struct LibraryDefs
    {
        enum MatrixFormat { MATRIX_FORMAT_0 = 0, MATRIX_FORMAT_1 = 1 };              // the exe passes 1
        enum InfoString { INFO_0, INFO_1, INFO_2, INFO_3, INFO_4, INFO_5 };           // reads indices 0..5

        // The application services DPVS calls back into (allocation, errors, time, mutex).  The library's own base implementation is
        // imported (ctor, dtor, getTime); the exe's RenderWorldServices overrides dtor, error, allocateMemory, releaseMemory, enter/leave.
        class Services
        {
        public:
            Services();                                             // ??0Services@LibraryDefs@DPVS@@QAE@XZ
            virtual ~Services();                                    // slot 0
            virtual void  error(const char *message);               // slot 1
            virtual void *allocateMemory(unsigned int size);        // slot 2
            virtual void  releaseMemory(void *memory);              // slot 3
            virtual float getTime();                                // slot 4
            virtual void  enterMutex();                             // slot 5
            virtual void  leaveMutex();                             // slot 6
        };
    };

    class Library
    {
    public:
        static void init(LibraryDefs::MatrixFormat matrixFormat, LibraryDefs::Services *services);
        static void exit();
        static const char *getInfoString(LibraryDefs::InfoString which);
    };

    class Cell;
    class Model;
    class Object;
    class Commander;

    class ReferenceCount
    {
    public:
        void  addReference();
        bool  release() const;
        void  autoRelease();
        void  setUserPointer(void *p);
        void *getUserPointer() const;
    };

    class Model : public ReferenceCount
    {
    public:
        enum Property { PROPERTY_0, PROPERTY_1 };                   // the exe sets property 1
        void set(Property property, bool value);
    };

    class SphereModel : public Model { public: static SphereModel *create(const Vector3 &center, float radius); };
    class OBBModel    : public Model { public: static OBBModel *create(const Vector3 &min, const Vector3 &max); };
    class MeshModel   : public Model
    {
    public:
        static MeshModel *create(const Vector3 *vertices, const Vector3i *triangles, int vertexCount, int triangleCount, bool backfaceCulling);
    };

    class Cell : public ReferenceCount
    {
    public:
        enum Property { PROPERTY_0, PROPERTY_1 };                   // the exe sets property 1
        static Cell *create();
        void set(Property property, bool value);
        void setCellToWorldMatrix(const Matrix4x4 &matrix);
    };

    class Object : public ReferenceCount
    {
    public:
        // values used by the exe: 0 (set false to hide / test), 1, 3, 4, 6, 7, 9
        enum Property { PROPERTY_0, PROPERTY_1, PROPERTY_2, PROPERTY_3, PROPERTY_4, PROPERTY_5, PROPERTY_6, PROPERTY_7, PROPERTY_8, PROPERTY_9 };
        static Object *create(Model *model);
        void  set(Property property, bool value);
        bool  test(Property property) const;
        void  setTestModel(Model *model);
        void  setWriteModel(Model *model);
        void  setVisibilityParent(Object *parent);
        void  setCell(Cell *cell);
        Cell *getCell() const;
        void  setObjectToCellMatrix(const Matrix4x4 &matrix);
    };

    class RegionOfInfluence : public Object { public: static RegionOfInfluence *create(Model *model); };
    class PhysicalPortal    : public Object
    {
    public:
        static PhysicalPortal *create(Model *model, Cell *targetCell);
        Cell *getTargetCell() const;
    };

    class Camera : public ReferenceCount
    {
    public:
        static Camera *create();
        void setPixelCenter(float x, float y);
        void setObjectMinimumCoverage(float a, float b, float c);
        void setParameters(int width, int height, unsigned int flags, float pixelAspectX, float pixelAspectY);
        void setFrustum(const Frustum &frustum);
        void setCameraToCellMatrix(const Matrix4x4 &matrix);
        void setCell(Cell *cell);
        void resolveVisibility(Commander *commander, int a, float b) const;
    };

    class Commander
    {
    public:
        class Viewer
        {
        public:
            void getScissor(int &x0, int &y0, int &x1, int &y1) const;
        };
        class Instance
        {
        public:
            Object *getObject() const;
        };

        virtual ~Commander();                                       // slot 0
        virtual void command(int what) = 0;                         // slot 1 (exe handler); pure in the library
    protected:
        Commander();
        const Viewer *getViewer() const;
        const Instance *getInstance() const;
        Cell *getCell() const;
    private:
        void *m_implementation;                                     // +4, owned by the library
    };
}

#endif
