// AttachmentData.h -- one attachment of a mail (the pre-CU client only knows waypoints).
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_ATTACHMENTDATA_H
#define SWG_CLIENT_CUIGAME_MANAGERS_ATTACHMENTDATA_H

class OutOfBandBase;
class WaypointDataBase;

class AttachmentData
{
public:
    enum Type
    {
        T_none,
        T_waypoint,
        T_numTypes
    };

    AttachmentData();
    AttachmentData(const AttachmentData &rhs);
    ~AttachmentData();
    AttachmentData &operator=(const AttachmentData &rhs);

    Type getType() const { return m_type; }
    const WaypointDataBase *getWaypointData() const { return m_waypoint; }
    bool isValid() const { return m_valid; }

    bool set(const OutOfBandBase &base);
    void clear();

private:
    Type m_type;
    WaypointDataBase *m_waypoint;
    bool m_valid;
};

#endif
