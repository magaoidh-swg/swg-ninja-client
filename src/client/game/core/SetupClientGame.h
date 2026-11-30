// SetupClientGame::install (subset) and the file access part of the WinMain Setup* order
// SetupClientGame.h
//
#ifndef SWG_CLIENT_GAME_CORE_SETUPCLIENTGAME_H
#define SWG_CLIENT_GAME_CORE_SETUPCLIENTGAME_H

class ConfigFile;
class TreeFile;

class SetupClientGame
{
public:
    struct Data
    {
        Data() : viewer(false), systemMemoryMegabytes(2047) {}
        bool viewer;                  // the data byte 0 of the original: true for the tools (skips the game specific installs)
        int  systemMemoryMegabytes;   // the memory manager limit the terrain statics read
    };

    // The TreeFile part of the startup that the object systems read their files through: ObjectTemplateSupport's file opener (the object templates, the crc
    // string table), AppearanceTemplateList's file provider and the IffSource tree.  Must run before SetupSharedObjectCore::install (ObjectTemplateList::install reads
    // misc/object_template_crc_string_table.iff).
    static void installFileAccess(const TreeFile &files);
    // the TreeFile installFileAccess was given (NULL before): the single player scenes (OfflineScene) are built from it, as the original reads the global TreeFile
    static const TreeFile *getFiles();

    // Needs the sharedObject core (SetupSharedObjectCore), the graphics (the terrain shaders) and SetupClientObject.
    static void install(const Data &data, const ConfigFile &config);

    // binds every SaddleExternals and CreatureMountExternals hook (the mount / seat transitions of CreatureObject); install() calls it before SaddleManager::install
    static void bindMountSeams();
    static void bindWiringSeams();   // flora collision, terrain surface properties, glow line of sight, CollisionWorld::objectWarped for placed objects
    // the terrain part of ClientWorld::internalCollide; install calls it, a test asserts the camera rays meet the terrain
    static void bindClientWorldTerrain();
    static void remove();
    static bool isInstalled();
};

#endif
