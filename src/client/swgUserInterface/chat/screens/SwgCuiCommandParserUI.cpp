// SwgCuiCommandParserUI.cpp -- see SwgCuiCommandParserUI.h.
#include "SwgCuiCommandParserUI.h"

#include "CuiChatExternals.h"
#include "UIBaseObject.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UITypeID.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>
#include <list>
#include <set>
#include <string>

namespace
{
    typedef CommandParser::String_t String_t;
    typedef CommandParser::StringVector_t StringVector_t;
    typedef SwgCuiCommandParserUI Self;

    Self::Host s_host;

    // the "ui" table (the production rows), built at start-up by the initialiser
    const CommandParser::CmdInfo s_uiTable[] = {
        { "reticleDeadZone", 0, "[<x> [y]]", "Get or set the HUD reticle dead zone." },
        { "cameraInertia", 0, "[float]", "Get or set the game camera static inertia." },
        { "action", 1, "<string>", "Perform a ui action by name." },
        { "hudReset", 0, "", "Reset hud positions & sizes (not toolbar etc...)." },
        { "palette", 0, "[palette]", "Set ui palette" },
        { "pointerModeMouseCamera", 0, "[0/1]", "Enable or toggle" },
        { "inputScheme", 0, "[scheme]", "Reset or list" },
        { "reticleSelect", 1, "[reticle #]", "Select the current reticle." },
        { "radarSelect", 1, "[radar #]", "Select the current reticle." },
        { "", 0, "", "" } };

    // the "chatBubble" table
    const CommandParser::CmdInfo s_chatBubbleTable[] = {
        { "durationScale", 0, "[scale]", "Duration Multiplier." },
        { "durationMin", 0, "[min seconds]", "Duration in seconds." },
        { "durationMax", 0, "[max seconds]", "Duration in seconds." },
        { "enabled", 1, "<1|0>", "Enable." },
        { "minimized", 1, "<1|0>", "Minimize." },
        { "", 0, "", "" } };

    void missing(const char *what)
    {
        char text[160];
        std::snprintf(text, sizeof(text), "SwgCuiCommandParserUI: %s", what);
        CuiChatExternals::unimplemented(text);
    }

    const String_t &arg(const StringVector_t &argv, size_t i)
    {
        static const String_t empty;
        return i < argv.size() ? argv[i] : empty;
    }
    std::string narrowArg(const StringVector_t &argv, size_t i) { return Unicode::wideToNarrow(arg(argv, i)); }
    int toInt(const String_t &s) { return std::atoi(Unicode::wideToNarrow(s).c_str()); }                      // atoi of the narrowed text
    float toFloat(const String_t &s) { return static_cast<float>(std::atof(Unicode::wideToNarrow(s).c_str())); }

    // the one shared 128 byte buffer of the original; the text is narrowed into the result

    String_t formatText(const char *format, double a)
    {
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), format, a);
        return Unicode::narrowToWide(buffer);
    }

    UIBaseObject *uiRoot()
    {
        if (s_host.getUiRoot)
            return s_host.getUiRoot();
        return UIManager::gUIManager().GetRootPage();
    }

    // the object `argv[1]` names below the UI root (the root itself without an argument); null when there is none
    UIBaseObject *findObject(const StringVector_t &argv)
    {
        UIBaseObject *object = uiRoot();
        if (argv.size() > 1 && object)
            object = object->GetObjectFromPath(narrowArg(argv, 1).c_str(), TUIObject);
        return object;
    }
}

Self::Host &Self::host() { return s_host; }
void Self::resetHost() { s_host = Host(); }

