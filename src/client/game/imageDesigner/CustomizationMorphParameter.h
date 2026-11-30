// character creation / image designer customization UI, bound to one or two RangedIntCustomizationVariables of a CustomizationData, or to the creature scale.
//
#ifndef SWG_CLIENT_GAME_IMAGEDESIGNER_CUSTOMIZATIONMORPHPARAMETER_H
#define SWG_CLIENT_GAME_IMAGEDESIGNER_CUSTOMIZATIONMORPHPARAMETER_H

#include "CustomizationManager.h"
#include "NetworkId.h"
#include "Transceiver.h"
#include "Unicode.h"

#include <string>
#include <utility>

class CustomizationData;
class Object;
class RangedIntCustomizationVariable;
class SharedObjectTemplate;

class CustomizationMorphParameter
{
public:
    struct Messages
    {
        // sent by update() on a scale parameter: (network id of the object, the unclamped slider value 0 .. 1)
        struct ScaleFactorChanged
        {
            typedef std::pair<NetworkId, float> Payload;
        };
    };
    typedef MessageDispatch::Transceiver<Messages::ScaleFactorChanged::Payload const &, Messages::ScaleFactorChanged> ScaleFactorChangedTransceiver;

    // Empty value for UI containers/tests; the original constructor below supplies the real defaults.
    CustomizationMorphParameter();
    CustomizationMorphParameter(CustomizationData &cdata, CustomizationManager::Customization const &data);

    void debugPrint(std::string &result) const;
    void computeDefaults(Object const &obj, SharedObjectTemplate const *tmpl);
    void update(Object const &obj, float value);
    bool incrementTarget(Object const &obj, float increment);
    void resetDefaults(Object const &obj, bool interpolate);
    void setTarget(float t);                                                       // target = 1 - t

    static float normalizeScale(Object const &obj, SharedObjectTemplate const *tmpl);
    static float denormalizeScale(SharedObjectTemplate const *tmpl, float normalizedValue);

    // the number of tokens (1 or 2); tokens[0] / tokens[1] are trimmed; tokens[1] is only written for 2
    static int parseTwoTokens(Unicode::String const &str, Unicode::String tokens[2]);

    // the process wide transceiver of the scale message
    static ScaleFactorChangedTransceiver &scaleFactorChangedTransceiver();

    Unicode::String name;                      // +0x00
    std::string varStartName;                  // +0x0c
    std::string varEndName;                    // +0x18
    RangedIntCustomizationVariable *varStart;  // +0x24
    RangedIntCustomizationVariable *varEnd;    // +0x28
    float target;                              // +0x2c
    float current;                             // +0x30
    float theDefault;                          // +0x34
    std::string pictureIconName;               // +0x38
    float cameraYaw;                           // +0x44 (radians after the constructor)
    bool cameraYawValid;                       // +0x48
    bool isScale;                              // +0x49
    bool isDiscrete;                           // +0x4a
    int discreteRange;                         // +0x4c (100 until a discrete parameter reads the range of its variable: max - 1)
    bool reverse;                              // +0x50
    bool randomizable;                         // +0x51
    bool randomizableGroup;                    // +0x52
};

#endif
