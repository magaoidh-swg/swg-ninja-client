// StructureFootprint.cpp -- see StructureFootprint.h.
#include "StructureFootprint.h"

#include "Iff.h"
#include "IffSource.h"

#include <string>

namespace
{
    const Tag TAG_FOOT_ = TAG_STR("FOOT");
    const Tag TAG_0000_ = TAG_STR("0000");
    const Tag TAG_INFO_ = TAG_STR("INFO");
    const Tag TAG_PRNT_ = TAG_STR("PRNT");
}

// a 1 x 1 footprint holding one structure cell (operator new[4], value 2)
StructureFootprint::StructureFootprint()
    : m_width(1),
      m_height(1),
      m_pivotX(0),
      m_pivotZ(0),
      m_data(new LotType[1]),
      m_hardReservationTolerance(1.0f),
      m_structureReservationTolerance(1.0f),
      m_numberOfReservations(1),
      m_numberOfHardReservations(0),
      m_numberOfStructureReservations(1)
{
    m_data[0] = LT_structure;
}

StructureFootprint::~StructureFootprint()
{
    delete[] m_data;
    m_data = 0;
}

bool StructureFootprint::load(const char *const filename)
{
    delete[] m_data;
    m_data = 0;

    Iff iff;
    if (!IffSource::open(filename, iff, true))   // Iff::open(name, true): optional
        return false;
    load(iff);
    return true;
}

// the release code indexes m_data[m_width * z + x] without a range test
LotType StructureFootprint::getLotType(const int x, const int z) const
{
    if (!m_data || x < 0 || x >= m_width || z < 0 || z >= m_height)
        return LT_illegal;
    return m_data[m_width * z + x];
}

void StructureFootprint::getBorder(const int x, const int z, bool &top, bool &bottom, bool &left, bool &right) const
{
    top = false;
    bottom = false;
    left = false;
    right = false;

    if (getLotType(x, z) != LT_structure)
        return;

    top = !(z >= 1 && getLotType(x, z - 1) == LT_structure);
    bottom = !(z < m_height - 1 && getLotType(x, z + 1) == LT_structure);
    left = !(x >= 1 && getLotType(x - 1, z) == LT_structure);
    right = !(x < m_width - 1 && getLotType(x + 1, z) == LT_structure);
}

// enterForm FOOT, version 0000, exitForm.
void StructureFootprint::load(Iff &iff)
{
    if (!iff.enterForm(TAG_FOOT_))
        return;

    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000_)
        load_0000(iff);

    iff.exitForm();
}

void StructureFootprint::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000_);

    // The original enters INFO and PRNT with the silent enterChunk (a mismatch reads whatever follows).  This version stops at a file without INFO, and skips
    // blocks it does not know between INFO and PRNT (footprint/building/player/shared_player_mustafar_house_lg.sfp carries the newer DATA chunk, the box test
    // rectangle of later clients, which the 0.0.119.798 loader cannot parse).
    if (!iff.enterChunk(TAG_INFO_))
    {
        iff.exitForm();
        return;
    }
    m_width = iff.read_int32();
    m_height = iff.read_int32();
    m_pivotX = iff.read_int32();
    m_pivotZ = iff.read_int32();
    m_hardReservationTolerance = iff.read_float();
    m_structureReservationTolerance = iff.read_float();
    iff.exitChunk();

    while (!iff.atEndOfForm() && iff.getCurrentName() != TAG_PRNT_)
    {
        if (iff.isCurrentForm())
        {
            iff.enterForm();
            iff.exitForm();
        }
        else
        {
            iff.enterChunk();
            iff.exitChunk();
        }
    }

    std::string footprint;
    if (iff.enterChunk(TAG_PRNT_))
    {
        for (int i = 0; i < m_height; ++i)
            footprint += iff.read_string();   // the NUL terminated row
        iff.exitChunk();
    }

    const int n = m_width * m_height;
    m_data = new LotType[n > 0 ? static_cast<size_t>(n) : 1];
    m_numberOfReservations = 0;
    m_numberOfHardReservations = 0;
    m_numberOfStructureReservations = 0;
    for (int i = 0; i < n; ++i)
    {
        const char c = static_cast<size_t>(i) < footprint.size() ? footprint[static_cast<size_t>(i)] : '\0';
        switch (c)
        {
        case '.':
            m_data[i] = LT_nothing;
            break;
        case 'F':
        case 'f':
            m_data[i] = LT_structure;
            ++m_numberOfReservations;
            ++m_numberOfStructureReservations;
            break;
        default:   // 'H', 'h' and any other character
            m_data[i] = LT_hard;
            ++m_numberOfReservations;
            ++m_numberOfHardReservations;
            break;
        }
    }

    iff.exitForm();
}
