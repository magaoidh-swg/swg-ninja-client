// Pre-CU CustomizationGroup, randomize, incrementTarget.
// Morph arithmetic is shared with the already reconstructed implementation.
#include "CreationCustomizationBindings.h"
#include "CuiCharacterHairManager.h"
#include "CuiColorPicker.h"
#include "CustomizationData.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "Object.h"
#include "Random.h"
#include "SharedImageDesignerManager.h"
#include "SharedObjectTemplate.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "TangibleCustomization.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

namespace
{
    bool s_installed = false;
    SwgCuiCustomizationHost::Services s_old;
    SwgCuiCreationHost::Services s_oldCreation;
    std::map<std::string, CustomizationManagerPaletteColumns> s_paletteColumns;
    using Group = SwgCuiAvatarCustomizationBase::CustomizationGroup;
    void populate(CustomizationData &data, const CustomizationManager::CustomizationVector &values,
                  SwgCuiAvatarCustomizationBase::MorphParameterVector &out, const char *type)
    {
        for (const auto &value : values)
        {
            if (value.type != type) continue;
            CustomizationMorphParameter parameter(data, value);
            if (parameter.name == Unicode::narrowToWide("@ui_cust:age") && !GraphicsOptionTags::get(TAG_STR("DOT3"))) continue;
            out.push_back(parameter);
        }
    }
}

