// see CuiInputScript.h
#include "CuiInputScript.h"

#include "ControllerWireBridge.h"
#include "GameNetworkWireLog.h"   // test infrastructure: the outgoing message stream of an offline run
#include "ClientStructureFootprintObject.h"
#include "Clock.h"
#include "IoWin.h"
#include "Appearance.h"
#include "Sphere.h"
#include "CuiActionManager.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Crc.h"
#include "DbgHelpLock.h"
#include "Emitter.h"
#include "FreeChaseCamera.h"
#include "GameMessageEnvelope.h"
#include "Game.h"
#include "GroundScene.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "InputScheme.h"
#include "LotManager.h"
#include "MessageQueue.h"
#include "MiscServerClientMessages.h"
#include "IoWinManager.h"
#include "Log.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "RibbonAppearance.h"
#include "ScriptSettle.h"
#include "StructureFootprint.h"
#include "StructurePlacementCamera.h"
#include "SwgCuiStructurePlacement.h"
#include "TerrainObject.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UITextbox.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "World.h"
#include "clientGraphics/Graphics.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "dbghelp.lib")

namespace
{
    std::string s_reportPath;

    // test infrastructure: an access violation inside the scripted run names its call stack (<report>.crash.txt) instead of ending the run silently
    LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
    {
        FILE *const crashFile = std::fopen((s_reportPath + ".crash.txt").c_str(), "w");
        if (!crashFile)
            return EXCEPTION_EXECUTE_HANDLER;
        // dbghelp is shared with the sampling profiler's thread (DbgHelpLock): no further sample, wait (bounded) for the walk in flight; the process ends
        // after this filter, so the lock is kept
        DbgHelpLock::closeForCrash();
        DbgHelpLock::tryEnter(5000);
        HANDLE process = GetCurrentProcess();
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize(process, nullptr, TRUE);
        std::fprintf(crashFile, "exception %08lx at %p\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
        STACKFRAME64 frame = {};
        CONTEXT *context = info->ContextRecord;
        frame.AddrPC.Offset = context->Rip;
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = context->Rbp;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = context->Rsp;
        frame.AddrStack.Mode = AddrModeFlat;
        const DWORD machine = IMAGE_FILE_MACHINE_AMD64;
        for (int i = 0; i < 40; ++i)
        {
            if (!StackWalk64(machine, process, GetCurrentThread(), &frame, context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
                break;
            char buffer[sizeof(SYMBOL_INFO) + 256] = {};
            SYMBOL_INFO *symbol = reinterpret_cast<SYMBOL_INFO *>(buffer);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            DWORD64 displacement = 0;
            if (SymFromAddr(process, frame.AddrPC.Offset, &displacement, symbol))
                std::fprintf(crashFile, "  #%d %s +0x%llx\n", i, symbol->Name, static_cast<unsigned long long>(displacement));
            else
                std::fprintf(crashFile, "  #%d 0x%llx\n", i, static_cast<unsigned long long>(frame.AddrPC.Offset));
        }
        std::fclose(crashFile);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    std::vector<std::string> s_lines;

    // what the client sent (ControllerWireBridge sink): the replay has no connection
    int s_dataTransforms = 0;
    int s_commandEnqueues = 0;
    uint32_t s_lastCommandHash = 0;
    std::u16string s_lastCommandParams;

    void sink(const ObjControllerMessage &message, bool reliable)
    {
        if (GameNetworkWireLog::enabled())   // the message the production sink hands to GameNetwork::send (the replay has no connection)
            GameNetworkWireLog::record(GameNetworkWireLog::D_none, message.pack(), reliable);
        if (message.getMessageId() == ControllerMessageId::DataTransform || message.getMessageId() == ControllerMessageId::DataTransformWithParent)
            ++s_dataTransforms;
        else if (message.getMessageId() == ControllerMessageId::CommandQueueEnqueue)
        {
            ++s_commandEnqueues;
            if (const CommandQueueEnqueueData *const d = message.dataAs<CommandQueueEnqueueData>())
            {
                s_lastCommandHash = d->commandHash;
                s_lastCommandParams = d->params;
            }
        }
    }

    UIBaseObject *findByPath(UIPage *page, const std::string &path)
    {
        if (!page)
            return nullptr;
        const UIBaseObject::UIObjectList &children = page->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            UIBaseObject *const child = *i;
            if (child->GetFullPath() == path)
                return child;
            if (UIPage *const sub = dynamic_cast<UIPage *>(child))
                if (UIBaseObject *const found = findByPath(sub, path))
                    return found;
        }
        return nullptr;
    }

    const char *const kChatInputPath = "/GroundHUD.ChatWindow.persistent.body.Input";
    const char *const kChatPagePath = "/GroundHUD.ChatWindow";

    std::string narrow(const UIString &text)
    {
        std::string out;
        for (size_t i = 0; i < text.size(); ++i)
            out.push_back(text[i] < 128 ? static_cast<char>(text[i]) : '?');
        return out;
    }

    UITextbox *chatInput() { return dynamic_cast<UITextbox *>(findByPath(UIManager::gUIManager().GetRootPage(), kChatInputPath)); }
    std::string inputText()
    {
        UITextbox *const box = chatInput();
        return box ? narrow(box->GetLocalText()) : std::string("<no input box>");
    }

    std::string focusPath()
    {
        UIWidget *const focused = UIManager::gUIManager().GetFocusedLeafWidget();
        return focused ? focused->GetFullPath() : std::string("<none>");
    }

    bool chatInputHasFocus() { return focusPath() == kChatInputPath; }

    bool chatPageEnabled()
    {
        UIWidget *const page = dynamic_cast<UIWidget *>(findByPath(UIManager::gUIManager().GetRootPage(), kChatPagePath));
        return page && page->IsEnabled();
    }

    void record(const char *format, ...)
    {
        char buffer[600];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        s_lines.push_back(buffer);
        Log::write("InputScript: %s", buffer);
    }

    void check(const char *name, bool ok, const char *detail) { record("check.%s=%d %s", name, ok ? 1 : 0, detail); }

    void flush()
    {
        if (s_reportPath.empty())
            return;
        if (FILE *const f = std::fopen(s_reportPath.c_str(), "w"))
        {
            for (size_t i = 0; i < s_lines.size(); ++i)
                std::fprintf(f, "%s\n", s_lines[i].c_str());
            std::fclose(f);
        }
    }

    // ---- input helpers: what DirectInput + the window procedure queue for a key ----------------------------------------------------------------------------
    void keyDown(int key, int character)
    {
        IoWinManager::queueKeyDown(0, key);
        if (character)
            IoWinManager::queueCharacter(0, character);
    }
    void keyUp(int key) { IoWinManager::queueKeyUp(0, key); }

    const int kKeyEscape = 1, kKeyUp = 200, kKeyEnter = 28, kKeyW = 17, kKeyA = 30, kKeyS = 31, kKeyD = 32;

    // ---- the script: a list of steps, each a number of frames with an action at its start and one at its end -------------------------------------------------------
    struct State
    {
        float startX, startZ;
        int startTransforms, startEnqueues;
    };
    State s_state;

    float horizontalDistance(GroundScene &scene)
    {
        const Vector p = scene.getPlayer()->getPosition_w();
        return std::sqrt((p.x - s_state.startX) * (p.x - s_state.startX) + (p.z - s_state.startZ) * (p.z - s_state.startZ));
    }
    void markStart(GroundScene &scene)
    {
        const Vector p = scene.getPlayer()->getPosition_w();
        s_state.startX = p.x;
        s_state.startZ = p.z;
        s_state.startTransforms = s_dataTransforms;
        s_state.startEnqueues = s_commandEnqueues;
    }

    // ---- steps that wait on the client's state ---------------------------------------------------------------------------------------------------------------
    // The player walks by game time (each frame moves it by its speed times the frame time), so a step of a fixed number of frames walks it a distance that
    // follows the frame rate, and a longer walk can end against an obstacle of the street.  So a walk holds its key
    // until the client shows the walk (the distance, and the DataTransform where the check asks for one), a pause before a walk waits until the player is at rest,
    // and the negative check (W typed into the modal chat line) holds its key at least as long in game time as the walk before it needed.
    typedef bool (*Until)(GroundScene &scene);
    const float kWalkDistance = 1.0f;           // a walk ends once the player is this far from where it started (the checks ask for more than 0.2 m)
    const int kRestFrames = 3;                  // frames without horizontal movement that make "at rest" ...
    const float kRestSeconds = 0.25f;           // ... and the least game time without it (a per-frame test alone follows the frame rate: at several hundred frames a
                                                //     second a player still slowing down moves less than kRestEpsilon in one frame)
    const float kRestEpsilon = 0.001f;          // movement from the position where the player last came to rest, not from the previous frame
    const float kUntilMaxSeconds = 15.0f;       // a wait gives up after this much game time ...
    const int kUntilMaxFrames = 1500;           // ... or after this many frames; the step's check then decides
    const float kNegativeHoldSeconds = 1.0f;    // the least game time W is held in the modal chat line

    int s_restFrames = 0;
    float s_restX = 0.0f, s_restZ = 0.0f;
    float s_restSinceSeconds = 0.0f;            // Game::getElapsedTime() when the player last moved kRestEpsilon or more from (s_restX, s_restZ)
    float s_stepStartSeconds = 0.0f;            // Game::getElapsedTime() when the current step began
    float s_lastWalkSeconds = 0.0f;             // the game time the last walk needed until the client showed it

    // once a frame: how many frames, and since when, the player has not moved (horizontally) from where it came to rest
    void trackRest(GroundScene &scene)
    {
        const Vector p = scene.getPlayer()->getPosition_w();
        if (std::fabs(p.x - s_restX) < kRestEpsilon && std::fabs(p.z - s_restZ) < kRestEpsilon)
            ++s_restFrames;
        else
        {
            s_restFrames = 0;
            s_restX = p.x;
            s_restZ = p.z;
            s_restSinceSeconds = Game::getElapsedTime();
        }
    }

    bool walked(GroundScene &scene) { return horizontalDistance(scene) >= kWalkDistance && s_dataTransforms - s_state.startTransforms >= 1; }
    bool walkedInChat(GroundScene &scene) { return horizontalDistance(scene) >= kWalkDistance; }
    bool atRest(GroundScene &) { return s_restFrames >= kRestFrames && Game::getElapsedTime() - s_restSinceSeconds >= kRestSeconds; }
    bool heldAsLongAsAWalk(GroundScene &)
    {
        const float held = Game::getElapsedTime() - s_stepStartSeconds;
        return held >= kNegativeHoldSeconds && held >= s_lastWalkSeconds;
    }

    typedef void (*Action)(GroundScene &scene);

    struct Step
    {
        const char *name;
        int frames;              // the frames of the step; with `until` the least number of frames
        Action begin;
        Action end;
        Until until;             // nullptr, or the client state the step waits for once its frames are over (kUntilMaxSeconds / kUntilMaxFrames at most)
    };

    void beginHoldUp(GroundScene &scene)
    {
        markStart(scene);
        keyDown(kKeyUp, 0);
    }
    void endHoldUp(GroundScene &) { keyUp(kKeyUp); }
    void endArrowsMove(GroundScene &scene)
    {
        char detail[160];
        std::snprintf(detail, sizeof(detail), "moved=%.3f transforms=%d", horizontalDistance(scene), s_dataTransforms - s_state.startTransforms);
        check("arrowsMove", horizontalDistance(scene) > 0.2f && s_dataTransforms - s_state.startTransforms >= 1, detail);
    }

    void beginTypeWasd(GroundScene &scene)
    {
        markStart(scene);
        const struct { int key; int ch; } keys[4] = { { kKeyW, 'w' }, { kKeyA, 'a' }, { kKeyS, 's' }, { kKeyD, 'd' } };
        for (int i = 0; i < 4; ++i)
        {
            keyDown(keys[i].key, keys[i].ch);
            keyUp(keys[i].key);
        }
    }
    void endTypeWasd(GroundScene &scene)
    {
        char detail[260];
        std::snprintf(detail, sizeof(detail), "focus=%s input=[%s] moved=%.3f", focusPath().c_str(), inputText().c_str(), horizontalDistance(scene));
        check("typingOpensChat", chatInputHasFocus() && inputText() == "wasd", detail);
    }

    // the non modal chat input carries the property CuiIoWinNoArrow: the arrow keys are not the text box's, the player walks while the line is typed
    void endArrowInChat(GroundScene &scene)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "moved=%.3f transforms=%d focus=%s", horizontalDistance(scene), s_dataTransforms - s_state.startTransforms, focusPath().c_str());
        check("arrowWalksWhileTyping", horizontalDistance(scene) > 0.2f && chatInputHasFocus(), detail);
    }

    void beginEnter(GroundScene &scene)
    {
        markStart(scene);
        keyDown(kKeyEnter, 13);
    }
    void beginEnterUp(GroundScene &) { keyUp(kKeyEnter); }
    void endEnterSends(GroundScene &)
    {
        const std::string params = narrow(UIString(s_lastCommandParams.begin(), s_lastCommandParams.end()));
        char detail[360];
        std::snprintf(detail, sizeof(detail), "enqueues=%d hash=%08x params=[%s] input=[%s] focus=%s chatPageEnabled=%d", s_commandEnqueues - s_state.startEnqueues, s_lastCommandHash,
                      params.c_str(), inputText().c_str(), focusPath().c_str(), chatPageEnabled() ? 1 : 0);
        const bool ok = s_commandEnqueues - s_state.startEnqueues == 1 && s_lastCommandHash == 0x7c8d63d4u && params.size() >= 4 && params.compare(params.size() - 4, 4, "wasd") == 0 &&
                        inputText().empty() && !chatInputHasFocus() && !chatPageEnabled();
        check("enterSendsChat", ok, detail);
    }

    void endWalkAfterEnter(GroundScene &scene)
    {
        char detail[160];
        std::snprintf(detail, sizeof(detail), "moved=%.3f transforms=%d", horizontalDistance(scene), s_dataTransforms - s_state.startTransforms);
        check("walkAfterChat", horizontalDistance(scene) > 0.2f && s_dataTransforms - s_state.startTransforms >= 1, detail);
    }

    // the HUD route behind CMD_uiStartChatCommand ("/ui action startChatCommand"): the chat input takes the focus with a slash in it
    void beginStartChatRoute(GroundScene &) { CuiActionManager::performAction("startChatCommand", Unicode::String()); }
    void endStartChatRoute(GroundScene &)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "focus=%s input=[%s]", focusPath().c_str(), inputText().c_str());
        check("startChatRoute", chatInputHasFocus() && inputText() == "/", detail);
    }
    void beginEscape(GroundScene &) { keyDown(kKeyEscape, 0); }
    void beginEscapeUp(GroundScene &) { keyUp(kKeyEscape); }
    void endEscape(GroundScene &)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "focus=%s chatPageEnabled=%d input=[%s]", focusPath().c_str(), chatPageEnabled() ? 1 : 0, inputText().c_str());
        check("escapeLeavesChat", !chatInputHasFocus() && !chatPageEnabled(), detail);
    }

    // Shift + Escape in the world (nothing focused): the input map binds it to CMD_uiGameMenuActivate = "/ui action gameMenuActivate" (the shift state:
    // see below): the game menu opens over the hidden HUD and the client keeps running
    CuiMediator *gameMenu() { return CuiMediatorFactory::get("GameMenu", false); }
    CuiMediator *groundHud() { return CuiMediatorFactory::get("HudGround", false); }
    // The game menu key of the default ("swg") scheme is SHIFT + Escape.  input/groundinputmap_swg.iff binds key 1 to CMD_untarget
    // ("/ui action untarget") in shift state 0 and to CMD_uiGameMenuActivate in shift state 4, which the left / right shift keys (42 / 54) select
    // (a dump of the map reads: "MAP 0 0 ... key 1 CMD_untarget", "MAP 4 1 ... key 1 CMD_uiGameMenuActivate", "SHIFT key 42 4").  Escape alone
    // is routed to untarget by the original and does not open the menu.  The script records both bindings of the live map and presses
    // Shift + Escape: the key -> input map -> CM_clientCommandParser -> "/ui action gameMenuActivate" -> SwgCuiHudAction chain of the original.
    const int kKeyLeftShift = 42;
    std::string escapeBinding(GroundScene &scene, int shiftState)
    {
        if (InputMap *const map = scene.getGroundInputMap())
        {
            InputMap::BindInfo info(static_cast<uint32_t>(shiftState), InputMap::IT_Key, kKeyEscape);
            if (const InputMap::Command *const cmd = map->getCommandByBinding(info))
                return cmd->name;
        }
        return "<none>";
    }
    void beginShiftEscape(GroundScene &scene)
    {
        UIPage *const root = UIManager::gUIManager().GetRootPage();
        UIButton *const cancel = root ? root->FindCancelButton(true) : nullptr;       // UIPage::ProcessMessage would press it and CuiIoWin would block the key
        record("escapeWorldKeys escape=%s shiftEscape=%s cancelButton=%s", escapeBinding(scene, 0).c_str(), escapeBinding(scene, 4).c_str(),
               cancel ? cancel->GetFullPath().c_str() : "<none>");
        keyDown(kKeyLeftShift, 0);
        keyDown(kKeyEscape, 0);
    }
    void beginShiftEscapeUp(GroundScene &)
    {
        keyUp(kKeyEscape);
        keyUp(kKeyLeftShift);
    }
    void endEscapeInWorld(GroundScene &)
    {
        char detail[160];
        std::snprintf(detail, sizeof(detail), "done=%d focus=%s", Game::isDone() ? 1 : 0, focusPath().c_str());
        check("escapeKeepsClientRunning", !Game::isDone(), detail);
        CuiMediator *const menu = gameMenu();
        CuiMediator *const hud = groundHud();
        std::snprintf(detail, sizeof(detail), "menu=%d menuActive=%d hud=%d hudActive=%d pointer=%d", menu ? 1 : 0, menu && menu->isActive() ? 1 : 0, hud ? 1 : 0, hud && hud->isActive() ? 1 : 0,
                      CuiManager::getPointerInputActive() ? 1 : 0);
        check("escapeOpensGameMenu", menu && menu->isActive() && hud && !hud->isActive(), detail);
    }
    // a second Escape: what the original does with a menu that is already open (recorded, not asserted: the route activates the menu again and keeps the HUD away)
    void endEscapeAgainInMenu(GroundScene &)
    {
        CuiMediator *const menu = gameMenu();
        CuiMediator *const hud = groundHud();
        record("gameMenuSecondEscape menuActive=%d hudActive=%d", menu && menu->isActive() ? 1 : 0, hud && hud->isActive() ? 1 : 0);
    }
    // Resume (SwgCuiGameMenu::close): the menu goes, the HUD comes back
    void beginResumeGameMenu(GroundScene &)
    {
        if (CuiMediator *const menu = gameMenu())
            menu->close();
    }
    void endResumeGameMenu(GroundScene &)
    {
        CuiMediator *const menu = gameMenu();
        CuiMediator *const hud = groundHud();
        char detail[120];
        std::snprintf(detail, sizeof(detail), "menuActive=%d hudActive=%d", menu && menu->isActive() ? 1 : 0, hud && hud->isActive() ? 1 : 0);
        check("gameMenuResumeRestoresHud", menu && !menu->isActive() && hud && hud->isActive(), detail);
    }

    // the window keys of the default map ("/ui action <id>" through the CuiActionManager, as the key commands run): each id opens its window, the second press closes it.
    // The factory schedules the opening for the next frame (CuiMediator::openNextFrame, run by CuiMediator::updateAll), so every press has its own phase and the
    // window is looked at a few frames later.
    const struct WindowKeyEntry { const char *action; const char *window; } kWindowKeys[] = {
        { "options", "WS_Opt" }, { "skills", "WS_Skills2" }, { "dataPad", "WS_DataStorage" }, { "planetMap", "WS_PlanetMap" }, { "holocron", "WS_Holocron" },
        { "questJournal", "WS_QuestJournal" }, { "persistentMessageBrowser", "WS_PersistentMessageBrowser" } };
    const int kWindowKeyCount = static_cast<int>(sizeof(kWindowKeys) / sizeof(kWindowKeys[0]));
    struct WindowKeyResult { bool answered; bool on; bool off; };
    WindowKeyResult s_windowKeys[sizeof(kWindowKeys) / sizeof(kWindowKeys[0])];

    template <int I> void beginWindowKeyOpen(GroundScene &)
    {
        s_windowKeys[I] = WindowKeyResult();
        s_windowKeys[I].answered = CuiActionManager::performAction(kWindowKeys[I].action, Unicode::String());
    }
    template <int I> void endWindowKeyOpen(GroundScene &)
    {
        CuiMediator *const opened = CuiMediatorFactory::getInWorkspace(kWindowKeys[I].window, false, false, true);
        s_windowKeys[I].on = opened && opened->isActive();
    }
    template <int I> void beginWindowKeyClose(GroundScene &) { CuiActionManager::performAction(kWindowKeys[I].action, Unicode::String()); }
    template <int I> void endWindowKeyClose(GroundScene &)
    {
        CuiMediator *const closed = CuiMediatorFactory::getInWorkspace(kWindowKeys[I].window, false, false, true);
        s_windowKeys[I].off = !closed || !closed->isActive();
        record("windowKey.%s answered=%d opens=%d closes=%d effectors=%u", kWindowKeys[I].action, s_windowKeys[I].answered ? 1 : 0, s_windowKeys[I].on ? 1 : 0, s_windowKeys[I].off ? 1 : 0,
               static_cast<unsigned>(UIManager::gUIManager().GetEffectorCount()));
    }
    void endWindowKeys(GroundScene &)
    {
        int toggled = 0;
        for (int i = 0; i < kWindowKeyCount; ++i)
            if (s_windowKeys[i].answered && s_windowKeys[i].on && s_windowKeys[i].off)
                ++toggled;
        char detail[80];
        std::snprintf(detail, sizeof(detail), "toggled=%d of %d", toggled, kWindowKeyCount);
        check("windowKeysToggle", toggled == kWindowKeyCount, detail);
    }

    // the mmo scheme: W A S D are movement keys
    void beginMmoScheme(GroundScene &)
    {
        const bool ok = InputScheme::resetFromType("mmo", true);
        record("mmoScheme applied=%d held=%p", ok ? 1 : 0, static_cast<void *>(InputScheme::getGroundInputMap()));
    }
    void beginHoldW(GroundScene &scene)
    {
        markStart(scene);
        keyDown(kKeyW, 'w');
    }
    void endHoldW(GroundScene &) { keyUp(kKeyW); }
    void endWasdMoves(GroundScene &scene)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "moved=%.3f transforms=%d focus=%s input=[%s]", horizontalDistance(scene), s_dataTransforms - s_state.startTransforms, focusPath().c_str(),
                      inputText().c_str());
        check("mmoWMoves", horizontalDistance(scene) > 0.2f && !chatInputHasFocus(), detail);
    }


    // modal chat (the mmo scheme): Enter starts the chat, the keyboard belongs to the line until Enter sends it
    void endMmoEnterStartsChat(GroundScene &)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "focus=%s chatPageEnabled=%d input=[%s]", focusPath().c_str(), chatPageEnabled() ? 1 : 0, inputText().c_str());
        check("mmoEnterStartsChat", chatInputHasFocus(), detail);
    }
    void debugState(GroundScene &scene)
    {
        std::string bound = "<none>";
        if (InputMap *const map = scene.getGroundInputMap())
        {
            InputMap::BindInfo info(0, InputMap::IT_Key, kKeyEnter);
            if (const InputMap::Command *const cmd = map->getCommandByBinding(info))
                bound = cmd->name;
        }
        record("debug focus=%s chatPageEnabled=%d pointer=%d enterBound=%s queued=%d", focusPath().c_str(), chatPageEnabled() ? 1 : 0, CuiManager::getPointerInputActive() ? 1 : 0, bound.c_str(),
               scene.getGroundInputMap() && scene.getGroundInputMap()->getMessageQueue() ? scene.getGroundInputMap()->getMessageQueue()->getNumberOfMessages() : -1);
    }
    void beginTypeHi(GroundScene &scene)
    {
        markStart(scene);
        keyDown(35, 'h');
        keyUp(35);
        keyDown(23, 'i');
        keyUp(23);
    }
    void endTypeHi(GroundScene &)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "focus=%s input=[%s]", focusPath().c_str(), inputText().c_str());
        check("mmoTypes", chatInputHasFocus() && inputText() == "hi", detail);
    }
    void endWInChat(GroundScene &scene)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "moved=%.3f input=[%s] focus=%s", horizontalDistance(scene), inputText().c_str(), focusPath().c_str());
        check("mmoWTypesInChat", horizontalDistance(scene) < 0.05f && inputText() == "hiw", detail);
    }
    void endMmoEnterSends(GroundScene &)
    {
        const std::string params = narrow(UIString(s_lastCommandParams.begin(), s_lastCommandParams.end()));
        char detail[360];
        std::snprintf(detail, sizeof(detail), "enqueues=%d hash=%08x params=[%s] input=[%s] focus=%s", s_commandEnqueues - s_state.startEnqueues, s_lastCommandHash, params.c_str(),
                      inputText().c_str(), focusPath().c_str());
        const bool ok = s_commandEnqueues - s_state.startEnqueues == 1 && s_lastCommandHash == 0x7c8d63d4u && params.size() >= 3 && params.compare(params.size() - 3, 3, "hiw") == 0 &&
                        inputText().empty() && !chatInputHasFocus();
        check("mmoEnterSends", ok, detail);
    }
    void endMmoWAfterChat(GroundScene &scene)
    {
        char detail[200];
        std::snprintf(detail, sizeof(detail), "moved=%.3f transforms=%d focus=%s", horizontalDistance(scene), s_dataTransforms - s_state.startTransforms, focusPath().c_str());
        check("mmoWMovesAfterChat", horizontalDistance(scene) > 0.2f && !chatInputHasFocus(), detail);
    }


    // mouse look: a mouse movement past the dead zone turns the chase camera (CuiIoWin::processMouseMove -> the mouse tracker -> GroundSceneInput::mouseLook)
    float s_yawBefore = 0.0f, s_headingBefore = 0.0f;
    float headingOf(GroundScene &scene)
    {
        const Vector k = scene.getPlayer()->getTransform_o2w().getLocalFrameK_p();
        return std::atan2(k.x, k.z);
    }
    void beginMouseLook(GroundScene &scene)
    {
        s_yawBefore = scene.getChaseCamera()->getYaw();
        s_headingBefore = headingOf(scene);
        // what the window delivers for a mouse move: WM_MOUSEMOVE (the OS cursor, which the UI keeps in the dead zone and warps back) and the DirectInput delta
        for (int i = 0; i < 8; ++i)
        {
            IoWinManager::queueSetSystemMouseCursorPosition(740 + i * 10, 360);
            IoWinManager::queueMouseTranslateX(0, 120.0f);
        }
    }
    void endMouseLook(GroundScene &scene)
    {
        const float yaw = scene.getChaseCamera()->getYaw();
        const float heading = headingOf(scene);
        char detail[400];
        UIPoint cursor(0, 0);
        UIRect zone;
        if (CuiIoWin *const io = CuiManager::getIoWin())
        {
            io->getCursorLocation(cursor);
            zone = io->getDeadZone();
        }
        std::snprintf(detail, sizeof(detail), "cameraYaw %.4f -> %.4f playerHeading %.4f -> %.4f deadZone=%d pointer=%d cursor=(%ld,%ld) zone=(%ld,%ld,%ld,%ld) capturedX=%d capturedY=%d look=%d", s_yawBefore, yaw,
                      s_headingBefore, heading, CuiIoWin::getDeadZoneSize(), CuiManager::getPointerInputActive() ? 1 : 0, cursor.x, cursor.y, zone.left, zone.top, zone.right, zone.bottom,
                      CuiManager::getPointerMotionCapturedByUiX() ? 1 : 0, CuiManager::getPointerMotionCapturedByUiY() ? 1 : 0, static_cast<int>(CuiIoWin::getMouseLookState()));
        check("mouseLookTurns", std::fabs(yaw - s_yawBefore) > 0.01f || std::fabs(heading - s_headingBefore) > 0.01f, detail);
    }

    void beginSwgScheme(GroundScene &)
    {
        const bool ok = InputScheme::resetFromType("swg", true);       // the scheme the script found is put back: the choice is saved in the option files
        record("swgScheme applied=%d", ok ? 1 : 0);
    }

    // ---- placing a structure live -----------------------------------------------------------------------------------------------------------------------------
    // The server's EnterStructurePlacementModeMessage (Core3 sends it when a deed is used: opcode 0xE8A54DC1, the deed's id, the template path) is emitted exactly as
    // ClientGameNetworkConnection::onReceive does (the packed bytes as a Message<ByteStream> through an Emitter); the HUD window manager opens the
    // "StructurePlacement" window and gives it the deed.  Then the user's mouse and keys: the cursor aims the placement camera, Page Down rotates, a left click places
    // (the placeStructure command) or is refused by the lot checks, Escape cancels.
    const int64_t kPlacementDeedId = 8589934599LL;
    const char *const kPlacementTemplate = "object/building/player/shared_player_house_corellia_small_style_01.iff";
    const int kKeyPageDown = 209;
    int s_placementOldCamera = -1;
    int s_placementBeforeEnqueues = 0;
    bool s_placementCanPlace = false;
    Vector s_placementLocation(0.0f, 0.0f, 0.0f);

    SwgCuiStructurePlacement *placementWindow() { return dynamic_cast<SwgCuiStructurePlacement *>(CuiMediatorFactory::get(SwgCuiStructurePlacement::MediatorName, false)); }

    void beginPlacementEnter(GroundScene &scene)
    {
        s_placementOldCamera = scene.getCurrentCameraIndex();
        const EnterStructurePlacementModeMessage message(kPlacementDeedId, kPlacementTemplate);
        const GameMessageEnvelope envelope(message);
        const MessageDispatch::Emitter emitter;
        emitter.emitMessage(envelope);
    }
    void endPlacementEnter(GroundScene &scene)
    {
        SwgCuiStructurePlacement *const window = placementWindow();
        StructurePlacementCamera *const camera = scene.getPlacementCamera();
        CuiMediator *const hud = groundHud();
        char detail[420];
        std::snprintf(detail, sizeof(detail), "window=%d active=%d deed=%lld footprint=%d object=%d camera=%d currentCamera=%d cameraActive=%d cameraFootprint=%d cameraObject=%d oldView=%d hudActive=%d",
                      window ? 1 : 0, window && window->isActive() ? 1 : 0,
                      window ? static_cast<long long>(window->getDeedNetworkId().getValue()) : -1LL, window && window->getStructureFootprint() ? 1 : 0,
                      window && window->getStructureObject() ? 1 : 0, camera ? 1 : 0, scene.getCurrentCameraIndex(), camera && camera->isActive() ? 1 : 0,
                      camera && window && camera->getStructureFootprint() == window->getStructureFootprint() && camera->getStructureFootprint() ? 1 : 0,
                      camera && window && camera->getStructureObject() == window->getStructureObject() && camera->getStructureObject() ? 1 : 0, window ? window->getOldView() : -1,
                      hud && hud->isActive() ? 1 : 0);
        const bool ok = window && window->isActive() && window->getDeedNetworkId().getValue() == kPlacementDeedId && window->getStructureFootprint() && window->getStructureObject() && camera &&
                        scene.getCurrentCameraIndex() == GroundScene::CI_6 && camera->isActive() && camera->getStructureFootprint() == window->getStructureFootprint() &&
                        camera->getStructureObject() == window->getStructureObject() && window->getOldView() == s_placementOldCamera && hud && !hud->isActive();
        check("placementEnters", ok, detail);
    }

    // the footprint outline of the deed's structure (ClientStructureFootprintObject, as attach it) at the aimed location on the real terrain: StructureSeams
    // gives it the lot size and a RibbonAppearance, and resetBoundary puts every ribbon point the outline file's height offset above the terrain
    // height there (TerrainObject::getHeight).  The expectation is read back from the terrain, not from the outline code.
    void checkOutlineFollowsTerrain(const StructureFootprint *footprint, const Vector &location)
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        int points = 0, onTerrain = 0;
        float worst = 0.0f;
        bool ribbon = false;
        const float offset = ClientStructureFootprintObject::getSettings().heightOffset;
        if (footprint && terrain)
        {
            ClientStructureFootprintObject *const outline = new ClientStructureFootprintObject(footprint);
            outline->setPosition_p(location);
            outline->resetBoundary();
            Object *const ribbonObject = outline->getRibbonObject();
            const RibbonAppearance *const appearance = ribbonObject ? dynamic_cast<const RibbonAppearance *>(ribbonObject->getAppearance()) : nullptr;
            if (appearance)
            {
                ribbon = true;
                const RibbonAppearance::PointList &list = appearance->getPointList();
                for (size_t i = 0; i < list.size(); ++i)
                {
                    const Vector world = outline->getTransform_o2w().rotateTranslate_l2p(list[i]);
                    float height = 0.0f;
                    if (!terrain->getHeight(world, height))
                        continue;
                    ++points;
                    const float difference = std::fabs(world.y - (height + offset));
                    if (difference > worst)
                        worst = difference;
                    if (difference < 0.01f)
                        ++onTerrain;
                }
            }
            delete outline;
        }
        char detail[200];
        std::snprintf(detail, sizeof(detail), "ribbon=%d points=%d onTerrain=%d worst=%.4f heightOffset=%.2f", ribbon ? 1 : 0, points, onTerrain, worst, offset);
        check("placementOutlineFollowsTerrain", ribbon && points >= 4 && onTerrain == points, detail);
    }

    // the cursor over the middle of the screen: the placement camera's drawScene picks the terrain lot under it
    void beginPlacementAim(GroundScene &)
    {
        IoWinManager::queueSetSystemMouseCursorPosition(Graphics::getCurrentRenderTargetWidth() / 2, Graphics::getCurrentRenderTargetHeight() / 2);
        IoWinManager::queueMouseTranslateX(0, 0.0f);
    }
    void endPlacementAim(GroundScene &scene)
    {
        StructurePlacementCamera *const camera = scene.getPlacementCamera();
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        const Vector player = scene.getPlayer()->getPosition_w();
        s_placementLocation = camera ? camera->getCreateLocation() : Vector::zero;
        float terrainHeight = 0.0f;
        const bool hasHeight = terrain && terrain->getHeight(s_placementLocation, terrainHeight);
        const float dx = s_placementLocation.x - player.x, dz = s_placementLocation.z - player.z;
        const float distance = std::sqrt(dx * dx + dz * dz);
        // how much of the neighbourhood the real LotManager would let the footprint stand on (a diagnostic of the world the replay is in: 25 x 25 lots around the player)
        int acceptingLots = 0, scannedLots = 0;
        SwgCuiStructurePlacement *const window = placementWindow();
        const LotManager *const lotManager = World::getConstLotManager();
        if (window && window->getStructureFootprint() && terrain && lotManager)
            for (int lotZ = -12; lotZ <= 12; ++lotZ)
                for (int lotX = -12; lotX <= 12; ++lotX)
                {
                    float scanHeight = 0.0f;
                    ++scannedLots;
                    if (lotManager->canPlace(window->getStructureFootprint(), terrain->calculateChunkX(player) + lotX, terrain->calculateChunkZ(player) + lotZ, RT_0, scanHeight, true))
                        ++acceptingLots;
                }
        char detail[360];
        std::snprintf(detail, sizeof(detail), "location=(%.2f,%.2f,%.2f) terrainHeight=%.2f hasHeight=%d distanceToPlayer=%.1f pivot=(%.1f,%.1f,%.1f) acceptingLots=%d/%d", s_placementLocation.x, s_placementLocation.y,
                      s_placementLocation.z, terrainHeight, hasHeight ? 1 : 0, distance, camera ? camera->getPivot().x : 0.0f, camera ? camera->getPivot().y : 0.0f, camera ? camera->getPivot().z : 0.0f,
                      acceptingLots, scannedLots);
        // the location is a terrain lot centre near the player (the server refuses placements more than 100 m away) and not the zero vector of a camera that never drew
        check("placementTracksGround", camera && hasHeight && (s_placementLocation.x != 0.0f || s_placementLocation.z != 0.0f) && distance < 100.0f, detail);
        checkOutlineFollowsTerrain(window ? window->getStructureFootprint() : nullptr, s_placementLocation);
    }

    void beginPlacementRotate(GroundScene &) { keyDown(kKeyPageDown, 0); }
    void beginPlacementRotateUp(GroundScene &) { keyUp(kKeyPageDown); }
    void endPlacementRotate(GroundScene &scene)
    {
        SwgCuiStructurePlacement *const window = placementWindow();
        StructurePlacementCamera *const camera = scene.getPlacementCamera();
        float heading = 0.0f;
        if (window && window->getStructureObject())
        {
            const Vector k = window->getStructureObject()->getTransform_o2p().getLocalFrameK_p();
            heading = std::atan2(k.x, k.z);
        }
        char detail[200];
        std::snprintf(detail, sizeof(detail), "window=%d camera=%d structureHeading=%.4f", window ? static_cast<int>(window->getRotationType()) : -1, camera ? static_cast<int>(camera->getRotation()) : -1, heading);
        check("placementRotates", window && camera && window->getRotationType() == RT_90 && camera->getRotation() == RT_90 && std::fabs(heading - 1.5707964f) < 0.01f, detail);
    }

    // the cursor over a grid of screen positions (3 x 4): the lots under it differ, and the real LotManager answers for each; the click goes to the first position that accepts the footprint
    // at the chosen rotation (the world the replay starts in is a city: the lot under the middle of the screen may be refused)
    const int kProbeCount = 12;
    int s_probeAccepted = 0, s_probeBestX = -1, s_probeBestY = -1;
    std::set<std::pair<int, int> > s_probeLots;
    // the cursor of the UI is read back from the CUI window
    void cursorLocation(int &x, int &y)
    {
        UIPoint cursor(0, 0);
        if (CuiIoWin *const io = CuiManager::getIoWin())
            io->getCursorLocation(cursor);
        x = static_cast<int>(cursor.x);
        y = static_cast<int>(cursor.y);
    }
    void moveCursorTo(int x, int y)
    {
        // the system cursor of the window (sets it, MouseCursor follows) and the mouse move the window procedure follows it with: the UI sees a MouseMove at the new place
        IoWinManager::queueSetSystemMouseCursorPosition(x, y);
        IoWinManager::queueMouseTranslateX(0, 0.0f);
    }
    void probeCursor(int index, int &x, int &y)
    {
        x = Graphics::getCurrentRenderTargetWidth() * (1 + index % 3) / 4;
        y = Graphics::getCurrentRenderTargetHeight() * (1 + index / 3) / 5;
    }
    template <int I> void beginPlacementProbe(GroundScene &)
    {
        int x, y;
        probeCursor(I, x, y);
        moveCursorTo(x, y);
    }
    template <int I> void endPlacementProbe(GroundScene &scene)
    {
        SwgCuiStructurePlacement *const window = placementWindow();
        StructurePlacementCamera *const camera = scene.getPlacementCamera();
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        const LotManager *const lotManager = World::getConstLotManager();
        if (!window || !camera || !terrain || !lotManager || !window->getStructureFootprint())
            return;
        const Vector location = camera->getCreateLocation();
        const int lotX = terrain->calculateChunkX(location), lotZ = terrain->calculateChunkZ(location);
        float height = location.y;
        const bool ok = lotManager->canPlace(window->getStructureFootprint(), lotX, lotZ, window->getRotationType(), height, true);
        s_probeLots.insert(std::make_pair(lotX, lotZ));
        if (ok)
        {
            ++s_probeAccepted;
            if (s_probeBestX < 0)
                probeCursor(I, s_probeBestX, s_probeBestY);
        }
        int cx, cy;
        cursorLocation(cx, cy);
        record("placementProbe %d cursor=(%d,%d) cameraMouse=(%d,%d) lot=(%d,%d) accepted=%d", I, cx, cy, camera->getMouseX(), camera->getMouseY(), lotX, lotZ, ok ? 1 : 0);
    }
    void beginPlacementAimBest(GroundScene &)
    {
        char detail[160];
        std::snprintf(detail, sizeof(detail), "accepted=%d of %d distinctLots=%d best=(%d,%d)", s_probeAccepted, kProbeCount, static_cast<int>(s_probeLots.size()), s_probeBestX, s_probeBestY);
        // every cursor position of the grid picked another terrain lot (the camera follows the mouse)
        check("placementCursorTracks", static_cast<int>(s_probeLots.size()) >= kProbeCount / 2, detail);
        if (s_probeBestX >= 0)
            moveCursorTo(s_probeBestX, s_probeBestY);
    }

    // a left click: placed when the real LotManager lets the footprint stand on the lot under the camera (the placeStructure command), refused otherwise
    void beginPlacementClick(GroundScene &scene)
    {
        s_placementBeforeEnqueues = s_commandEnqueues;
        s_placementLocation = scene.getPlacementCamera() ? scene.getPlacementCamera()->getCreateLocation() : Vector::zero;
        SwgCuiStructurePlacement *const window = placementWindow();
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        const LotManager *const lotManager = World::getConstLotManager();
        s_placementCanPlace = false;
        if (window && window->getStructureFootprint() && terrain && lotManager)
        {
            float height = s_placementLocation.y;
            s_placementCanPlace = lotManager->canPlace(window->getStructureFootprint(), terrain->calculateChunkX(s_placementLocation), terrain->calculateChunkZ(s_placementLocation), window->getRotationType(), height, true);
        }
        IoWinManager::queueMouseButtonDown(0, 0);
    }
    void beginPlacementClickUp(GroundScene &) { IoWinManager::queueMouseButtonUp(0, 0); }
    void endPlacementClick(GroundScene &scene)
    {
        SwgCuiStructurePlacement *const window = placementWindow();
        CuiMediator *const hud = groundHud();
        const int sent = s_commandEnqueues - s_placementBeforeEnqueues;
        const std::string params = narrow(UIString(s_lastCommandParams.begin(), s_lastCommandParams.end()));
        char expected[200];
        std::snprintf(expected, sizeof(expected), "%lld %1.2f %1.2f %i", static_cast<long long>(kPlacementDeedId), static_cast<double>(s_placementLocation.x), static_cast<double>(s_placementLocation.z),
                      static_cast<int>(RT_90));
        char detail[600];
        std::snprintf(detail, sizeof(detail), "canPlace=%d sent=%d hash=%08x params=[%s] expected=[%s] windowActive=%d camera=%d hudActive=%d", s_placementCanPlace ? 1 : 0, sent, s_lastCommandHash, params.c_str(), expected,
                      window && window->isActive() ? 1 : 0, scene.getCurrentCameraIndex(), hud && hud->isActive() ? 1 : 0);
        bool ok;
        if (s_placementCanPlace)
            ok = sent == 1 && s_lastCommandHash == Crc::normalizeAndCalculate("placeStructure") && params == expected && (!window || !window->isActive()) &&
                 scene.getCurrentCameraIndex() == s_placementOldCamera && hud && hud->isActive();
        else
            ok = sent == 0 && window && window->isActive() && scene.getCurrentCameraIndex() == GroundScene::CI_6;       // refused: the mode goes on
        check("placementClick", ok, detail);
    }

    void beginPlacementEscape(GroundScene &)
    {
        if (SwgCuiStructurePlacement *const window = placementWindow())
            if (window->isActive())
                keyDown(kKeyEscape, 0);
    }
    void beginPlacementEscapeUp(GroundScene &) { keyUp(kKeyEscape); }
    void endPlacementEnds(GroundScene &scene)
    {
        SwgCuiStructurePlacement *const window = placementWindow();
        CuiMediator *const hud = groundHud();
        char detail[240];
        std::snprintf(detail, sizeof(detail), "windowActive=%d camera=%d (old %d) hudActive=%d enqueues=%d", window && window->isActive() ? 1 : 0, scene.getCurrentCameraIndex(), s_placementOldCamera,
                      hud && hud->isActive() ? 1 : 0, s_commandEnqueues - s_placementBeforeEnqueues);
        check("placementEnds", window && !window->isActive() && scene.getCurrentCameraIndex() == s_placementOldCamera && hud && hud->isActive() && s_commandEnqueues - s_placementBeforeEnqueues <= 1, detail);
    }

    const Step s_steps[] = {
        { "settle", 20, nullptr, nullptr },
        { "arrowsMove", 2, beginHoldUp, endHoldUp, walked },
        { "arrowsMoveCheck", 2, nullptr, endArrowsMove },
        { "settleAfterArrows", 60, nullptr, nullptr, atRest },
        { "typeWasd", 8, beginTypeWasd, endTypeWasd },
        { "arrowInChat", 2, beginHoldUp, endArrowInChat, walkedInChat },
        { "arrowInChatUp", 60, endHoldUp, nullptr, atRest },
        { "enterDown", 3, beginEnter, beginEnterUp },
        { "enterUp", 8, nullptr, endEnterSends },
        { "walkAfterEnter", 2, beginHoldUp, endHoldUp, walked },
        { "walkAfterEnterCheck", 2, nullptr, endWalkAfterEnter },
        { "settleAfterWalk", 60, nullptr, nullptr, atRest },
        { "startChatRoute", 6, beginStartChatRoute, endStartChatRoute },
        { "escapeDown", 3, beginEscape, beginEscapeUp },
        { "escapeUp", 4, nullptr, nullptr },
        { "escapeAgainDown", 3, beginEscape, beginEscapeUp },
        { "escapeAgainUp", 6, nullptr, endEscape },
        { "escapeWorldDown", 3, beginShiftEscape, beginShiftEscapeUp },
        { "escapeWorldUp", 6, nullptr, endEscapeInWorld },
        { "gameMenuEscapeAgainDown", 3, beginShiftEscape, beginShiftEscapeUp },
        { "gameMenuEscapeAgainUp", 6, nullptr, endEscapeAgainInMenu },
        { "gameMenuResume", 4, beginResumeGameMenu, endResumeGameMenu },
        { "windowKey0Open", 4, beginWindowKeyOpen<0>, endWindowKeyOpen<0> },
        { "windowKey0Close", 4, beginWindowKeyClose<0>, endWindowKeyClose<0> },
        { "windowKey1Open", 4, beginWindowKeyOpen<1>, endWindowKeyOpen<1> },
        { "windowKey1Close", 4, beginWindowKeyClose<1>, endWindowKeyClose<1> },
        { "windowKey2Open", 4, beginWindowKeyOpen<2>, endWindowKeyOpen<2> },
        { "windowKey2Close", 4, beginWindowKeyClose<2>, endWindowKeyClose<2> },
        { "windowKey3Open", 4, beginWindowKeyOpen<3>, endWindowKeyOpen<3> },
        { "windowKey3Close", 4, beginWindowKeyClose<3>, endWindowKeyClose<3> },
        { "windowKey4Open", 4, beginWindowKeyOpen<4>, endWindowKeyOpen<4> },
        { "windowKey4Close", 4, beginWindowKeyClose<4>, endWindowKeyClose<4> },
        { "windowKey5Open", 4, beginWindowKeyOpen<5>, endWindowKeyOpen<5> },
        { "windowKey5Close", 4, beginWindowKeyClose<5>, endWindowKeyClose<5> },
        { "windowKey6Open", 4, beginWindowKeyOpen<6>, endWindowKeyOpen<6> },
        { "windowKey6Close", 4, beginWindowKeyClose<6>, endWindowKeyClose<6> },
        { "windowKeys", 1, nullptr, endWindowKeys },
        { "mouseLook", 10, beginMouseLook, endMouseLook },
        { "mmoScheme", 4, beginMmoScheme, nullptr },
        { "mmoW", 2, beginHoldW, endHoldW, walked },
        { "mmoWCheck", 2, nullptr, endWasdMoves },
        { "mmoSettle", 60, nullptr, nullptr, atRest },
        { "mmoEnterDown", 3, beginEnter, debugState },
        { "mmoEnterHeld", 2, nullptr, beginEnterUp },
        { "mmoEnterUp", 8, nullptr, endMmoEnterStartsChat },
        { "mmoType", 8, beginTypeHi, endTypeHi },
        { "mmoWInChat", 40, beginHoldW, endWInChat, heldAsLongAsAWalk },
        { "mmoWInChatUp", 6, endHoldW, nullptr },
        { "mmoEnter2Down", 3, beginEnter, beginEnterUp },
        { "mmoEnter2Up", 8, nullptr, endMmoEnterSends },
        { "mmoWAfterChat", 2, beginHoldW, endHoldW, walked },
        { "mmoWAfterChatCheck", 2, nullptr, endMmoWAfterChat },
        { "swgScheme", 4, beginSwgScheme, nullptr },
        { "placementEnter", 12, beginPlacementEnter, endPlacementEnter },
        { "placementAim", 30, beginPlacementAim, endPlacementAim },
        { "placementRotateDown", 3, beginPlacementRotate, beginPlacementRotateUp },
        { "placementRotateUp", 12, nullptr, endPlacementRotate },
        { "placementProbe0", 5, beginPlacementProbe<0>, endPlacementProbe<0> },
        { "placementProbe1", 5, beginPlacementProbe<1>, endPlacementProbe<1> },
        { "placementProbe2", 5, beginPlacementProbe<2>, endPlacementProbe<2> },
        { "placementProbe3", 5, beginPlacementProbe<3>, endPlacementProbe<3> },
        { "placementProbe4", 5, beginPlacementProbe<4>, endPlacementProbe<4> },
        { "placementProbe5", 5, beginPlacementProbe<5>, endPlacementProbe<5> },
        { "placementProbe6", 5, beginPlacementProbe<6>, endPlacementProbe<6> },
        { "placementProbe7", 5, beginPlacementProbe<7>, endPlacementProbe<7> },
        { "placementProbe8", 5, beginPlacementProbe<8>, endPlacementProbe<8> },
        { "placementProbe9", 5, beginPlacementProbe<9>, endPlacementProbe<9> },
        { "placementProbe10", 5, beginPlacementProbe<10>, endPlacementProbe<10> },
        { "placementProbe11", 5, beginPlacementProbe<11>, endPlacementProbe<11> },
        { "placementAimBest", 6, beginPlacementAimBest, nullptr },
        { "placementClickDown", 3, beginPlacementClick, beginPlacementClickUp },
        { "placementClickUp", 12, nullptr, endPlacementClick },
        { "placementEscapeDown", 3, beginPlacementEscape, beginPlacementEscapeUp },
        { "placementEscapeUp", 12, nullptr, endPlacementEnds },
    };

    int s_step = 0;
    int s_stepFrame = 0;
    ScriptSettle::Gate s_settle;      // the "settle" step also waits for the asynchronous loader to be idle (ScriptSettle.h)

    // SWG_INPUT_SCRIPT_TRACE=1 (test diagnostics, off by default) records one "trace" line a frame (the frame time, the game time, the player's position, the
    // keyboard state of the UI, the focus, the IoWin stack, the ground input map's queued messages and held buttons) and, when a wait gives up, the objects near the player
    bool traceOn()
    {
        static const char *const value = std::getenv("SWG_INPUT_SCRIPT_TRACE");
        return value && value[0] == '1';
    }

    void traceObjectsNearPlayer(GroundScene &scene)
    {
        const Vector p = scene.getPlayer()->getPosition_w();
        int shown = 0;
        for (int list = WOL_Tangible; list <= WOL_TangibleNotTargetable && shown < 20; ++list)
            for (int i = 0; i < World::getNumberOfObjects(list) && shown < 20; ++i)
            {
                const Object *const o = World::getConstObject(list, i);
                if (!o || o == scene.getPlayer())
                    continue;
                const Vector q = o->getPosition_w();
                const float distance = std::sqrt((q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z));
                const Appearance *const appearance = o->getAppearance();
                const Sphere *const sphere = appearance ? appearance->getSphere() : nullptr;
                const float radius = sphere ? sphere->getRadius() : 0.0f;
                if (distance - radius > 3.0f)
                    continue;
                ++shown;
                record("near list=%d distance=%.2f radius=%.2f pos=(%.2f,%.2f,%.2f) template=%s appearance=%s", list, distance, radius, q.x, q.y, q.z,
                       o->getObjectTemplateName() ? o->getObjectTemplateName() : "-",
                       appearance && appearance->getAppearanceTemplateName() ? appearance->getAppearanceTemplateName() : "-");
            }
    }

    void traceFrame(GroundScene &scene)
    {
        std::string stack;
        for (const IoWin *w = IoWinManager::top; w; w = w->getNext())
            stack += std::string(w->getDebugName() ? w->getDebugName() : "?") + ">";
        std::string held, queued;
        int count = -1;
        if (InputMap *const map = scene.getGroundInputMap())
        {
            std::vector<std::string> lines;
            map->getRepeatDebug(lines);
            for (size_t i = 0; i < lines.size(); ++i)
                if (!lines[i].empty() && lines[i][0] == 'B')
                    held += "[" + lines[i] + "]";
            if (const MessageQueue *const queue = map->getMessageQueue())
            {
                count = queue->getNumberOfMessages();
                for (int i = 0; i < count && i < 8; ++i)
                {
                    int message = 0;
                    float value = 0.0f;
                    queue->getMessage(i, &message, &value);
                    char text[32];
                    std::snprintf(text, sizeof(text), "%d:%.2f,", message, value);
                    queued += text;
                }
            }
        }
        CuiIoWin *const io = CuiManager::getIoWin();
        const Vector p = scene.getPlayer()->getPosition_w();
        record("trace %s f=%d dt=%.4f game=%.3f pos=(%.3f,%.3f) kb=%d focus=%s stack=%s queue=%d{%s} held=%s", s_steps[s_step].name, s_stepFrame, Clock::frameTime(),
               Game::getElapsedTime(), p.x, p.z, io && io->getKeyboardInputActive() ? 1 : 0, focusPath().c_str(), stack.c_str(), count, queued.c_str(), held.c_str());
    }
}

