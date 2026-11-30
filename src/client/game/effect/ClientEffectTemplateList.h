// ClientEffectTemplateList.h -- the cache of ClientEffectTemplates (one per .cef file) and the factory for ClientEffects.
//
#ifndef SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTTEMPLATELIST_H
#define SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTTEMPLATELIST_H

class CellProperty;
class ClientEffect;
class ClientEffectTemplate;
class CrcLowerString;
class CrcString;
class Object;
class Transform;
class TreeFile;
class Vector;

class ClientEffectTemplateList
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    // The file system the .cef files are opened through (the original uses the global TreeFile).  NULL: no file exists.
    static void setFileSystem(const TreeFile *fileSystem);

    static const ClientEffectTemplate *fetch(const CrcString &filename);          // the caller owns one reference: ClientEffectTemplate::release

    static ClientEffect *createClientEffect(const CrcString &filename, const CellProperty *cell, const Vector &position, const Vector &up);
    static ClientEffect *createClientEffect(const CrcString &filename, Object *object, const CrcLowerString &hardpoint);
    static ClientEffect *createClientEffect(const CrcString &filename, Object *object, const Transform &transform);

    static void stopTracking(const ClientEffectTemplate *clientEffectTemplate);
    static int  getTemplateCount();                                                // test support (map size)
};

#endif