const CommandParser::CmdInfo *Self::getCommandTable() { return s_uiTable; }
const CommandParser::CmdInfo *Self::getChatBubbleCommandTable() { return s_chatBubbleTable; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
Self::SwgCuiCommandParserUI() :
    CommandParser("ui", 0, "...", "ui commands", nullptr)
{
    createDelegateCommands(s_uiTable);
    addSubCommand(new MessageBoxParser());
    addSubCommand(new ShowParser());
    addSubCommand(new ChatBubbleParser());
}

bool Self::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *)
{
    if (argv.empty())
        return false;

    if (isCommand(argv[0], "reticleDeadZone"))
    {
        if (argv.size() > 1)
        {
            // the first argument is atoi'd; the second (when there is one) too, else the first again (CuiIoWin::setDeadZone)
            const int x = toInt(argv[1]);
            const int y = argv.size() < 3 ? x : toInt(argv[2]);
            if (s_host.setDeadZone)
                s_host.setDeadZone(x, y);
            else
                missing("CuiIoWin::setDeadZone");
        }
        else
        {
            int width = 0, height = 0;
            if (s_host.getDeadZone)
                s_host.getDeadZone(width, height);
            else
                missing("CuiIoWin::getDeadZone");
            char buffer[128];
            std::snprintf(buffer, sizeof(buffer), "SwgCui reticle deadzone is currently %3d,%3d.\n", width, height);
            result += Unicode::narrowToWide(buffer);
        }
        return true;
    }

    if (isCommand(argv[0], "cameraInertia"))
    {
        if (argv.size() > 1)
        {
            const float f = toFloat(argv[1]);
            if (s_host.setCameraInertia)
                s_host.setCameraInertia(f);
            else
                missing("CuiManager::setCameraInertia");
        }
        else
        {
            float inertia = 0.0f;
            if (s_host.getCameraInertia)
                inertia = s_host.getCameraInertia();
            else
                missing("CuiPreferences::getCameraInertia");
            result += formatText("SwgCui camera static inertia is %5.2f.\n", static_cast<double>(inertia));
        }
        return true;
    }

    if (isCommand(argv[0], "pointerModeMouseCamera"))
    {
        bool b;
        if (argv.size() < 2 || argv[1].empty())
        {
            bool enabled = false;
            if (s_host.getPointerModeMouseCamera)
                enabled = s_host.getPointerModeMouseCamera();
            else
                missing("CuiPreferences::getPointerModeMouseCameraEnabled");
            b = !enabled;
        }
        else
            b = argv[1][0] != '0';
        if (s_host.setPointerModeMouseCamera)
            s_host.setPointerModeMouseCamera(b);
        else
            missing("CuiPreferences::setPointerModeMouseCameraEnabled");
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "SwgCui pointerModeMouseCamera is %s", b ? "enabled" : "disabled");
        result += Unicode::narrowToWide(buffer);
        return true;
    }

    if (isCommand(argv[0], "action"))
    {
        // action name = argv[1], parameters = argv[2..] re-quoted (reconstructString); the answer of the action manager is the answer of the command
        const std::string command = narrowArg(argv, 1);
        String_t parameter;
        reconstructString(argv, 2, argv.size(), true, parameter);
        if (s_host.performAction)
            return s_host.performAction(command, parameter);
        missing("CuiActionManager::performAction");
        return false;
    }

    if (isCommand(argv[0], "hudReset"))
    {
        if (s_host.resetHudSettings)
            s_host.resetHudSettings();
        else
            missing("CuiSettings::resetForPlayer");
        result += Unicode::narrowToWide("HUD will reset after you disconnect and reconnect.\n");
        return true;
    }

    if (isCommand(argv[0], "palette"))
    {
        if (argv.size() == 1)
        {
            std::vector<std::string> names;
            if (s_host.getPaletteNames)
                names = s_host.getPaletteNames();
            else
                missing("CuiPreferences::getPaletteNames");
            result += Unicode::narrowToWide("Available palettes:\n");
            for (size_t i = 0; i < names.size(); ++i)
            {
                result += Unicode::narrowToWide(names[i]);
                result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
            }
            return true;
        }
        bool ok = false;
        if (s_host.setPaletteName)
            ok = s_host.setPaletteName(narrowArg(argv, 1));
        else
            missing("CuiPreferences::setPaletteName");
        result += Unicode::narrowToWide(ok ? "Palette reset." : "No such palette.\n");
        return true;
    }

    if (isCommand(argv[0], "inputScheme"))
    {
        if (argv.size() < 2)
        {
            std::vector<std::string> types;
            if (s_host.getInputSchemes)
                types = s_host.getInputSchemes();
            else
                missing("InputScheme::getSchemeNames");
            result += Unicode::narrowToWide("Available input schemes:\n");
            for (size_t i = 0; i < types.size(); ++i)
            {
                result.append(4, static_cast<Unicode::unicode_char_t>(' '));
                result += Unicode::narrowToWide(types[i]);
                result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
            }
        }
        else
        {
            bool ok = false;
            if (s_host.resetInputScheme)
                ok = s_host.resetInputScheme(narrowArg(argv, 1));
            else
                missing("InputScheme::resetFromType");
            result += Unicode::narrowToWide(ok ? "Input Scheme reset to " : "Input Scheme failed to set ");
            result += argv[1];
            result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
        }
        return true;
    }

    if (isCommand(argv[0], "reticleSelect"))
    {
        if (argv.size() < 2)
            result += Unicode::narrowToWide("Please select a reticle style number.");
        else if (s_host.setReticleSelect)
            s_host.setReticleSelect(toInt(argv[1]));
        else
            missing("CuiPreferences::setReticleSelect");
        return true;
    }

    if (isCommand(argv[0], "radarSelect"))
    {
        if (argv.size() < 2)
            result += Unicode::narrowToWide("Please select a radar style number.");
        else if (s_host.setRadarSelect)
            s_host.setRadarSelect(toInt(argv[1]));
        else
            missing("CuiPreferences::setRadarSelect");
        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// messagebox
Self::MessageBoxParser::MessageBoxParser() :
    CommandParser("messagebox", 0, "...", "Manipulate messageboxes.", nullptr)
{
    addSubCommand(new CommandParser("list", 0, "", "List active messageboxes.", this));
    addSubCommand(new CommandParser("create", 1, "<modal>", "Create a messagebox.", this));
    CommandParser *const setParser = new CommandParser("set", 0, "[]", "set messagebox properties", this);
    addSubCommand(setParser);
    setParser->addSubCommand(new CommandParser("text", 2, "<index> <text>", "Set text", this));
    setParser->addSubCommand(new CommandParser("buttons", 2, "<index> <button names...>", "Set buttons", this));
}

bool Self::MessageBoxParser::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *)
{
    if (argv.empty())
        return true;
    if (isCommand(argv[0], "list"))
        return true;
    if (isCommand(argv[0], "create"))
    {
        const bool modal = arg(argv, 1).empty() ? true : argv[1][0] != '0';           // **(short **)(argv[1]) != 0x30; an empty string reads its NUL
        if (s_host.createMessageBox)
            s_host.createMessageBox(modal);
        else
            missing("CuiMessageBox::createMessageBox");
        result += Unicode::narrowToWide("Messagebox created.");
        return true;
    }
    if (isCommand(argv[0], "text"))
        return true;
    result += getFullErrorMessage(ERR_INVALID_ARGUMENTS);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// show
Self::ShowParser::ShowParser() :
    CommandParser("show", 0, "...", "Show information.", nullptr)
{
    addSubCommand(new CommandParser("tree", 0, "[object path]", "Show child object tree.", this));
    addSubCommand(new CommandParser("objects", 0, "[object path]", "List child objects.", this));
    addSubCommand(new CommandParser("properties", 0, "", "Show a UIBaseObject's properties.", this));
}

void Self::showObjectAndChildren(const UIBaseObject &object, String_t &result, const std::string &padding, bool showChildren, bool recurse, bool showFonts)
{
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%s %1s--- %-30s [%20s]\n", padding.c_str(), object.GetChildCount() ? "+" : "o", object.GetName().c_str(), object.GetTypeName());
    result += Unicode::narrowToWide(buffer);

    if (object.GetChildCount() && showChildren)
    {
        std::string newPadding(padding);
        newPadding.append(5, ' ');
        UIBaseObject::UIObjectList children;
        object.GetChildren(children);
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
            if (showFonts || !(*it)->IsA(TUIFontCharacter))
                showObjectAndChildren(**it, result, newPadding, recurse ? showChildren : false, recurse, showFonts);
    }
}

bool Self::ShowParser::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *)
{
    if (argv.empty())
        return true;

    const bool objects = isCommand(argv[0], "objects");
    if (objects || isCommand(argv[0], "tree"))
    {
        const UIBaseObject *const object = findObject(argv);
        if (!object)
        {
            result += Unicode::narrowToWide("No such page: ");
            result += arg(argv, 1);
            return true;
        }
        // objects: the object and its children (one level); tree: the whole tree below it.  Fonts only when the object itself is a text style.
        showObjectAndChildren(*object, result, std::string(), true, !objects, object->IsA(TUITextStyle));
        return true;
    }

    if (isCommand(argv[0], "properties"))
    {
        UIBaseObject *const object = findObject(argv);
        if (!object)
        {
            result += Unicode::narrowToWide("No such object: ");
            result += arg(argv, 1);
            return true;
        }

        const UINarrowString &name = object->GetName();
        result += Unicode::narrowToWide("Properties for object: ");
        result.append(name.begin(), name.end());
        result.append(1, static_cast<Unicode::unicode_char_t>('\n'));

        // the properties the widget attributes block below repeats (the static array, 15 names, as a set)
        static const UILowerString skipArray[] = {
            UIWidget::PropertyName::Color, UIWidget::PropertyName::Enabled, UIWidget::PropertyName::GetsInput, UIWidget::PropertyName::Location,
            UIWidget::PropertyName::Opacity, UIWidget::PropertyName::ScrollExtent, UIWidget::PropertyName::ScrollLocation, UIWidget::PropertyName::Size,
            UIWidget::PropertyName::Visible, UIWidget::PropertyName::BackgroundTint, UIWidget::PropertyName::BackgroundColor, UIWidget::PropertyName::BackgroundOpacity,
            UIWidget::PropertyName::MinimumSize, UIWidget::PropertyName::MaximumSize, UIWidget::PropertyName::MinimumScrollExtent };
        static const std::set<UILowerString> skipStrings(skipArray, skipArray + sizeof(skipArray) / sizeof(skipArray[0]));

        UIBaseObject::UIPropertyNameVector names;
        object->GetPropertyNames(names, false);                                       // vtable +0x18
        if (names.empty())
            result += Unicode::narrowToWide("No props for you!");
        else
        {
            for (UIBaseObject::UIPropertyNameVector::const_iterator it = names.begin(); it != names.end(); ++it)
            {
                if (skipStrings.find(*it) != skipStrings.end())
                    continue;
                UIString value;
                if (object->GetProperty(*it, value))                                  // vtable +0x34
                {
                    char buffer[128];
                    std::snprintf(buffer, sizeof(buffer), "  %-20s :   ", it->c_str());
                    result += Unicode::narrowToWide(buffer);
                    result += value;
                    result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
                }
            }
        }

        if (object->IsA(TUIWidget))
        {
            const UIWidget *const widget = static_cast<const UIWidget *>(object);
            result += Unicode::narrowToWide("Attributes for widget: ");
            result.append(name.begin(), name.end());
            result.append(1, static_cast<Unicode::unicode_char_t>('\n'));

            UISize scrollExtent;
            widget->GetScrollExtent(scrollExtent);
            const UIPoint &location = widget->GetLocation();
            const UIPoint &scrollLocation = widget->GetScrollLocation();
            const UISize minSize(widget->GetMinimumSize());
            const UISize maxSize(widget->GetMaximumSize());
            const UISize minExtent(widget->GetMinimumScrollExtent());
            const UIColor color = widget->GetColor();
            const UIColor &background = widget->GetBackgroundColor();
            const UIColor &tint = widget->GetBackgroundTint();

            char buffer[512];
            std::snprintf(buffer, sizeof(buffer),
                          "           Size:  %d,%d\n"
                          "   Min/Max Size:  %d,%d / %d,%d\n"
                          "   ScrollExtent:  %d,%d\n"
                          "MinScrollExtent:  %d,%d\n"
                          "       Location:  %d,%d\n"
                          " ScrollLocation:  %d,%d\n"
                          "  Color/Opacity:  #%02x%02x%02x %f\n"
                          "BackgroundColor:  #%02x%02x%02x %f\n"
                          " BackgroundTint:  #%02x%02x%02x\n"
                          "        Visible:  %d\n"
                          "        Enabled:  %d\n"
                          "       Selected:  %d\n"
                          "     UnderMouse:  %d\n"
                          "       Dragable:  %d\n"
                          "      Transient:  %d\n"
                          "      GetsInput:  %d\n",
                          static_cast<int>(widget->GetWidth()), static_cast<int>(widget->GetHeight()),
                          static_cast<int>(minSize.x), static_cast<int>(minSize.y), static_cast<int>(maxSize.x), static_cast<int>(maxSize.y),
                          static_cast<int>(scrollExtent.x), static_cast<int>(scrollExtent.y),
                          static_cast<int>(minExtent.x), static_cast<int>(minExtent.y),
                          static_cast<int>(location.x), static_cast<int>(location.y),
                          static_cast<int>(scrollLocation.x), static_cast<int>(scrollLocation.y),
                          color.r, color.g, color.b, static_cast<double>(widget->GetOpacity()),
                          background.r, background.g, background.b, static_cast<double>(widget->GetBackgroundOpacity()),
                          tint.r, tint.g, tint.b,
                          widget->IsVisible() ? 1 : 0, widget->IsEnabled() ? 1 : 0, widget->IsSelected() ? 1 : 0, widget->IsUnderMouse() ? 1 : 0,
                          widget->IsDragable() ? 1 : 0, widget->IsTransient() ? 1 : 0, widget->GetsInput() ? 1 : 0);
            result += Unicode::narrowToWide(buffer);
        }
        return true;
    }

    result += getFullErrorMessage(ERR_INVALID_ARGUMENTS);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// chatBubble
Self::ChatBubbleParser::ChatBubbleParser() :
    CommandParser("chatBubble", 0, "...", "chatBubble.", nullptr)
{
    createDelegateCommands(s_chatBubbleTable);
}

bool Self::ChatBubbleParser::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *)
{
    if (argv.empty())
        return true;

    struct Row { const char *command; const char *format; std::function<float()> Host::*getter; std::function<void(float)> Host::*setter; };
    // the three float properties: "Value %5.2f\n" for the scale and the minimum, "Value  %5.2f\n" (two blanks) for the maximum -- the 2005 strings
    const Row rows[] = {
        { "durationScale", "Value %5.2f\n", &Host::getBubblesDurationScale, &Host::setBubblesDurationScale },
        { "durationMin", "Value %5.2f\n", &Host::getBubblesDurationMin, &Host::setBubblesDurationMin },
        { "durationMax", "Value  %5.2f\n", &Host::getBubblesDurationMax, &Host::setBubblesDurationMax } };
    for (size_t i = 0; i < 3; ++i)
    {
        if (!isCommand(argv[0], rows[i].command))
            continue;
        if (argv.size() > 1)
        {
            const float f = toFloat(argv[1]);
            if (s_host.*rows[i].setter)
                (s_host.*rows[i].setter)(f);
            else
                missing("CuiChatBubbleManager::setBubblesDuration*");
        }
        else
        {
            float value = 0.0f;
            if (s_host.*rows[i].getter)
                value = (s_host.*rows[i].getter)();
            else
                missing("CuiChatBubbleManager duration statics");
            result += formatText(rows[i].format, static_cast<double>(value));
        }
        return true;
    }

    if (isCommand(argv[0], "enabled"))
    {
        const bool b = arg(argv, 1).empty() ? true : argv[1][0] != '0';
        if (s_host.setBubblesEnabled)
            s_host.setBubblesEnabled(b);
        else
            missing("CuiChatBubbleManager::setBubblesEnabled");
        return true;
    }

    if (isCommand(argv[0], "minimized"))
    {
        const bool b = arg(argv, 1).empty() ? true : argv[1][0] != '0';
        if (s_host.setBubblesMinimized)
            s_host.setBubblesMinimized(b);
        else
            missing("CuiChatBubbleManager::setBubblesMinimized");
        return true;
    }

    result += getFullErrorMessage(ERR_INVALID_ARGUMENTS);
    return true;
}
