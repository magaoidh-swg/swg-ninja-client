// SaddleManager.h -- the client's mount saddle lookup tables and mount dressing.
//
// In the pre-CU client the three data tables
//     install(a, b, c)  "SaddleManager::install" (InstallTimer, profiling only) -> loadLogicalSaddleNameMapTableData(a),
//                                  loadSaddleAppearanceMapTableData(b), loadRiderPoseMapTableData(c), installed flag = 1,
//                                  ExitChain::add(remove, "SaddleManager")
// are loaded straight into three sorted std::vector<Entry *> and every lookup is an
// STLport equal_range over the sorted vector with a stack "Temporary" key entry:
//     logical saddle map    (entries 0x24 bytes)   columns sat_or_skt_name, logical_saddle_name       sorted by name
//     saddle appearance map (entries 0x38 bytes)   columns logical_saddle_name, saddle_capacity, saddle_appearance_name, client_data_filename
//                                                  sorted by (logical name, capacity)
//     rider pose map        (entries 0x28 bytes)   columns saddle_appearance_name, seat_index, rider_pose
//                                                  sorted by (saddle appearance name, seat index)
// The saddle appearance entry is keyed by (logical saddle name, SEATING CAPACITY) and
// the appearance / client data lookups take the capacity; the logical map reads "sat_or_skt_name"; there is no passenger/driver seat code (addRiderSaddleToMount
// always uses the capacity-1 saddle).  The sort is the STLport introsort (StlportSort.h): the order of entries with EQUAL keys decides which of them the
// equal_range lookups return, so the exact algorithm is reproduced.
//
// Mount dressing (needs the object layer, goes through SaddleExternals for HardpointObject / VehicleHoverDynamicsClient):
//     getSaddleAppearanceNameForMount  getRiderPoseNameForMount  addDressingToMount (createAndWearWearable)
//     addRiderSaddleToMount (createAndAttachAppearance)  getSaddleObjectFromMount (const overload)
// Static data: "saddle" (ConstCharCrcString), "lookup/mnt_wr_default_covering" (ConstCharCrcString).
#ifndef SWG_CLIENT_GAME_MOUNT_SADDLEMANAGER_H
#define SWG_CLIENT_GAME_MOUNT_SADDLEMANAGER_H

#include "CrcStrings.h"
#include "Object.h"

class CreatureObject;

namespace SaddleManagerNamespace
{
    // vtable: [0] dtor [1] getAppearanceTemplateName [2] getLogicalSaddleName  (size 0x24 in the persistent form)
    class LogicalSaddleMapEntry
    {
    public:
        virtual ~LogicalSaddleMapEntry();
        virtual const CrcString &getAppearanceTemplateName() const = 0;
        virtual const CrcString *getLogicalSaddleName() const = 0;
    protected:
        LogicalSaddleMapEntry();
    private:
        LogicalSaddleMapEntry(const LogicalSaddleMapEntry &);
        LogicalSaddleMapEntry &operator=(const LogicalSaddleMapEntry &);
    };

    // vtable; +4 PersistentCrcString m_mountAppearanceTemplateName, +0x14 PersistentCrcString m_logicalSaddleName
    class PersistentLogicalSaddleMapEntry : public LogicalSaddleMapEntry
    {
    public:
        PersistentLogicalSaddleMapEntry(const char *mountAppearanceTemplateName, const char *logicalSaddleName);
        virtual ~PersistentLogicalSaddleMapEntry();
        virtual const CrcString &getAppearanceTemplateName() const;             // lea eax,[ecx+4]
        virtual const CrcString *getLogicalSaddleName() const;                  // lea eax,[ecx+0x14]
    private:
        PersistentLogicalSaddleMapEntry();
        PersistentCrcString m_mountAppearanceTemplateName;   // +4
        PersistentCrcString m_logicalSaddleName;             // +0x14
    };

    // vtable; +4 CrcString const * (the lookup key, a stack object)
    class TemporaryLogicalSaddleMapEntry : public LogicalSaddleMapEntry
    {
    public:
        explicit TemporaryLogicalSaddleMapEntry(const CrcString &mountAppearanceTemplateName);
        virtual ~TemporaryLogicalSaddleMapEntry();
        virtual const CrcString &getAppearanceTemplateName() const;             // mov eax,[ecx+4]
        virtual const CrcString *getLogicalSaddleName() const;
    private:
        const CrcString &m_mountAppearanceTemplateName;      // +4
    };

    // vtable: [0] dtor [1] getLogicalSaddleName [2] getSeatingCapacity [3] getSaddleAppearanceName [4] getClientDataFilename
    class SaddleAppearanceMapEntry
    {
    public:
        virtual ~SaddleAppearanceMapEntry();
        virtual const CrcString &getLogicalSaddleName() const = 0;
        virtual int getSeatingCapacity() const = 0;
        virtual const CrcString *getSaddleAppearanceName() const = 0;
        virtual const CrcString *getClientDataFilename() const = 0;
    protected:
        SaddleAppearanceMapEntry();
    private:
        SaddleAppearanceMapEntry(const SaddleAppearanceMapEntry &);
        SaddleAppearanceMapEntry &operator=(const SaddleAppearanceMapEntry &);
    };

