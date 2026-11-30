#ifndef SWG_CUI_CHARACTER_HAIR_MANAGER_H
#define SWG_CUI_CHARACTER_HAIR_MANAGER_H
#include <string>
#include <vector>
class Object;
class CuiCharacterHairManager
{
public:
    static bool loadHairStyles(const std::string &playerTemplate, std::vector<std::string> &styles, std::string &defaultHair, int skillModValue);
    static bool setupDefaultHair(Object &object);
    static void replaceHair(Object &object, Object *hair, bool destroyOldHair);
    static void copyHair(Object &source, Object &destination);
};
#endif
