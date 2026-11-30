// PlaybackScriptTemplateList.h -- the name keyed registry of loaded PlaybackScriptTemplates (.pst files).
#ifndef SWG_CLIENT_ANIMATION_PLAYBACKSCRIPTTEMPLATELIST_H
#define SWG_CLIENT_ANIMATION_PLAYBACKSCRIPTTEMPLATELIST_H

#include <vector>

class CrcString;
class Object;
class PlaybackScript;
class PlaybackScriptTemplate;
class TreeFile;

class PlaybackScriptTemplateList
{
public:
    typedef std::vector<Object *> ObjectVector;

    static void install();
    static void remove();
    static bool isInstalled();

    // TreeFile used to read .pst files (not owned); nullptr = nothing can be loaded.
    static void setFileSystem(const TreeFile *fileSystem);

    // Returns a template with its reference count raised by one, or nullptr when the file does not exist.
    static const PlaybackScriptTemplate *fetch(const CrcString &filename);
    // Fetch, create the script, release the template reference again.
    static PlaybackScript *createPlaybackScript(const CrcString &templateName, int priority, const ObjectVector &actors);

    static void stopTracking(const PlaybackScriptTemplate *playbackScriptTemplate);
    static int  getTemplateCount();                                                  // map size, test support
};

#endif
