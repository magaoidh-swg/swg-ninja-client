// PlaybackScriptTemplate.h -- an immutable, reference counted .pst playback script description: actor count/activity, default script
// variables and the threads of PlaybackActionTemplates.
#ifndef SWG_CLIENT_ANIMATION_PLAYBACKSCRIPTTEMPLATE_H
#define SWG_CLIENT_ANIMATION_PLAYBACKSCRIPTTEMPLATE_H

#include "CrcStrings.h"
#include "Tag.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

class Iff;
class Object;
class PlaybackAction;
class PlaybackActionTemplate;
class PlaybackScript;

class PlaybackScriptTemplate
{
    friend class PlaybackScriptTemplateList;

public:
    typedef std::vector<PlaybackAction *> PlaybackActionVector;
    typedef std::vector<int>              IntVector;
    typedef std::map<Tag, std::string>    TagStringMap;
    typedef std::map<Tag, float>          TagFloatMap;
    typedef std::map<Tag, int>            TagIntMap;
    typedef std::vector<Object *>         ObjectVector;

    enum ActorActivity
    {
        AA_notActive = 0,
        AA_activeAlways = 1,
        AA_activeIfPostureChange = 2
    };

    typedef PlaybackActionTemplate *(*ActionTemplateCreateFunction)(Iff &iff);

    static void install();
    static void remove();
    static void registerActionTemplate(const Tag &tag, ActionTemplateCreateFunction createFunction);
    static void deregisterActionTemplate(const Tag &tag);
    static bool isInstalled();
    static bool isActionTemplateRegistered(const Tag &tag);                                            // map find, test support
    static int  getRegisteredActionTemplateCount();                                                    // test support

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    PlaybackScriptTemplate(Iff &iff, const CrcString &name);

    const CrcLowerString &getName() const { return m_name; }
    PlaybackScript       *createPlaybackScript(int priority, const ObjectVector &actors) const;
    int                   getSupportedActorCount() const { return m_supportedActorCount; }
    ActorActivity         getActorActivity(int actorIndex) const;
    int                   getThreadCount() const;
    PlaybackActionVector *createThreadActions(int threadIndex) const;

    const TagStringMap &getInitialStringVariables() const;
    const TagFloatMap  &getInitialFloatVariables() const;
    const TagIntMap    &getInitialIntVariables() const;

    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }

    // test support: the action templates of a thread
    int  getActionTemplateCount(int threadIndex) const;
    const PlaybackActionTemplate *getActionTemplate(int threadIndex, int actionIndex) const;

private:
    typedef std::vector<PlaybackActionTemplate *> PlaybackActionTemplateVector;
    typedef std::vector<PlaybackActionTemplateVector *> ThreadVector;

    ~PlaybackScriptTemplate();
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void loadVariables(Iff &iff);                            // the VAR form shared by both versions
    void loadThreads(Iff &iff);                              // the THDS form shared by both versions

    PlaybackScriptTemplate(const PlaybackScriptTemplate &);
    PlaybackScriptTemplate &operator=(const PlaybackScriptTemplate &);

    CrcLowerString           m_name;                // +0
    mutable int              m_referenceCount;      // +0x10
    int                      m_supportedActorCount; // +0x14
    std::vector<int>         m_actorActivityVector; // +0x18
    ThreadVector            *m_threads;             // +0x24
    TagStringMap            *m_stringVariables;     // +0x28
    TagFloatMap             *m_floatVariables;      // +0x2c
    TagIntMap               *m_intVariables;        // +0x30
};

#endif
