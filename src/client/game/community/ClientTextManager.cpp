// ClientTextManager.cpp -- see ClientTextManager.h.
#include "ClientTextManager.h"

#include "Colors.h"
#include "CommunityFile.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "InstallTimer.h"
#include "StringId.h"
#include "Tag.h"
#include "TextIterator.h"
#include "TextManager.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <map>

namespace
{
    using TextType = ClientTextManager::TextType;
    using StringList = ClientTextManager::UnicodeStringList;

    ClientTextManager::Host *s_host = nullptr;

    ClientTextManager::Host &requireHost()
    {
        if (s_host != nullptr)
            return *s_host;
        std::fputs("ClientTextManager: no Host installed (ClientTextManager::setHost)\n", stderr);
        std::abort();
    }

    // The colour code of an entry: char[12] holding "\#rrggbb" (the constructor only clears the first byte).
    struct Code
    {
        char chars[12];

        Code() { chars[0] = '\0'; }

        // formats ((r << 8 | g) << 8 | b) with "\#%06x"
        void fromRgb(PackedRgb const &rgb)
        {
            unsigned const packed = ((static_cast<unsigned>(rgb.r) << 8 | rgb.g) << 8) | rgb.b;
            std::snprintf(chars, sizeof(chars), "\\#%06x", packed);
        }

        // copies the code string with "%s" (unchecked in the original; truncated to the buffer here)
        void fromString(std::string const &code) { std::snprintf(chars, sizeof(chars), "%s", code.c_str()); }

        Unicode::String wide() const { return Unicode::narrowToWide(chars); }
        std::string narrow() const { return std::string(chars); }
    };

    // ColorCodedText: the text as the user typed it (+0x00) and its colour (+0x0c).  The map key is the lower case
    // text (node 0x34: key +0x10, value +0x1c).  Its accessors are plain member accesses here: setColorCode (colour =), getText and
    // setText (typed).
    struct Entry
    {
        Unicode::String typed;
        Code colour;
    };
    using EntryMap = std::map<Unicode::String, Entry>;

    EntryMap s_words;
    EntryMap s_sentences;
    EntryMap s_gameText;
    std::map<TextType, Unicode::String> s_gameTextDefaults; // text type -> lower case game text name
    Code s_white;
    Unicode::String s_resetCode;
    Unicode::String s_playerName;
    bool s_installed = false;
    bool s_dirty = false;

    Tag const cs_formTag = TAG(C, C, L, R);
    Tag const cs_chunkTag = TAG(0, 0, 0, 0);

    // the three lists in file order (save / load)
    EntryMap *const cs_fileOrder[] = { &s_words, &s_sentences, &s_gameText };

    // a new text is inserted with its colour, a known one only gets the new colour.  True for a new text; the data is dirty either way.
    bool storeColour(EntryMap &table, Unicode::String const &text, std::string const &code)
    {
        Unicode::String const key = Unicode::toLower(text);
        Code colour;
        colour.fromString(code);

        bool inserted = false;
        EntryMap::iterator const hit = table.find(key);
        if (hit == table.end())
        {
            Entry entry;
            entry.colour = colour;
            entry.typed = text;
            table.insert(EntryMap::value_type(key, entry));
            inserted = true;
        }
        else
        {
            hit->second.colour = colour;
        }

        s_dirty = true;
        return inserted;
    }

    bool storeColour(EntryMap &table, Unicode::String const &text, PackedRgb const &rgb)
    {
        Code colour;
        colour.fromRgb(rgb);
        return storeColour(table, text, colour.narrow());
    }

    // only an existing entry dirties the data
    void dropColour(EntryMap &table, Unicode::String const &text)
    {
        EntryMap::iterator const hit = table.find(Unicode::toLower(text));
        if (hit == table.end())
            return;
        table.erase(hit);
        s_dirty = true;
    }

    // each entry as its colour code followed by the typed text, in key order
    void listColours(EntryMap const &table, StringList &out)
    {
        out.clear();
        out.reserve(table.size());
        for (auto const &node : table)
        {
            Unicode::String line(node.second.colour.wide());
            line += node.second.typed;
            out.push_back(line);
        }
    }

    // Game::getPlayerPath gives the login id (the file lives in that account's profile folder) and the player name (kept)
    // empty when no player is logged in
    std::string colourFilePath()
    {
        std::string loginId;
        std::string cluster;
        Unicode::String name;
        NetworkId playerId;
        if (!requireHost().getPlayerPath(loginId, cluster, name, playerId))
            return std::string();

        s_playerName = name;
        std::string path("profiles/");
        path += loginId;
        path += "/chat_colors.iff";
        return path;
    }

