// w26_07_attribute_batch_test.cpp -- the attribute requests of a datapad with more than 1000 objects.
//
// Core3 logs "GetAttributesBatchCommand -- Objects attribute limit exceeded with more than 1000 total objects" when a
// datapad's draft schematic list shows 1606 schematics ([invdiag] icons: 1606 objects).  The original's rules:
//   * every icon the inventory / datapad registers asks for the attributes of its object (CuiIconManager::registerObjectIcon -> requestUpdate), the draft
//     schematic objects with their fake network ids included (DraftSchematicInfo gives each one ClientObject::getNextFakeNetworkId);
//   * requestUpdate collects the ids in a std::set and Game::runGameLoopOnce calls ObjectAttributeManager::update every frame, which sends
//     the WHOLE set as ONE command "getAttributesBatch" (crc of the name, target NetworkId::cms_invalid) with the parameters "<id> <id> ... " (every id followed by
//     one space) and empties the set -- there is no size limit and no throttle;
//   * an id already answered is not asked for again by requestUpdate(id, true); nothing is sent in a frame without requests.
// So the original sends all 1606 ids at once too; Core3's 999 limit (GetAttributesBatchCommand MAXIMUM_BATCH) answers the first 1000 and logs the error.
// The original client causes the same error.  This test pins the original's rules at
// that size: one batch per frame, exactly the requested ids, in the set's order, none repeated, nothing in quiet frames.
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "Crc.h"
#include "DatapadExternals.h"
#include "NetworkId.h"
#include "ObjectAttributeManager.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    int s_checks = 0;
    int s_failures = 0;

    void check(bool condition, const char *what, int line)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL line %d: %s\n", line, what);
        }
    }
