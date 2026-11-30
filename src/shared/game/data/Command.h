// Command.h -- one entry of the client's command table (a row of datatables/command/command_tables_*.iff).
//
#ifndef SWG_SHARED_GAME_DATA_COMMAND_H
#define SWG_SHARED_GAME_DATA_COMMAND_H

#include <bitset>
#include <cstdint>
#include <string>

class Command
{
public:
    enum Priority { CP_Immediate = 0, CP_Front = 1, CP_Normal = 2, CP_Default = 3, CP_NumberOfPriorities = 4 };
    enum ErrorCode { CEC_Success = 0, CEC_Locomotion = 1, CEC_Ability = 2, CEC_TargetType = 3, CEC_TargetRange = 4, CEC_State = 5, CEC_GodLevel = 6 };

    static const int NumberOfLocomotions = 22;      // range check (value < 0x16)
    static const int NumberOfStates = 34;           // range check (value < 0x22)

    // opaque handle for the client-side C++ implementation looked up by name in the CommandTable function map (CommandCppFunc.def
    // in the original; client-side command execution is out of this package)
    typedef void *CppFunc;

    Command();

    bool isNull() const { return m_commandHash == 0; }

    std::string                         m_commandName;                  // [0]
    uint32_t                            m_commandHash;                  // [3]
    int                                 m_defaultPriority;              // [4]
    std::string                         m_scriptHook;                   // [5]
    std::string                         m_failScriptHook;               // [8]
    CppFunc                             m_cppHook;                      // [0xb]
    CppFunc                             m_failCppHook;                  // [0xc]
    float                               m_defaultTime;                  // [0xd]
    std::string                         m_characterAbility;             // [0xe]
    std::bitset<NumberOfLocomotions>    m_locomotionPermissions;        // [0x11]
    std::bitset<NumberOfStates>         m_statePermissions;             // [0x12]
    std::string                         m_tempScript;                   // [0x14]
    int                                 m_targetType;                   // [0x17]
    std::string                         m_stringId;                     // [0x18]
    int                                 m_visibleToClients;             // [0x1b]
    bool                                m_callOnTarget;                 // [0x1c]
    uint32_t                            m_commandGroup;                 // [0x1d]
    float                               m_maxRangeToTargetSquared;      // [0x1e]
    int                                 m_godLevel;                     // [0x1f]
    uint32_t                            m_displayGroup;                 // [0x20]
    bool                                m_addToCombatQueue;             // [0x21]

    // names of the StringIds (table "cmd_err") for ErrorCode 0..6; nullptr outside (the binary indexes without a check)
    static const char *getErrorCodeStringIdTable();                     // "cmd_err"
    static const char *getErrorCodeStringIdName(ErrorCode code);
};

// swgSharedUtility name tables used to build the "L:<name>" / "S:<name>" column names of the command tables.
namespace CommandNames
{
    const char *getLocomotionName(int index);       // table at (22 entries)
    const char *getStateName(int index);            // table at (34 entries)
}

#endif
