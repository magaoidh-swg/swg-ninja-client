// PlaybackScript.h -- a running instance of a PlaybackScriptTemplate: actors, threads of PlaybackActions and tagged script variables.
#ifndef SWG_CLIENT_ANIMATION_PLAYBACKSCRIPT_H
#define SWG_CLIENT_ANIMATION_PLAYBACKSCRIPT_H

#include "Tag.h"
#include "Watcher.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

class Object;
class PlaybackAction;
class PlaybackScriptTemplate;

class PlaybackScript
{
    friend class PlaybackScriptTemplate;

public:
    // STL-style comparator ordering scripts by priority
    struct LessPriorityComparator
    {
        bool operator()(const PlaybackScript *lhs, const PlaybackScript *rhs) const { return lhs->getPriority() < rhs->getPriority(); }
    };

    enum ActorActivity
    {
        AA_notActive = 0,
        AA_activeAlways = 1,
        AA_activeIfPostureChange = 2
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static void setLogPlaybackScriptTimeouts(bool enable);        // DebugFlag ClientAnimation/logPlaybackScriptTimeouts
    static void setLogUndefinedVariableAccess(bool enable);       // DebugFlag ClientAnimation/logUndefinedVariableAccess

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    ~PlaybackScript();

    bool          update(float deltaTime);                            // false when the script is complete (or aborted)
    int           getSupportedActorCount() const;
    const Object *getActor(int actorIndex) const;
    Object       *getActor(int actorIndex);
    ActorActivity getActorActivity(int actorIndex) const;
    bool          isActorActive(int actorIndex) const;

    bool setStringVariable(const Tag &tag, const std::string &value);
    bool getStringVariable(const Tag &tag, std::string &value) const;
    bool setFloatVariable(const Tag &tag, float value);
    bool getFloatVariable(const Tag &tag, float &value) const;
    bool setIntVariable(const Tag &tag, int value, bool allowCreate = false);
    bool getIntVariable(const Tag &tag, int &value) const;

    void    setObjectVariable(const Tag &tag, Object *object);
    Object *getObjectVariable(const Tag &tag) const;

    int             getThreadCount() const;                                  // vector size (+0x10)
    int             addThread();
    int             getActionCount(int threadIndex) const;
    PlaybackAction *getAction(int threadIndex, int actionIndex);
    void            addAction(int threadIndex, PlaybackAction *action);
    void            stopAction(int threadIndex, int actionIndex);

    void abortPlayback() { m_abortRequested = true; }                        // byte +0x64
    bool hasBeenAborted() const { return m_abortRequested; }
    int  getPriority() const { return m_priority; }                          // +0x68

    // test support: the per-thread bookkeeping (vector +0x1c: index of the action being run, vector +0x28: accumulated update time of that action)
    int   getThreadActionIndex(int threadIndex) const { return m_threadActionIndices[static_cast<size_t>(threadIndex)]; }
    float getThreadUpdateTime(int threadIndex) const { return m_threadUpdateTimes[static_cast<size_t>(threadIndex)]; }

    const PlaybackScriptTemplate *getPlaybackScriptTemplate() const { return m_playbackScriptTemplate; }
    const char                   *getPlaybackScriptTemplateName() const;

private:
    typedef std::vector<PlaybackAction *> PlaybackActionVector;

    PlaybackScript(const PlaybackScriptTemplate *playbackScriptTemplate, int priority, const std::vector<Object *> &actors);

    void sendInitialNotifications();
    void sendInitialNotificationsToAction(PlaybackAction &action);
    void removeActor(int actorIndex);
    void callCleanupOnAllActions();

    PlaybackScript();
    PlaybackScript(const PlaybackScript &);
    PlaybackScript &operator=(const PlaybackScript &);

    const PlaybackScriptTemplate     *m_playbackScriptTemplate;   // +0
    std::vector<Watcher<Object> >     m_actors;                   // +4
    std::vector<PlaybackActionVector *> m_threads;                // +0x10
    std::vector<int>                  m_threadActionIndices;      // +0x1c
    std::vector<float>                m_threadUpdateTimes;        // +0x28
    std::map<Tag, std::string>        m_localStringVariables;     // +0x34
    std::map<Tag, float>              m_localFloatVariables;      // +0x40
    std::map<Tag, int>                m_localIntVariables;        // +0x4c
    std::map<Tag, Watcher<Object> >   m_objectVariables;          // +0x58
    bool                              m_abortRequested;           // +0x64
    int                               m_priority;                 // +0x68
};

#endif