    // vtable; +4 logical name, +0x14 int capacity, +0x18 saddle appearance name, +0x28 client data filename (size 0x38)
    class PersistentSaddleAppearanceMapEntry : public SaddleAppearanceMapEntry
    {
    public:
        PersistentSaddleAppearanceMapEntry(const char *logicalSaddleName, int seatingCapacity, const char *saddleAppearanceName, const char *clientDataFilename);
        virtual ~PersistentSaddleAppearanceMapEntry();
        virtual const CrcString &getLogicalSaddleName() const;                  // lea eax,[ecx+4]
        virtual int getSeatingCapacity() const;                                 // mov eax,[ecx+0x14]
        virtual const CrcString *getSaddleAppearanceName() const;               // lea eax,[ecx+0x18]
        virtual const CrcString *getClientDataFilename() const;                 // lea eax,[ecx+0x28]
    private:
        PersistentSaddleAppearanceMapEntry();
        PersistentCrcString m_logicalSaddleName;             // +4
        int m_seatingCapacity;                               // +0x14
        PersistentCrcString m_saddleAppearanceName;          // +0x18
        PersistentCrcString m_clientDataFilename;            // +0x28
    };

    // vtable; +4 CrcString const * logical name, +8 int capacity
    class TemporarySaddleAppearanceMapEntry : public SaddleAppearanceMapEntry
    {
    public:
        TemporarySaddleAppearanceMapEntry(const CrcString &logicalSaddleName, int seatingCapacity);
        virtual ~TemporarySaddleAppearanceMapEntry();
        virtual const CrcString &getLogicalSaddleName() const;
        virtual int getSeatingCapacity() const;
        virtual const CrcString *getSaddleAppearanceName() const;
        virtual const CrcString *getClientDataFilename() const;
    private:
        const CrcString &m_logicalSaddleName;                // +4
        int m_seatingCapacity;                               // +8
    };

    // vtable: [0] dtor [1] getSaddleAppearanceName [2] getRiderSeatIndex [3] getRiderPoseName
    class RiderPoseMapEntry
    {
    public:
        virtual ~RiderPoseMapEntry();
        virtual const CrcString &getSaddleAppearanceName() const = 0;
        virtual int getRiderSeatIndex() const = 0;
        virtual const CrcString *getRiderPoseName() const = 0;
    protected:
        RiderPoseMapEntry();
    private:
        RiderPoseMapEntry(const RiderPoseMapEntry &);
        RiderPoseMapEntry &operator=(const RiderPoseMapEntry &);
    };

    // vtable; +4 saddle appearance name, +0x14 int seat index, +0x18 rider pose name (size 0x28)
    class PersistentRiderPoseMapEntry : public RiderPoseMapEntry
    {
    public:
        PersistentRiderPoseMapEntry(const char *saddleAppearanceName, int riderSeatIndex, const char *riderPoseName);
        virtual ~PersistentRiderPoseMapEntry();
        virtual const CrcString &getSaddleAppearanceName() const;
        virtual int getRiderSeatIndex() const;
        virtual const CrcString *getRiderPoseName() const;
    private:
        PersistentRiderPoseMapEntry();
        PersistentCrcString m_saddleAppearanceName;          // +4
        int m_riderSeatIndex;                                // +0x14
        PersistentCrcString m_riderPoseName;                 // +0x18
    };

    // vtable; +4 CrcString const * saddle appearance name, +8 int seat index
    class TemporaryRiderPoseMapEntry : public RiderPoseMapEntry
    {
    public:
        TemporaryRiderPoseMapEntry(const CrcString &saddleAppearanceName, int riderSeatIndex);
        virtual ~TemporaryRiderPoseMapEntry();
        virtual const CrcString &getSaddleAppearanceName() const;
        virtual int getRiderSeatIndex() const;
        virtual const CrcString *getRiderPoseName() const;
    private:
        const CrcString &m_saddleAppearanceName;             // +4
        int m_riderSeatIndex;                                // +8
    };

    // an Object (0xa0 bytes) that overrides slot 15 scheduleForAlter (it forwards to scheduleForAlter_scheduleTopmostWorldParent)
    // and adds no data; created by createAndAttachAppearance when the hardpoint name is empty (vehicles).  Deleting destructor.
    class SaddleNonHardpointObject : public Object
    {
    public:
        SaddleNonHardpointObject();                                             // vptr
        virtual void scheduleForAlter();
    private:
        SaddleNonHardpointObject(const SaddleNonHardpointObject &);
        SaddleNonHardpointObject &operator=(const SaddleNonHardpointObject &);
    };
}

