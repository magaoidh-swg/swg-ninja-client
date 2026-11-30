// BoxExtent.h -- axis aligned box extent (FORM EXBX).
#ifndef SWG_SHARED_COLLISION_BOXEXTENT_H
#define SWG_SHARED_COLLISION_BOXEXTENT_H

#include "Extent.h"

class BoxExtent : public Extent
{
public:
    BoxExtent();
    explicit BoxExtent(const AxialBox &box);
    BoxExtent(const Vector &min, const Vector &max, const Sphere &sphere);
    virtual ~BoxExtent();

    static Extent *create(Iff &iff);
    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    virtual void load(Iff &iff);
    virtual void write(Iff &iff) const;                               // UNIMPLEMENTED: the Iff is read-only
    virtual bool contains(const Vector &vector) const;
    virtual bool contains(const Vector &begin, const Vector &end) const;
    virtual Range rangedIntersect(const Line3d &line) const;
    virtual Range rangedIntersect(const Ray3d &ray) const;
    virtual Range rangedIntersect(const Segment3d &segment) const;
    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const;
    virtual BaseExtent *clone() const;
    virtual void copy(const BaseExtent *source);
    virtual void transform(const BaseExtent *source, const Transform &tform, float scale);
    virtual AxialBox getBoundingBox() const;
    virtual Sphere getBoundingSphere() const;

    void setNegative();
    void updateMinAndMax(const Vector &vector);
    void calculateCenterAndRadius();
    void grow(const BoxExtent &other);
    void grow(const Vector &vector, bool recompute = true);
    void setBox(const AxialBox &box);
    void setBoxKeepSphere(const AxialBox &box) { m_box = box; }   // raw write of the box fields (+0x1c..+0x30) without calculateCenterAndRadius (SkeletalAppearance2 write them like this)
    const AxialBox &getBox() const { return m_box; }
    const Vector &getMin() const { return m_box.getMin(); }
    const Vector &getMax() const { return m_box.getMax(); }
    float getRight() const { return m_box.getMax().x; }
    float getTop() const { return m_box.getMax().y; }
    float getFront() const { return m_box.getMax().z; }
    float getLeft() const { return m_box.getMin().x; }
    float getBottom() const { return m_box.getMin().y; }
    float getBack() const { return m_box.getMin().z; }

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void loadBox(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

private:
    AxialBox m_box;

    BoxExtent(const BoxExtent &);
    BoxExtent &operator=(const BoxExtent &);
};

#endif