    // finds the row whose "stringId" column equals `key`; its colour (columns 1..3) becomes the game text colour of the localized
    // ui_text_color string, and the text type remembers that string (lower case).  The first match ends the search; std::map::insert keeps an earlier
    // entry of the same text type (TT_guild is looked up twice).
    void loadDefaultColour(char const *key, TextType type, DataTable const &table)
    {
        int const rows = table.getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            std::string const &name = table.getStringValue("stringId", row);
            StringId const label("ui_text_color", name);
            if (name != key)
                continue;

            PackedRgb const rgb(static_cast<uint8_t>(table.getIntValue(1, row)), static_cast<uint8_t>(table.getIntValue(2, row)),
                                static_cast<uint8_t>(table.getIntValue(3, row)));
            ClientTextManager::setColoredGameText(label.localize(), rgb);
            s_gameTextDefaults.insert(std::make_pair(type, Unicode::toLower(label.localize())));
            return;
        }
    }

    // only dirty data is written: FORM CCLR / chunk 0000 holding, per list, an int32 count and (wide text, code string) pairs
    void writeColours()
    {
        if (!s_dirty)
            return;
        s_dirty = false;

        IffWriter out;
        out.insertForm(cs_formTag);
        out.insertChunk(cs_chunkTag);
        for (EntryMap const *table : cs_fileOrder)
        {
            out.insertChunkData(static_cast<int32_t>(table->size()));
            for (auto const &node : *table)
            {
                out.insertChunkString(node.second.typed);
                out.insertChunkString(node.second.colour.narrow().c_str());
            }
        }
        out.exitChunk();
        out.exitForm();

        std::string const path = colourFilePath();
        if (!path.empty())
            CommunityFile::writeIff(out, path);
    }

    // a valid file replaces the three lists
    void readColours()
    {
        std::string const path = colourFilePath();

        std::vector<uint8_t> image;
        if (!CommunityFile::readValidIff(path, image))
            return;

        Iff in(image);
        for (EntryMap *table : cs_fileOrder)
            table->clear();

        // deviation: the original reads on blindly when the form or the chunk is missing; this stops instead
        if (!in.enterForm(cs_formTag) || !in.enterChunk(cs_chunkTag))
            return;

        try
        {
            for (EntryMap *table : cs_fileOrder)
            {
                for (int remaining = in.read_int32(); remaining > 0; --remaining)
                {
                    Unicode::String const text = IffRead::unicodeString(in);
                    std::string const code = in.read_string();
                    storeColour(*table, text, code);
                }
            }
        }
        catch (std::exception const &)
        {
            // a truncated chunk (the original reads past its end): what was read so far is kept
        }
    }

    // the (data table key, text type) pairs install() loads, in its order
    struct DefaultColourKey
    {
        char const *key;
        TextType type;
    };

    DefaultColourKey const cs_defaultColourKeys[] = {
        { "chat_channel", ClientTextManager::TT_chatChannel },
        { "chat_channel_group", ClientTextManager::TT_chatChannelGroup },
        { "chat_channel_guild", ClientTextManager::TT_guild },
        { "combat_generic", ClientTextManager::TT_combatGeneric },
        { "combat_out_of_range", ClientTextManager::TT_combatOutOfRange },
        { "combat_posture_change", ClientTextManager::TT_combatPostureChange },
        { "combat_other_hit_other", ClientTextManager::TT_combatOtherHitOther },
        { "combat_other_hit_you", ClientTextManager::TT_combatOtherHitYou },
        { "combat_other_miss_other", ClientTextManager::TT_combatOtherMissOther },
        { "combat_other_miss_you", ClientTextManager::TT_combatOtherMissYou },
        { "combat_you_hit_other", ClientTextManager::TT_combatYouHitOther },
        { "combat_you_miss_other", ClientTextManager::TT_combatYouMissOther },
        { "emote", ClientTextManager::TT_emote },
        { "guild", ClientTextManager::TT_guild },
        { "matchmaking", ClientTextManager::TT_matchMaking },
        { "online_status", ClientTextManager::TT_onlineStatus },
        { "spatial", ClientTextManager::TT_spatial },
        { "social", ClientTextManager::TT_social },
        { "system_message", ClientTextManager::TT_systemMessage },
        { "tell", ClientTextManager::TT_tell },
        { "who_player_name", ClientTextManager::TT_who_player_name },
        { "who_guild", ClientTextManager::TT_who_guild },
        { "who_species", ClientTextManager::TT_who_species },
        { "who_title", ClientTextManager::TT_who_title },
        { "who_region", ClientTextManager::TT_who_region },
        { "who_planet", ClientTextManager::TT_who_planet },
        { "who_tags", ClientTextManager::TT_who_tags },
    };
}

void ClientTextManager::setHost(Host *h) { s_host = h; }
ClientTextManager::Host *ClientTextManager::getHost() { return s_host; }

