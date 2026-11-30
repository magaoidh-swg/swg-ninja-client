// communitymanagers_unit_test.cpp -- behaviour tests of the community managers, with known answers worked out by hand.
#include "UnitCommon.h"

#include "Colors.h"
#include "CuiStringIdsCommunity.h"
#include "Fatal.h"
#include "MatchMakingId.h"
#include "MatchMakingResult.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"
#include "LocalMachineOptionManager.h"
#include "DataTableManager.h"
#include "PerThreadData.h"
#include "ProsePackageManagerClient.h"

#include <cstdio>
#include <string>

using namespace CommunityTest;

    // ------------------------------------------------------------------------------------------------------------------------------------------
void testMatchMakingId()
    {
        std::printf("-- MatchMakingId / MatchMakingResult\n");

        MatchMakingId a;
        CHK(a.getSetBitCount() == 0 && a.getBitCount() == 128 && a.getInts().size() == 4, "fresh id is empty");
        a.setBit(MatchMakingId::B_lookingForGroup);
        a.setBit(MatchMakingId::B_helper);
        a.setBit(MatchMakingId::B_rolePlay);
        CHK(a.isBitSet(MatchMakingId::B_helper) && !a.isBitSet(MatchMakingId::B_faction) && a.getSetBitCount() == 3, "set / test");
        a.toggleBit(MatchMakingId::B_helper);
        CHK(!a.isBitSet(MatchMakingId::B_helper) && a.getSetBitCount() == 2, "toggle clears");
        a.toggleBit(MatchMakingId::B_helper);
        CHK(a.isBitSet(MatchMakingId::B_helper), "toggle sets");
        a.resetBit(MatchMakingId::B_lookingForGroup);
        CHK(!a.isBitSet(MatchMakingId::B_lookingForGroup), "reset bit");
        a.setBit(static_cast<MatchMakingId::Bit>(128));
        a.setBit(static_cast<MatchMakingId::Bit>(1000));
        CHK(a.getSetBitCount() == 2 && !a.isBitSet(static_cast<MatchMakingId::Bit>(128)), "bits >= 128 are ignored");

        // the percentage: matches among the bits of the left id, over the bits 0..125 only
        MatchMakingId left, right;
        left.setBit(static_cast<MatchMakingId::Bit>(0));
        left.setBit(static_cast<MatchMakingId::Bit>(5));
        left.setBit(static_cast<MatchMakingId::Bit>(50));
        right.setBit(static_cast<MatchMakingId::Bit>(5));
        right.setBit(static_cast<MatchMakingId::Bit>(50));
        right.setBit(static_cast<MatchMakingId::Bit>(77));
        CHK(left.getMatchPercent(right) == 2.0f / 3.0f, "2 of 3 bits match");
        CHK(right.getMatchPercent(left) == 2.0f / 3.0f, "2 of 3 the other way round");
        right.setBit(MatchMakingId::B_anonymous);
        CHK(left.getMatchPercent(right) == 0.0f, "an anonymous id never matches");
        MatchMakingId empty;
        CHK(empty.getMatchPercent(left) == 0.0f && left.getMatchPercent(empty) == 0.0f, "nothing to match");
        MatchMakingId high;
        high.setBit(static_cast<MatchMakingId::Bit>(126));
        MatchMakingId high2(high);
        CHK(high.getMatchPercent(high2) == 0.0f && high.getSetBitCount() == 0, "bits 126 / 127 do not count");
        left.setBit(MatchMakingId::B_anonymous);
        CHK(left.getMatchPercent(left) == 0.0f, "anonymous itself matches nothing");

        // the int vector, the int string and the bit string
        MatchMakingId id;
        id.setBit(static_cast<MatchMakingId::Bit>(0));
        id.setBit(static_cast<MatchMakingId::Bit>(31));
        id.setBit(static_cast<MatchMakingId::Bit>(32));
        id.setBit(static_cast<MatchMakingId::Bit>(127));
        MatchMakingId::IntVector ints = id.getInts();
        CHK(ints.size() == 4 && ints[0] == static_cast<int>(0x80000001u) && ints[1] == 1 && ints[2] == 0 && ints[3] == static_cast<int>(0x80000000u), "getInts");
        std::string text;
        id.packIntString(text);
        CHK(text == "4 -2147483647 1 0 -2147483648", text.c_str());
        MatchMakingId round;
        round.unPackIntString(text);
        CHK(round == id && !(round != id), "int string round trip");
        round.setBit(static_cast<MatchMakingId::Bit>(9));
        round.unPackIntString("");
        CHK(round.isBitSet(static_cast<MatchMakingId::Bit>(9)), "an empty string changes nothing");
        round.unPackIntString("4");
        CHK(round.isBitSet(static_cast<MatchMakingId::Bit>(9)), "a single token changes nothing");
        round.unPackIntString("3 1 2 3");
        CHK(round.getSetBitCount() == 0 && round == MatchMakingId(), "a wrong count clears the id");
        round.unPackIntString("4 1 0 0 0   ");
        CHK(round.isBitSet(static_cast<MatchMakingId::Bit>(0)) && round.getSetBitCount() == 1, "extra blanks are skipped");
        round.unPackIntString("4 6 x");
        CHK(round.isBitSet(static_cast<MatchMakingId::Bit>(1)) && round.isBitSet(static_cast<MatchMakingId::Bit>(2)) && round.getSetBitCount() == 2,
            "missing / bad tokens read as 0");
        std::string bits;
        id.packBitString(bits);
        CHK(bits.size() == 128 && bits[0] == '1' && bits[31] == '1' && bits[32] == '1' && bits[127] == '1' && bits[1] == '0', "bit string");
        MatchMakingId fromBits;
        fromBits.setBit(static_cast<MatchMakingId::Bit>(9));
        fromBits.unPackBitString(bits);
        CHK(fromBits.isBitSet(static_cast<MatchMakingId::Bit>(9)) && fromBits.isBitSet(static_cast<MatchMakingId::Bit>(0)) && fromBits.getSetBitCount() == 4,
            "unpacking a bit string adds the bits to the existing ones");
        fromBits.unPackBitString("101");
        CHK(fromBits == MatchMakingId(), "a bit string of the wrong length clears the id");
        CHK(id.getDebugIntString() == "0 31 32 127 ", "debug string");
        MatchMakingId assigned;
        assigned = id;
        CHK(assigned == id, "assignment");

        MatchMakingResult result;
        result.setPlayerName(wide("Name"));
        result.setSystemTime(1234567u);
        result.setPreferenceToProfileMatchPercent(0.25f);
        result.setProfileMatchPercent(0.75f);
        CHK(result.getPlayerName() == wide("Name") && result.getSystemTime() == 1234567u && result.getPreferenceToProfileMatchPercent() == 0.25f &&
                result.getProfileMatchPercent() == 0.75f,
            "MatchMakingResult");
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------
void testProse()
    {
        std::printf("-- ProsePackageManagerClient\n");
        installLocalization();
        World world;
        ProseHost host(world);
        ProsePackageManagerClient::setHost(&host);
        host.objects[11] = 1;
        host.objects[12] = 2;

        ProsePackage pp;
        pp.stringId = StringId("ui", "hello");
        pp.actor.id = NetworkId(11);
        pp.actor.str = wide("Bob");
        pp.target.id = NetworkId(12);
        pp.target.stringId = StringId("t", "tname");
        pp.other.id = NetworkId(99);
        pp.digitInteger = 7;
        pp.digitFloat = 2.5f;

        Unicode::String result = wide("pre:");
        const bool ok = ProsePackageManagerClient::appendTranslation(pp, result);
        const std::string expected = processRawText(wide("[ui]:hello"), varsText(1, 2, 0, 7, 2.5f, wide("Bob"), wide("[t]:tname"), Unicode::String()));
        CHK(ok && result == wide("pre:") + wide(expected), "participant names: the string wins, then the localized StringId; objects are looked up");

        // a participant with a string AND a stringId uses the string; an invalid stringId gives an empty name
        ProsePackage pp2;
        pp2.stringId = StringId("ui", "x");
        pp2.actor.str = wide("S");
        pp2.actor.stringId = StringId("a", "b");
        result.clear();
        ProsePackageManagerClient::appendTranslation(pp2, result);
        CHK(result == wide(processRawText(wide("[ui]:x"), varsText(0, 0, 0, 0, 0.0f, wide("S"), Unicode::String(), Unicode::String()))), "string beats stringId");

        // complex grammar: the grammar text goes to a shadowing local, so the processed raw text stays empty
        ProsePackage pp3(true);
        pp3.stringId = StringId("ui", "g");
        pp3.actor.id = NetworkId(11);
        pp3.target.id = NetworkId(12);
        world.events.clear();
        host.grammarResult = true;
        result = wide("keep");
        CHK(ProsePackageManagerClient::appendTranslation(pp3, result), "complex grammar succeeds");
        CHK(result == wide("keep") + wide(processRawText(Unicode::String(), varsText(1, 2, 0, 0, 0.0f, Unicode::String(), Unicode::String(), Unicode::String()))),
            "the raw text of a complex grammar package is empty (shadowed local)");
        CHK(world.events.size() == 1 && world.events[0] == "grammar:ui:g:1:2", "getRawMessage got the source / target objects");
        host.grammarResult = false;
        FoundationDebug::resetWarningCount();
        result = wide("keep");
        CHK(!ProsePackageManagerClient::appendTranslation(pp3, result) && result == wide("keep"), "a failed grammar lookup returns false and leaves the result alone");
        CHK(FoundationDebug::getWarningCount() == 1, "...and warns once");
        host.grammarResult = true;

        // appendAllProsePackages
        Unicode::String oob;
        ProsePackage a, b, c;
        a.stringId = StringId("ui", "one");
        b.stringId = StringId("ui", "two");
        c.stringId = StringId("ui", "three");
        OutOfBandPackager::pack(std::string("a string attachment"), 4, oob);
        OutOfBandPackager::pack(a, 0, oob);
        OutOfBandPackager::pack(b, 5, oob);
        OutOfBandPackager::pack(c, 10, oob);
        const std::string vars0 = varsText(0, 0, 0, 0, 0.0f, Unicode::String(), Unicode::String(), Unicode::String());
        const Unicode::String one = wide(processRawText(wide("[ui]:one"), vars0));
        const Unicode::String two = wide(processRawText(wide("[ui]:two"), vars0));
        const Unicode::String three = wide(processRawText(wide("[ui]:three"), vars0));
        const Unicode::String nl(1, static_cast<Unicode::unicode_char_t>('\n'));

        result.clear();
        CHK(ProsePackageManagerClient::appendAllProsePackages(oob, result, 0, 0) == 3 && result == one + nl + two + nl + three, "no range: every prose package, '\\n' separated");
        result = wide("x");
        CHK(ProsePackageManagerClient::appendAllProsePackages(oob, result, 5, 10) == 1 && result == wide("x") + nl + two, "a range selects start <= position < end");
        result.clear();
        CHK(ProsePackageManagerClient::appendAllProsePackages(oob, result, 5, 11) == 2 && result == two + nl + three, "range 5..11");
        result.clear();
        CHK(ProsePackageManagerClient::appendAllProsePackages(oob, result, 6, 6) == 3, "start >= end means no range");
        result.clear();
        CHK(ProsePackageManagerClient::appendAllProsePackages(oob, result, 11, 20) == 0 && result.empty(), "nothing in the range");
        result.clear();
        CHK(ProsePackageManagerClient::appendAllProsePackages(Unicode::String(), result, 0, 0) == 0, "no attachments");

        ProsePackageManagerClient::setHost(nullptr);
    }

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();   // the foundation services the libraries use (ExitChain)
    CurrentUserOptionManager::install();
    DataTableManager::install(false);   // the data table cell pools
    try
    {
        testMatchMakingId();
        testProse();
        testCommunityManager();
        testClientTextManager();
        testCustomerServiceManager();
        testMatchMakingManager();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("communitymanagers_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