bool CreationCustomizationBindings::createGroup(Object *object, CustomizationData &data, const std::string &speciesGender, const std::string &name,
                                               const CustomizationManager::CustomizationVector &values, Group &out)
{
    out = Group();
    out.name = Unicode::narrowToWide(name);
    const auto &shared = CustomizationManager::getCustomizationGroupSharedData(name);
    const auto &instance = CustomizationManager::getCustomizationGroupInstanceData(speciesGender, name);
    out.isHair = shared.isHair;
    out.isMarking = shared.isMarking;
    out.isColorLinkedToHair = instance.isColorLinkedToHair;
    out.isColorLinkedToBody = instance.isColorLinkedToBody;
    out.cameraLookAtBone = instance.lookAtBone;
    out.cameraZoomFactor = instance.zoomFactor;
    populate(data, values, out.horizontal, "hslider");
    // This is also horizontal in the ORIGINAL, not a typo to correct from intuition.
    populate(data, values, out.horizontal, "vslider");
    std::vector<const CustomizationManager::Customization *> colors;
    for (const auto &value : values) if (value.type == "color") colors.push_back(&value);
    if (!colors.empty())
        for (int i = 0; i < 2; ++i)
        {
            out.isColorRandomizable[i] = true;
            if (static_cast<size_t>(i) >= colors.size()) continue;
            const auto &color = *colors[static_cast<size_t>(i)];
            out.varColors[i] = color.variables;
            out.varColorNames[i] = Unicode::narrowToWide(color.name);
            out.isVarColorHair[i] = color.isVarHairColor;
            out.isColorRandomizable[i] = color.randomizable;
            out.isColorRandomizableGroup[i] = color.randomizableGroup;
            if (out.isVarColorHair[i]) out.varColorLinkedToHair[i] = color.variables;
        }
    if (object)
        if (const auto *objectTemplate = dynamic_cast<const SharedObjectTemplate *>(object->getObjectTemplate()))
            for (auto &parameter : out.horizontal) parameter.computeDefaults(*object, objectTemplate);
    return true;
}
void CreationCustomizationBindings::randomizeGroup(Group &group, bool groupOnly)
{
    for (auto *vector : {&group.horizontal, &group.vertical})
        for (auto &parameter : *vector)
            if (parameter.randomizable || (groupOnly && parameter.randomizableGroup))
            {
                const X87::Rounder q;
                parameter.setTarget(static_cast<float>(q(static_cast<double>(Random::random()) * static_cast<double>(4.656613e-10f))));
            }
}
int CreationCustomizationBindings::incrementGroup(Group &group, const Object &object, float increment)
{
    int changed = 0;
    for (auto *vector : {&group.horizontal, &group.vertical})
        for (auto &parameter : *vector)
        {
            if (parameter.isDiscrete)
            {
                if (parameter.current != parameter.target) { parameter.update(object, parameter.target); ++changed; }
            }
            else if (parameter.incrementTarget(object, increment)) ++changed;
        }
    return changed;
}
void CreationCustomizationBindings::install()
{
    if (s_installed) return;
    s_old = SwgCuiCustomizationHost::services();
    s_oldCreation = SwgCuiCreationHost::services();
    auto &services = SwgCuiCustomizationHost::services();
    services.createCustomizationGroup = [](void *object, CustomizationData &data, const std::string &species, const std::string &name,
                                          const CustomizationManager::CustomizationVector &values, void *group) {
        return group && createGroup(static_cast<Object *>(object), data, species, name, values, *static_cast<Group *>(group));
    };
    services.randomizeGroup = [](void *group, bool only) { if (group) randomizeGroup(*static_cast<Group *>(group), only); };
    services.groupIncrementTarget = [](void *group, void *object, float increment) {
        return group && object ? incrementGroup(*static_cast<Group *>(group), *static_cast<Object *>(object), increment) : 0;
    };
    services.morphUpdate = [](void *parameter, void *object, float value) {
        if (parameter && object) static_cast<CustomizationMorphParameter *>(parameter)->update(*static_cast<Object *>(object), value);
    };
    services.fetchCustomizationData = [](void *object) { return object ? TangibleCustomization::fetchCustomizationData(*static_cast<Object *>(object)) : nullptr; };
    services.loadHairStyles = &CuiCharacterHairManager::loadHairStyles;
    services.setupDefaultHair = [](void *object) { if (object) CuiCharacterHairManager::setupDefaultHair(*static_cast<Object *>(object)); };
    SwgCuiCreationHost::services().copyHair = [](void *source, void *destination) {
        if (source && destination) CuiCharacterHairManager::copyHair(*static_cast<Object *>(source), *static_cast<Object *>(destination));
    };
    services.setupPaletteColumnData = [](const std::map<std::string, CustomizationManagerPaletteColumns> &data) { s_paletteColumns = data; }; // copies the map
    services.pickerPaletteValuesForPicker = [](const CuiColorPicker &picker, SwgCuiCustomizationHost::PaletteValues &values) {
        // skips columns, range and layout when returns null.
        if (!picker.hasPalette()) return false;
        const SharedImageDesignerManager::PaletteValues found =
            SharedImageDesignerManager::getPaletteValuesForPaletteNameAndLevel(picker.getPaletteName(), SharedImageDesignerManager::IDPL_NOT_A_DESIGNER);
        values.columns = found.columns;
        values.maxIndex = found.maxIndex;
        return true;
    };
    s_installed = true;
}
void CreationCustomizationBindings::remove()
{
    if (!s_installed) return;
    auto &services = SwgCuiCustomizationHost::services();
    services.createCustomizationGroup = s_old.createCustomizationGroup;
    services.randomizeGroup = s_old.randomizeGroup;
    services.groupIncrementTarget = s_old.groupIncrementTarget;
    services.morphUpdate = s_old.morphUpdate;
    services.fetchCustomizationData = s_old.fetchCustomizationData;
    services.loadHairStyles = s_old.loadHairStyles;
    services.setupDefaultHair = s_old.setupDefaultHair;
    services.setupPaletteColumnData = s_old.setupPaletteColumnData;
    services.pickerPaletteValuesForPicker = s_old.pickerPaletteValuesForPicker;
    SwgCuiCreationHost::services().copyHair = s_oldCreation.copyHair;
    s_old = SwgCuiCustomizationHost::Services();
    s_oldCreation = SwgCuiCreationHost::Services();
    s_paletteColumns.clear();
    s_installed = false;
}