class SaddleManager
{
public:
    // loads the three tables (each is opened with DataTableManager::getTable(.., true), Fatal "SaddleManager: failed to open data file [%s]." when missing
    // Fatal "failed to find column name [%s] in file [%s]." for a missing column, closed afterwards) and sorts them.
    static void install(const char *logicalSaddleNameMapFile, const char *saddleAppearanceMapFile, const char *riderPoseMapFile);
    static void remove();
    static bool isInstalled();

    // ---- the table lookups (equal_range over the sorted vectors; the FIRST entry of the equal range wins) ------------------------------------------------------
    static const CrcString *getLogicalSaddleNameForMountAppearance(const CrcString &mountAppearanceTemplateName);
    static const CrcString *getSaddleAppearanceForLogicalSaddleName(const CrcString &logicalSaddleName, int seatingCapacity);
    static const CrcString *getClientDataFilenameForLogicalSaddleName(const CrcString &logicalSaddleName, int seatingCapacity);
    static const CrcString *getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(const CrcString &saddleAppearanceName, int riderSeatIndex);

    // ---- mounts --------------------------------------------------------------------------------------------------------------------------------------------
    // the saddle appearance name for a mount (first by the mount appearance template name, then by the primary skeleton template name of a
    // SkeletalAppearanceTemplate) and seating capacity; also copies the client data filename of the entry into `clientDataFilename`.  NULL when the mount has no
    // appearance / appearance template or no table row.
    static const CrcString *getSaddleAppearanceNameForMount(const CreatureObject &mount, int seatingCapacity, CrcString &clientDataFilename);
    // the rider pose for a seat of the mount (NULL when the mount has no saddle appearance or the table has no pose)
    static const CrcString *getRiderPoseNameForMountSeatingCapacityAndSeatIndex(const CreatureObject &mount, int seatingCapacity, int riderSeatIndex);
    // wears the covering wearable mapped for the mount appearance (lookup/mnt_wr_default_covering) on the mount's SkeletalAppearance2
    static void addDressingToMount(CreatureObject &mount);
    // creates and attaches the saddle appearance (capacity 1) to the mount; vehicles (GOT_vehicle) get an empty hardpoint name (SaddleNonHardpointObject)
    // hover vehicles (GOT_vehicle_hover 0x10001) get hover dynamics, an extent delegate and the mount's customization data
    static Object *addRiderSaddleToMount(CreatureObject &mount);
    static Object *getSaddleObjectFromMount(Object &mount);
    static const Object *getSaddleObjectFromMount(const Object &mount);

    // ---- test / diagnostic access to the tables (reconstruction additions, not in the original) -------------------------------------------------------------------
    static int getLogicalSaddleEntryCount();
    static const SaddleManagerNamespace::LogicalSaddleMapEntry *getLogicalSaddleEntry(int index);
    static int getSaddleAppearanceEntryCount();
    static const SaddleManagerNamespace::SaddleAppearanceMapEntry *getSaddleAppearanceEntry(int index);
    static int getRiderPoseEntryCount();
    static const SaddleManagerNamespace::RiderPoseMapEntry *getRiderPoseEntry(int index);

    // the static names and the hardpoint names used by the mount code
    static const CrcString &getSaddleHardpointName();                          // "saddle"
    static const CrcString &getDefaultCoveringLogicalAppearanceName();         // "lookup/mnt_wr_default_covering"

private:
    SaddleManager();
};

#if defined(_M_IX86)
static_assert(sizeof(SaddleManagerNamespace::PersistentLogicalSaddleMapEntry) == 0x24, "logical saddle entry is 0x24 bytes (operator new(0x24))");
static_assert(sizeof(SaddleManagerNamespace::PersistentSaddleAppearanceMapEntry) == 0x38, "saddle appearance entry is 0x38 bytes (operator new(0x38))");
static_assert(sizeof(SaddleManagerNamespace::PersistentRiderPoseMapEntry) == 0x28, "rider pose entry is 0x28 bytes (operator new(0x28))");
static_assert(sizeof(SaddleManagerNamespace::TemporaryLogicalSaddleMapEntry) == 8, "temporary logical entry: vptr + reference");
static_assert(sizeof(SaddleManagerNamespace::TemporarySaddleAppearanceMapEntry) == 0xc, "temporary saddle appearance entry: vptr + reference + capacity");
static_assert(sizeof(SaddleManagerNamespace::TemporaryRiderPoseMapEntry) == 0xc, "temporary rider pose entry: vptr + reference + seat index");
static_assert(sizeof(SaddleManagerNamespace::SaddleNonHardpointObject) == 0xa0, "SaddleNonHardpointObject adds no data to Object (operator new(0xa0))");
#endif

#endif
