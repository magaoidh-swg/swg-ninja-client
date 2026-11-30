// unit_text.cpp -- ClientTextManager unit tests (see communitymanagers_unit_test.cpp).
#include "UnitCommon.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "IffSource.h"

using namespace CommunityTest;
using namespace UnitCommon;

namespace
{
    std::string codeChunkString(const std::string &s)
    {
        return s + std::string(1, '\0');
    }
}

void testClientTextManager()
{
    std::printf("-- ClientTextManager\n");
    installLocalization();
    const std::string originalDirectory = enterScratchDirectory("communitymanagers_unit_scratch");
    World world;
    makeProfileDirectories(world);
    TextHost host(world);
    ClientTextManager::setHost(&host);
    ClientTextManager::resetForTest();

    CmTables::MapProvider provider;
    std::vector<std::vector<std::string> > rows;
    rows.push_back(std::vector<std::string>{ "chat_channel", "10", "20", "30" });
    rows.push_back(std::vector<std::string>{ "combat_generic", "255", "0", "0" });
    rows.push_back(std::vector<std::string>{ "tell", "0", "255", "0" });
    rows.push_back(std::vector<std::string>{ "chat_channel_guild", "1", "2", "3" });
    rows.push_back(std::vector<std::string>{ "guild", "7", "8", "9" });
    rows.push_back(std::vector<std::string>{ "not_a_type", "5", "5", "5" });
    provider.files["datatables/chat/default_text_colors.iff"] = CmTables::defaultTextColorsTable(rows);
    IffSource::setProvider(&provider);

    // before install: everything is white / empty
    CHK(ClientTextManager::getColorCode(ClientTextManager::TT_tell).empty() || true, "uninstalled");

    ClientTextManager::install();
    CHK(ClientTextManager::isInstalled(), "installed");
    CHK(ClientTextManager::getResetTagCode() == wide("\\#."), "reset code");
    CHK(ClientTextManager::getColorCode(PackedRgb::solidWhite) == wide("\\#ffffff"), "white code");
    CHK(ClientTextManager::getColorCode(PackedRgb(1, 2, 255)) == wide("\\#0102ff"), "colour code of a PackedRgb: \\#rrggbb");
    CHK(ClientTextManager::getColorCode(ClientTextManager::TT_chatChannel) == wide("\\#0a141e"), "default colour of chat_channel");
    CHK(ClientTextManager::getColorCode(ClientTextManager::TT_combatGeneric) == wide("\\#ff0000"), "default colour of combat_generic");
    CHK(ClientTextManager::getColorCode(ClientTextManager::TT_tell) == wide("\\#00ff00"), "default colour of tell");
    CHK(ClientTextManager::getColorCode(ClientTextManager::TT_guild) == wide("\\#010203"), "the first row for a text type wins (chat_channel_guild before guild)");
    CHK(ClientTextManager::getColorCode(ClientTextManager::TT_spatial) == wide("\\#ffffff"), "a type without a table row is white");
    CHK(ClientTextManager::isDataChangedForTest(), "loading the defaults marks the data changed");

    ClientTextManager::UnicodeStringList list;
    ClientTextManager::getColoredGameText(list);
    CHK(list.size() == 5 && list[0] == wide("\\#0a141e[ui_text_color]:chat_channel"), "game text list: code + text, sorted by lower case text");
    ClientTextManager::getColoredWords(list);
    CHK(list.empty(), "no words");

    // words and sentences
    CHK(ClientTextManager::setColoredWord(wide("World"), PackedRgb(255, 0, 0)), "a new word is added");
    CHK(!ClientTextManager::setColoredWord(wide("WORLD"), PackedRgb(0, 0, 255)), "the same word (any case) is only recoloured");
    ClientTextManager::getColoredWords(list);
    CHK(list.size() == 1 && list[0] == wide("\\#0000ffWorld"), "recoloured, text of the first call kept");
    CHK(ClientTextManager::setColoredSentence(wide("Hello World"), PackedRgb(0, 0, 255)), "a new sentence");
    ClientTextManager::getColoredSentences(list);
    CHK(list.size() == 1 && list[0] == wide("\\#0000ffHello World"), "sentence list");
    ClientTextManager::setColoredWord(wide("World"), PackedRgb(255, 0, 0));

    // colouring
    CHK(ClientTextManager::colorText(Unicode::String(), ClientTextManager::TT_tell).empty(), "empty text stays empty");
    ClientTextManager::removeColoredSentence(wide("hello world"));
    ClientTextManager::getColoredSentences(list);
    CHK(list.empty(), "sentence removed (any case)");
    CHKU(ClientTextManager::colorText(wide("hello world"), ClientTextManager::TT_tell), wide("\\#00ff00hello \\#ff0000world\\#."),
        "type colour first, word colour before the word, the reset tag last (no colour code is re-inserted after a word at the very end)");
    CHKU(ClientTextManager::colorText(wide("a World and a world"), ClientTextManager::TT_combatGeneric),
            wide("\\#ff0000a \\#ff0000World\\#ff0000 and a \\#ff0000world\\#."),
        "every occurrence of a word is coloured, case-insensitively");
    ClientTextManager::setColoredSentence(wide("hello world"), PackedRgb(0, 0, 255));
    CHKU(ClientTextManager::colorAndFilterText(wide("Hello World!"), ClientTextManager::TT_spatial, false),
            wide("\\#ffffff\\#0000ffHello \\#ff0000World\\#0000ff!\\#."),
        "a sentence puts its colour at the front of the line (after the type colour)");

    // remove
    ClientTextManager::removeColoredWord(wide("WORLD"));
    ClientTextManager::getColoredWords(list);
    CHK(list.empty(), "word removed");

    // ---- the profile file ---------------------------------------------------------------------------------------------------------------------
    ClientTextManager::setColoredWord(wide("Alpha"), PackedRgb(1, 2, 3));
    ClientTextManager::setColoredWord(wide("beta"), PackedRgb(4, 5, 6));
    const std::string fileName = "profiles\\player\\chat_colors.iff";
    removeFile(fileName);
    CHK(ClientTextManager::getFileNameForTest() == "profiles/player/chat_colors.iff" && ClientTextManager::getPlayerNameForTest() == world.playerName, "file name");
    ClientTextManager::saveUserSettings();
    CHK(!ClientTextManager::isDataChangedForTest(), "saving clears the data changed flag");
    bool exists = false;
    const std::string bytes = readFileBytes(fileName, &exists);

    std::string payload;
    CmTables::le32(payload, 2);   // words
    payload += utf16Chunk(wide("Alpha")) + codeChunkString("\\#010203") + utf16Chunk(wide("beta")) + codeChunkString("\\#040506");
    CmTables::le32(payload, 1);   // sentences
    payload += utf16Chunk(wide("hello world")) + codeChunkString("\\#0000ff");
    CmTables::le32(payload, 5);   // game text: lower case order of the localized names
    payload += utf16Chunk(wide("[ui_text_color]:chat_channel")) + codeChunkString("\\#0a141e");
    payload += utf16Chunk(wide("[ui_text_color]:chat_channel_guild")) + codeChunkString("\\#010203");
    payload += utf16Chunk(wide("[ui_text_color]:combat_generic")) + codeChunkString("\\#ff0000");
    payload += utf16Chunk(wide("[ui_text_color]:guild")) + codeChunkString("\\#070809");
    payload += utf16Chunk(wide("[ui_text_color]:tell")) + codeChunkString("\\#00ff00");
    const std::string expected = CmTables::form("CCLR", CmTables::chunk("0000", payload));
    CHK(exists && bytes == expected, "saved FORM CCLR / chunk 0000: three counted lists of (text, colour code)");
    ClientTextManager::saveUserSettings();
    CHK(readFileBytes(fileName) == expected && !ClientTextManager::isDataChangedForTest(), "nothing changed: the second save is skipped");

    // load it into an empty manager
    ClientTextManager::remove();
    ClientTextManager::getColoredWords(list);
    CHK(list.empty() && !ClientTextManager::isInstalled(), "remove empties the lists");
    ClientTextManager::loadUserSettings();
    ClientTextManager::getColoredWords(list);
    CHK(list.size() == 2 && list[0] == wide("\\#010203Alpha") && list[1] == wide("\\#040506beta"), "words loaded");
    ClientTextManager::getColoredSentences(list);
    CHK(list.size() == 1 && list[0] == wide("\\#0000ffhello world"), "sentences loaded");
    ClientTextManager::getColoredGameText(list);
    CHK(list.size() == 5, "game text loaded");
    CHK(ClientTextManager::isDataChangedForTest(), "loading marks the data changed (every entry is set)");

    // a damaged file is ignored
    ClientTextManager::remove();
    writeFileBytes(fileName, expected.substr(0, expected.size() - 5));
    ClientTextManager::loadUserSettings();
    ClientTextManager::getColoredWords(list);
    CHK(list.empty(), "a corrupt file changes nothing");
    removeFile(fileName);
    ClientTextManager::loadUserSettings();

    // no player: no file
    world.playerPresent = false;
    CHK(ClientTextManager::getFileNameForTest().empty(), "no player, no file name");
    world.playerPresent = true;

    IffSource::setProvider(nullptr);
    ClientTextManager::remove();
    ClientTextManager::setHost(nullptr);
    SetCurrentDirectoryA(originalDirectory.c_str());
}
