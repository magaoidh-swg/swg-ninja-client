// StructureFootprint.h -- the lot grid (.sfp file, FORM FOOT/0000) a structure reserves: width x height cells of LotType, a pivot cell and the height tolerances.
//
#ifndef SWG_SHARED_LOTMANAGER_STRUCTUREFOOTPRINT_H
#define SWG_SHARED_LOTMANAGER_STRUCTUREFOOTPRINT_H

#include "LotType.h"

class Iff;

class StructureFootprint
{
public:
    StructureFootprint();
    ~StructureFootprint();

    // false (and an empty grid, data == NULL) when the file does not exist; the default 1 x 1 footprint is replaced
    bool load(const char *filename);

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    int getPivotX() const { return m_pivotX; }
    int getPivotZ() const { return m_pivotZ; }
    LotType getLotType(int x, int z) const;
    float getHardReservationTolerance() const { return m_hardReservationTolerance; }
    float getStructureReservationTolerance() const { return m_structureReservationTolerance; }
    int getNumberOfReservations() const { return m_numberOfReservations; }
    int getNumberOfHardReservations() const { return m_numberOfHardReservations; }
    int getNumberOfStructureReservations() const { return m_numberOfStructureReservations; }
    void getBorder(int x, int z, bool &top, bool &bottom, bool &left, bool &right) const;

    void load(Iff &iff);

private:
    StructureFootprint(const StructureFootprint &);
    StructureFootprint &operator=(const StructureFootprint &);

    void load_0000(Iff &iff);

    int m_width;
    int m_height;
    int m_pivotX;
    int m_pivotZ;
    LotType *m_data;
    float m_hardReservationTolerance;
    float m_structureReservationTolerance;
    int m_numberOfReservations;
    int m_numberOfHardReservations;
    int m_numberOfStructureReservations;
};

#endif
