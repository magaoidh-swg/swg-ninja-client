// ClientCombatPlaybackManager.h -- maps a combat action (its animation / action CRC) to a playback script, picks the script variant from the combatants'
// appearance types, end postures and the defender's disposition, fills the script variables and hands the script to the PriorityPlaybackScriptManager.
//
#ifndef SWG_CLIENT_GAME_COMBATPLAYBACK_CLIENTCOMBATPLAYBACKMANAGER_H
#define SWG_CLIENT_GAME_COMBATPLAYBACK_CLIENTCOMBATPLAYBACKMANAGER_H

#include "CrcStrings.h"
#include "Tag.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

class ClientCombatActionInfo;
class Iff;
class Object;
class PlaybackScript;
class PlaybackScriptTemplate;
class TreeFile;

class ClientCombatPlaybackManager
{
public:
    // A variable that is written into every script created by a SingleScriptSelector (the VARS form of an SNGL entry).
    class VariableFiller
    {
    public:
        virtual ~VariableFiller();                                                       // vtable slot 0
        virtual void fillPlaybackScriptVariable(PlaybackScript &playbackScript) const = 0;   // slot 1
        const Tag &getVariableTag() const { return m_variableTag; }                      // +4
    protected:
        explicit VariableFiller(const Tag &variableTag);
    private:
        VariableFiller(const VariableFiller &);
        VariableFiller &operator=(const VariableFiller &);
        Tag m_variableTag;
    };

    typedef VariableFiller *(*VariableFillerCreateFunction)(Iff &iff);
    typedef void (*VariableFillerPostLoadFunction)();

    // The selection tree of one combat action
    class ScriptSelector
    {
    public:
        virtual ~ScriptSelector();                                                                                         // slot 0
        virtual void addPlaybackScriptNames(std::set<CrcLowerString> &scriptNames) const = 0;                              // slot 1
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const = 0;  // slot 2

        static ScriptSelector *create_generic_0002(Iff &iff);
    protected:
        ScriptSelector() {}
    private:
        ScriptSelector(const ScriptSelector &);
        ScriptSelector &operator=(const ScriptSelector &);
    };

    enum AppearanceType
    {
        AT_none     = -1,
        AT_skeletal = 0,
        AT_static,
        //---
        AT_count
    };

public:
    static void install(const std::string &combatManagerFilename);
    static void remove();
    static bool isInstalled();

    // The file system combat/combat_manager.iff is read from (the original uses the global TreeFile).
    static void setFileSystem(const TreeFile *fileSystem);

    static void registerVariableFiller(const Tag &fillerTag, VariableFillerCreateFunction createFunction, VariableFillerPostLoadFunction postLoadFunction = nullptr);
    static void deregisterVariableFiller(const Tag &fillerTag);

    static void stopAllPlaybackScriptsForObject(Object &object);
    static void handleCombatAction(const ClientCombatActionInfo &info);

    // 0 for an object whose appearance is a SkeletalAppearance2, -1 for any other / missing appearance
    static int getAppearanceTypeIndex(const Object &object);
    static const char *getAppearanceTypeName(int typeIndex);

    // --- test and diagnostics support -----------------------------------------------------------------------------------------------------------
    static const ScriptSelector *lookupScriptSelector(uint32_t attackerActionId);
    static int getScriptSelectorCount();
    static int getVariableFillerBindingCount();
    static int getPreloadedPlaybackScriptTemplateCount();
    static bool getLogCombatManagerActivity();
    static void setLogCombatManagerActivity(bool enable);
    // loads a combat manager FORM (CBTM 0002) from an already open Iff (no preload / post load steps): the body, for synthetic tests
    static void loadSelectorsFromIff(Iff &iff);
    static void clearSelectors();
    // the canonical text of a selector tree and the keys (action name CRCs) of the loaded selectors, ascending
    static std::string describeScriptSelector(const ScriptSelector *selector);
    static void getScriptSelectorKeys(std::vector<uint32_t> &keys);
    static void preloadPlaybackScriptTemplates(const std::set<CrcLowerString> &names);
    static const std::set<CrcLowerString> &getPendingPlaybackScriptTemplateNames();   // ms_playbackScriptTemplateNames (empty after load)

private:
    static void load(const std::string &combatManagerFilename);
    static void load_0002(Iff &iff);
    static void executePostLoadFunctions();
};

#endif