void CuiInputScript::setReportPath(const std::string &path) { s_reportPath = path; }

bool CuiInputScript::frame(int frame, GroundScene &scene)
{
    if (frame == 0)
    {
        ControllerWireBridge::install(&sink);
        SetUnhandledExceptionFilter(&crashFilter);
        scene.setCurrentCamera(GroundScene::CI_freeChase);   // the camera of a played scene (the replay looks through the free camera for its shots)
        s_step = 0;
        s_stepFrame = 0;
        s_settle.reset();
        s_restFrames = 0;
        s_restSinceSeconds = Game::getElapsedTime();
        s_lastWalkSeconds = 0.0f;
        std::string wBound = "<none>";
        if (InputMap *const map = scene.getGroundInputMap())
        {
            InputMap::BindInfo info(0, InputMap::IT_Key, kKeyW);
            if (const InputMap::Command *const cmd = map->getCommandByBinding(info))
                wBound = cmd->name;
        }
        record("start groundMapShared=%d focus=%s keyW=%s", scene.groundInputMapIsShared() ? 1 : 0, focusPath().c_str(), wBound.c_str());
    }
    if (!scene.getPlayer())
    {
        record("failure=the scene has no player");
        flush();
        return false;
    }
    if (s_step >= static_cast<int>(sizeof(s_steps) / sizeof(s_steps[0])))
    {
        record("done");
        flush();
        return false;
    }
    trackRest(scene);
    if (traceOn())
        traceFrame(scene);
    const Step &step = s_steps[s_step];
    if (s_stepFrame == 0)
        s_stepStartSeconds = Game::getElapsedTime();
    if (s_stepFrame == 0 && step.begin)
        step.begin(scene);
    ++s_stepFrame;
    if (s_stepFrame >= step.frames)
    {
        if (s_step == 0 && !s_settle.mayLeave())
            return true;                                    // the frames of the settle step are over, the loader is not: one more frame
        if (step.until)
        {
            // the step waits for the client's state (a walk shown, the player at rest, W held as long as a walk needed), within a bound
            const float waited = Game::getElapsedTime() - s_stepStartSeconds;
            const bool reached = step.until(scene);
            if (!reached && waited < kUntilMaxSeconds && s_stepFrame < kUntilMaxFrames)
                return true;
            if (reached && (step.until == &walked || step.until == &walkedInChat))
                s_lastWalkSeconds = waited;
            record("wait.%s frames=%d seconds=%.3f reached=%d", step.name, s_stepFrame, static_cast<double>(waited), reached ? 1 : 0);
            if (!reached && traceOn())
                traceObjectsNearPlayer(scene);
        }
        if (step.end)
            step.end(scene);
        ++s_step;
        s_stepFrame = 0;
    }
    return true;
}