#define CHECK(c) check((c), #c, __LINE__)

    struct Command
    {
        uint32_t crc;
        int64_t target;
        std::string params;
    };
    std::vector<Command> s_commands;
    int s_frame = 1;

    int frameNumber() { return s_frame; }
    bool notSinglePlayer() { return false; }
    void enqueue(uint32_t crc, const NetworkId &target, const Unicode::String &params)
    {
        Command c;
        c.crc = crc;
        c.target = target.getValue();
        c.params = Unicode::wideToNarrow(params);
        s_commands.push_back(c);
    }

    // the ids of a command's parameters; `wellFormed` = every id is followed by exactly one space, nothing else
    std::vector<int64_t> parseIds(const std::string &params, bool &wellFormed)
    {
        std::vector<int64_t> ids;
        wellFormed = true;
        size_t i = 0;
        while (i < params.size())
        {
            size_t j = params.find(' ', i);
            if (j == std::string::npos || j == i)
            {
                wellFormed = false;
                break;
            }
            ids.push_back(std::stoll(params.substr(i, j - i)));
            i = j + 1;
        }
        return ids;
    }

    // one frame of the game loop as far as the attribute manager is concerned (Game::runGameLoopOnce)
    void runFrame()
    {
        ObjectAttributeManager::update(0.016f);
        ++s_frame;
    }

    void testDatapadOfManySchematics()
    {
        std::printf("-- 1606 draft schematic icons + 41 inventory icons registered in one frame\n");
        s_commands.clear();
        // the datapad's schematic list: one fake id per schematic object (a 64 bit counter from 1000000000000000)
        std::vector<NetworkId> schematics;
        for (int i = 0; i < 1606; ++i)
            schematics.push_back(ClientObject::getNextFakeNetworkId());
        CHECK(ClientObject::isFakeNetworkId(schematics.front()) && ClientObject::isFakeNetworkId(schematics.back()));
        // the inventory: real server ids
        std::vector<NetworkId> inventory;
        for (int i = 0; i < 41; ++i)
            inventory.push_back(NetworkId(static_cast<NetworkId::NetworkIdType>(281475006664100LL + 7 * i)));

        // registerObjectIcon -> requestUpdate(id, false) for every icon; the inventory registers its icons twice (two viewers of the same object)
        for (size_t i = 0; i < schematics.size(); ++i)
            ObjectAttributeManager::requestUpdate(schematics[i], false);
        for (int pass = 0; pass < 2; ++pass)
            for (size_t i = 0; i < inventory.size(); ++i)
                ObjectAttributeManager::requestUpdate(inventory[i], false);
        CHECK(ObjectAttributeManager::getPendingRequestCount() == schematics.size() + inventory.size());

        runFrame();
        CHECK(s_commands.size() == 1);
        CHECK(ObjectAttributeManager::getPendingRequestCount() == 0);
        if (s_commands.size() == 1)
        {
            const Command &c = s_commands[0];
            CHECK(c.crc == Crc::normalizeAndCalculate("getAttributesBatch"));
            CHECK(c.target == NetworkId::cms_invalid.getValue());
            bool wellFormed = false;
            const std::vector<int64_t> ids = parseIds(c.params, wellFormed);
            CHECK(wellFormed);
            CHECK(ids.size() == 1647);                                   // the original's one batch: no limit (Core3 answers 1000 of them)
            std::set<int64_t> expected;
            for (size_t i = 0; i < schematics.size(); ++i)
                expected.insert(schematics[i].getValue());
            for (size_t i = 0; i < inventory.size(); ++i)
                expected.insert(inventory[i].getValue());
            CHECK(std::vector<int64_t>(expected.begin(), expected.end()) == ids);   // the set's order (ascending ids), every id once
            // the inventory's ids (2.8e14) come before the fake ids (1e15)
            CHECK(!ids.empty() && ids.front() == inventory.front().getValue() && ids.back() == schematics.back().getValue());
            CHECK(c.params.size() == 41 * 16 + 1606 * 17);                 // 15 digit server ids and 16 digit fake ids, each with its space
        }

        // quiet frames: nothing is sent
        for (int i = 0; i < 120; ++i)
            runFrame();
        CHECK(s_commands.size() == 1);

        // the server answers the inventory and the first 959 schematics (1000 answers: what Core3's limit lets through); the rest stays unanswered
        for (size_t i = 0; i < inventory.size(); ++i)
            ObjectAttributeManager::updateAttributes(inventory[i], ObjectAttributeManager::AttributeVector(1, std::make_pair(std::string("volume"), Unicode::narrowToWide("1"))));
        for (size_t i = 0; i < 959; ++i)
            ObjectAttributeManager::updateAttributes(schematics[i], ObjectAttributeManager::AttributeVector());
        CHECK(ObjectAttributeManager::getCachedCount() == 1000);

        // the datapad shows the list again (requestUpdate(id, true): only what has no attributes is asked for) -> one batch of the 647 unanswered ids
        for (size_t i = 0; i < schematics.size(); ++i)
            ObjectAttributeManager::requestUpdate(schematics[i], true);
        for (size_t i = 0; i < inventory.size(); ++i)
            ObjectAttributeManager::requestUpdate(inventory[i], true);
        runFrame();
        CHECK(s_commands.size() == 2);
        if (s_commands.size() == 2)
        {
            bool wellFormed = false;
            const std::vector<int64_t> ids = parseIds(s_commands[1].params, wellFormed);
            CHECK(wellFormed && ids.size() == 647);
            CHECK(!ids.empty() && ids.front() == schematics[959].getValue() && ids.back() == schematics.back().getValue());
        }

        // getAttributes without force / updateIfEmpty never asks (the examine and tooltip reads of a cached object)
        ObjectAttributeManager::AttributeVector av;
        for (size_t i = 0; i < inventory.size(); ++i)
            CHECK(ObjectAttributeManager::getAttributes(inventory[i], av, false, false));
        runFrame();
        CHECK(s_commands.size() == 2);

        // an icon whose object changed asks once (CuiIconManager::update -> requestUpdate after ObjectProperties::updateAndCompareFromObject): one id in the frame
        ObjectAttributeManager::requestUpdate(inventory[3], false);
        ObjectAttributeManager::requestUpdate(inventory[3], false);
        runFrame();
        CHECK(s_commands.size() == 3);
        if (s_commands.size() == 3)
        {
            std::ostringstream one;
            one << inventory[3].getValue() << ' ';
            CHECK(s_commands[2].params == one.str());
        }
        runFrame();
        CHECK(s_commands.size() == 3);
    }

    void testBatchesFollowTheFrames()
    {
        std::printf("-- requests spread over frames: one batch per frame that has requests, each with that frame's ids\n");
        s_commands.clear();
        ObjectAttributeManager::reset();
        size_t requested = 0;
        for (int frame = 0; frame < 30; ++frame)
        {
            const int perFrame = (frame % 3 == 0) ? 0 : 37 * (frame % 5 + 1);   // a frame without requests every third frame
            for (int i = 0; i < perFrame; ++i)
                ObjectAttributeManager::requestUpdate(NetworkId(static_cast<NetworkId::NetworkIdType>(1000000 + frame * 1000 + i)), false);
            requested += static_cast<size_t>(perFrame);
            const size_t before = s_commands.size();
            runFrame();
            CHECK(s_commands.size() == before + (perFrame ? 1u : 0u));
            if (perFrame && s_commands.size() == before + 1)
            {
                bool wellFormed = false;
                CHECK(parseIds(s_commands.back().params, wellFormed).size() == static_cast<size_t>(perFrame) && wellFormed);
            }
        }
        size_t sent = 0;
        for (size_t i = 0; i < s_commands.size(); ++i)
        {
            bool wellFormed = false;
            sent += parseIds(s_commands[i].params, wellFormed).size();
        }
        CHECK(sent == requested);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    DatapadExternals::resetHooks();
    ClientObjectExternals::resetHooks();
    DatapadExternals::hooks().getFrameNumber = &frameNumber;
    ClientObjectExternals::hooks().getSinglePlayer = &notSinglePlayer;
    ClientObjectExternals::hooks().enqueueCommand = &enqueue;
    ObjectAttributeManager::install();
    testDatapadOfManySchematics();
    testBatchesFollowTheFrames();
    ObjectAttributeManager::remove();
    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
