// AttachmentData.cpp -- see AttachmentData.h.
#include "AttachmentData.h"

#include "Fatal.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "WaypointData.h"

AttachmentData::AttachmentData() : m_type(T_none), m_waypoint(nullptr), m_valid(false) {}

AttachmentData::AttachmentData(const AttachmentData &rhs) : m_type(rhs.m_type), m_waypoint(nullptr), m_valid(rhs.m_valid)
{
    if (rhs.m_waypoint)
        m_waypoint = new WaypointDataBase(*rhs.m_waypoint);
}

AttachmentData::~AttachmentData() { clear(); }

AttachmentData &AttachmentData::operator=(const AttachmentData &rhs)
{
    if (this != &rhs)
    {
        clear();
        m_type = rhs.m_type;
        m_valid = rhs.m_valid;
        if (rhs.m_waypoint)
            m_waypoint = new WaypointDataBase(*rhs.m_waypoint);
    }
    return *this;
}

bool AttachmentData::set(const OutOfBandBase &base)
{
    const unsigned char type = base.getTypeId();
    if (type != OutOfBandPackager::OT_waypointData)
    {
        Warning("AttachmentData::set Unhandled oob type %d, possible memleak", static_cast<int>(type));
        return m_valid;
    }
    const OutOfBand<WaypointDataBase> *const oob = dynamic_cast<const OutOfBand<WaypointDataBase> *>(&base);
    m_waypoint = oob ? const_cast<WaypointDataBase *>(oob->getObject()) : nullptr;
    m_valid = true;
    m_type = T_waypoint;
    return m_valid;
}

void AttachmentData::clear()
{
    m_valid = false;
    delete m_waypoint;
    m_waypoint = nullptr;
    m_type = T_none;
}
