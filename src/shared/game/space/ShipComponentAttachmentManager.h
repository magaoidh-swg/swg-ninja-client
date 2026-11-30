// ShipComponentAttachmentManager.h -- which objects are attached to which hardpoints of a ship for every (chassis, component, slot), the hit
// range of a component and the extra (target only) hardpoints; loaded from datatables/space/ship_chassis_<chassis>.iff.
//
#ifndef SWG_SHARED_GAME_SPACE_SHIPCOMPONENTATTACHMENTMANAGER_H
#define SWG_SHARED_GAME_SPACE_SHIPCOMPONENTATTACHMENTMANAGER_H

#include "CrcStrings.h"
#include "Transceiver.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class ShipComponentAttachmentManager
{
public:
    class Messages
    {
    public:
        struct AttachmentsChanged
        {
            // chassisCrc, componentCrc, chassisSlotType
            typedef std::pair<uint32_t, std::pair<uint32_t, int> > Payload;
        };
    };

    typedef MessageDispatch::Transceiver<const Messages::AttachmentsChanged::Payload &, Messages::AttachmentsChanged> AttachmentsChangedTransceiver;
    static AttachmentsChangedTransceiver &getAttachmentsChangedTransceiver();

    typedef std::pair<uint32_t, PersistentCrcString> TemplateHardpointPair;
    typedef std::vector<TemplateHardpointPair> TemplateHardpointPairVector;
    typedef std::vector<PersistentCrcString> HardpointVector;

    // compiles a tab file into an iff data table (DataTableWriter::loadFromSpreadsheet + save)
    typedef bool (*TabCompiler)(const char *tabFileName, const char *iffFileName);
    static void setTabCompiler(TabCompiler compiler);

    static void install();
    static void remove();
    static void load();
    static bool save(const std::string &dsrcPath, const std::string &dataPath);
    static bool saveChassisInfo(const std::string &chassisName, const std::string &chassisFilenameTab, const std::string &chassisFilenameIff);

    static const TemplateHardpointPairVector &getAttachmentsForShip(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType);
    static bool getAttachmentsForShip(uint32_t chassisCrc, uint32_t componentCrc, const TemplateHardpointPairVector **thpVectors);
    static float getComponentHitRange(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType);
    static const HardpointVector &getExtraHardpointsForComponent(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType);

    // editor use only
    static void setAttachmentsForShip(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType, const TemplateHardpointPairVector &attachments);
    static const std::string &getAttachmentTemplatePrefix();
    static void updateComponentCrc(uint32_t oldComponentCrc, uint32_t newComponentCrc);
    static void updateChassisCrc(uint32_t oldChassisCrc, uint32_t newChassisCrc);
    static void copyAttachmentsForComponent(uint32_t oldComponentCrc, uint32_t newComponentCrc);
    static void copyAttachmentsForChassis(uint32_t oldChassisCrc, uint32_t newChassisCrc);

private:
    ShipComponentAttachmentManager();
};

#endif
