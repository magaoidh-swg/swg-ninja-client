// ImageDesignerMessages.cpp -- see ImageDesignerMessages.h.
#include "ImageDesignerMessages.h"

#include "WorldControllerMessages.h"

namespace ImageDesignerMessages
{
    ChangeReceivedTransceiver &changeReceived()
    {
        static ChangeReceivedTransceiver s_transceiver;
        return s_transceiver;
    }

    CancelReceivedTransceiver &cancelReceived()
    {
        static CancelReceivedTransceiver s_transceiver;
        return s_transceiver;
    }

    void handleImageDesignChangeMessage(ImageDesignChangeFields const &message)
    {
        SharedImageDesignerManagerSession const session(message);
        changeReceived().emitMessage(session);
    }

    void handleImageDesignRejectMessage(ImageDesignChangeFields const &message)
    {
        SharedImageDesignerManagerSession const session(message);
        cancelReceived().emitMessage(session);
    }

    std::shared_ptr<ControllerMessageData> makeWireData(ImageDesignChangeFields const &fields, int messageId)
    {
        std::shared_ptr<WorldControllerPayload::ImageDesignChangeData> data(new WorldControllerPayload::ImageDesignChangeData(messageId));
        data->designerId = fields.designerId.getValue();
        data->recipientId = fields.recipientId.getValue();
        data->terminalId = fields.terminalId.getValue();
        data->newHairSet = fields.newHairSet;
        data->newHairAsset = fields.newHairAsset;
        data->hairCustomizationData = fields.hairCustomizationData;
        data->designType = fields.designType;
        data->startingTime = fields.startingTime;
        data->designerRequiredCredits = fields.designerRequiredCredits;
        data->recipientPaidCredits = fields.recipientPaidCredits;
        data->accepted = fields.accepted;
        data->origin = fields.origin;
        data->unknownFlag = fields.statMigration;
        data->bodySkillMod = fields.bodySkillMod;
        data->faceSkillMod = fields.faceSkillMod;
        data->markingsSkillMod = fields.markingsSkillMod;
        data->hairSkillMod = fields.hairSkillMod;
        data->morphParameterChanges = fields.morphParameterChanges;
        data->indexParameterChanges.clear();
        for (std::map<std::string, int>::const_iterator i = fields.indexParameterChanges.begin(); i != fields.indexParameterChanges.end(); ++i)
            data->indexParameterChanges[i->first] = i->second;
        data->holoEmote = fields.holoEmote;
        return data;
    }

    ImageDesignChangeFields fieldsFromWire(WorldControllerPayload::ImageDesignChangeData const &data)
    {
        ImageDesignChangeFields fields;
        fields.designerId = NetworkId(data.designerId);
        fields.recipientId = NetworkId(data.recipientId);
        fields.terminalId = NetworkId(data.terminalId);
        fields.newHairSet = data.newHairSet;
        fields.newHairAsset = data.newHairAsset;
        fields.hairCustomizationData = data.hairCustomizationData;
        fields.designType = data.designType;
        fields.startingTime = data.startingTime;
        fields.designerRequiredCredits = data.designerRequiredCredits;
        fields.recipientPaidCredits = data.recipientPaidCredits;
        fields.accepted = data.accepted;
        fields.origin = data.origin;
        fields.statMigration = data.unknownFlag;
        fields.morphParameterChanges = data.morphParameterChanges;
        for (std::map<std::string, int32_t>::const_iterator i = data.indexParameterChanges.begin(); i != data.indexParameterChanges.end(); ++i)
            fields.indexParameterChanges[i->first] = i->second;
        fields.holoEmote = data.holoEmote;
        fields.bodySkillMod = data.bodySkillMod;
        fields.faceSkillMod = data.faceSkillMod;
        fields.markingsSkillMod = data.markingsSkillMod;
        fields.hairSkillMod = data.hairSkillMod;
        return fields;
    }
}