void ClientTextManager::install()
{
    InstallTimer const timer("ClientTextManager::install");

    s_installed = true;
    ExitChain::add(&ClientTextManager::remove, "ClientTextManager::remove", 0, false);

    s_resetCode = Unicode::narrowToWide("\\#.");
    s_white.fromRgb(PackedRgb::solidWhite);

    // the default game text colours (the path is copied to a 40 byte local first)
    char const tablePath[] = "datatables/chat/default_text_colors.iff";
    Iff source;
    if (!IffSource::open(tablePath, source, true))
        return;

    DataTable table;
    table.load(source);
    s_gameTextDefaults.clear();
    for (DefaultColourKey const &entry : cs_defaultColourKeys)
        loadDefaultColour(entry.key, entry.type, table);
}

void ClientTextManager::remove()
{
    for (EntryMap *table : cs_fileOrder)
        table->clear();
    s_gameTextDefaults.clear();
    s_installed = false;
}

bool ClientTextManager::isInstalled() { return s_installed; }

void ClientTextManager::loadUserSettings() { readColours(); }
void ClientTextManager::saveUserSettings() { writeColours(); }

bool ClientTextManager::setColoredWord(Unicode::String const &text, PackedRgb const &rgb) { return storeColour(s_words, text, rgb); }
bool ClientTextManager::setColoredSentence(Unicode::String const &text, PackedRgb const &rgb) { return storeColour(s_sentences, text, rgb); }
bool ClientTextManager::setColoredGameText(Unicode::String const &text, PackedRgb const &rgb) { return storeColour(s_gameText, text, rgb); }
void ClientTextManager::removeColoredWord(Unicode::String const &text) { dropColour(s_words, text); }
void ClientTextManager::removeColoredSentence(Unicode::String const &text) { dropColour(s_sentences, text); }

Unicode::String ClientTextManager::colorText(Unicode::String const &text, TextType textType)
{
    return colorAndFilterText(text, textType, false);
}

// optionally profanity filtered, then coloured.  The searches run on the lower case printable text; the insertions go into the
// TextIterator: the text type's colour first, then the colour of every sentence that occurs (each at the first printable position), then every
// occurrence of every coloured word wrapped in its colour and the colour that was current after it, and the reset code at the end.
Unicode::String ClientTextManager::colorAndFilterText(Unicode::String const &text, TextType textType, bool profanityFiltered)
{
    if (text.empty())
        return text;

    TextIterator line(profanityFiltered ? TextManager::filterText(text) : text);
    Unicode::String const haystack = Unicode::toLower(line.getPrintableText());

    line.insertTextAtFirstPrintablePosition(getColorCode(textType));

    for (auto const &node : s_sentences)
    {
        Unicode::String const &needle = node.first;
        if (haystack.find(needle.data(), 0, needle.size()) != Unicode::String::npos)
            line.insertTextAtFirstPrintablePosition(node.second.colour.wide());
    }

    for (auto const &node : s_words)
    {
        Unicode::String const &needle = node.first;
        size_t from = 0;
        for (;;)
        {
            size_t const at = haystack.find(needle.data(), from, needle.size());
            if (at == Unicode::String::npos)
                break;
            // the closing colour goes in first so the opening one does not shift its position
            line.insertCurrentColorCodeAtPrintablePosition(static_cast<int>(at + needle.size()));
            line.insertTextAtPrintablePosition(static_cast<int>(at), node.second.colour.wide());
            from = at + 1;
        }
    }

    line.appendText(getResetTagCode());
    return line.getRawText();
}

Unicode::String const &ClientTextManager::getResetTagCode() { return s_resetCode; }

Unicode::String ClientTextManager::getColorCode(PackedRgb const &rgb)
{
    Code colour;
    colour.fromRgb(rgb);
    return colour.wide();
}

// the game text colour the text type is bound to; white when the type has no default or that game text has no colour (any more)
Unicode::String ClientTextManager::getColorCode(TextType textType)
{
    auto const binding = s_gameTextDefaults.find(textType);
    if (binding != s_gameTextDefaults.end())
    {
        EntryMap::const_iterator const coloured = s_gameText.find(binding->second);
        if (coloured != s_gameText.end())
            return coloured->second.colour.wide();
    }
    return s_white.wide();
}

void ClientTextManager::getColoredWords(UnicodeStringList &out) { listColours(s_words, out); }
void ClientTextManager::getColoredSentences(UnicodeStringList &out) { listColours(s_sentences, out); }
void ClientTextManager::getColoredGameText(UnicodeStringList &out) { listColours(s_gameText, out); }

void ClientTextManager::resetForTest()
{
    for (EntryMap *table : cs_fileOrder)
        table->clear();
    s_gameTextDefaults.clear();
    s_white = Code();
    s_resetCode.clear();
    s_playerName.clear();
    s_installed = false;
    s_dirty = false;
}

bool ClientTextManager::isDataChangedForTest() { return s_dirty; }
std::string ClientTextManager::getFileNameForTest() { return colourFilePath(); }
Unicode::String const &ClientTextManager::getPlayerNameForTest() { return s_playerName; }
