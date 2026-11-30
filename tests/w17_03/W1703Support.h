// W1703Support.h -- TEST-ONLY helpers of the crafting / resource flow tests: a writer that lays bytes out the way the Core3 server's BaseMessage does
// (engine3 insertShort / insertInt / insertLong / insertFloat / insertAscii / insertUnicode, little endian), the Core3 packets of the crafting and
// resource flow built exactly as the Core3 classes named next to each builder build them, a reader that takes the client's outgoing bytes apart the way Core3's parsers do
// (Message::parseInt / parseLong / parseByte / parseUnicode, StringTokenizer::getIntToken / getLongToken), and a recording command queue host.
#ifndef SWG_TESTS_W17_03_SUPPORT_H
#define SWG_TESTS_W17_03_SUPPORT_H

#include "Archive.h"
#include "ByteStream.h"
#include "ClientCommandQueue.h"
#include "Crc.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace W1703
{
    // ---- the Core3 writer (engine3 BaseMessage) ------------------------------------------------------------------------------------------------------------------
    struct Core3Writer
    {
        std::vector<uint8_t> b;
        void insertByte(uint32_t v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(uint32_t v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertFloat(float f) { uint32_t v; std::memcpy(&v, &f, 4); insertInt(v); }
        void insertAscii(const std::string &s) { insertShort(static_cast<uint32_t>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
        void insertUnicode(const std::string &s) { insertInt(static_cast<uint32_t>(s.size())); for (size_t i = 0; i < s.size(); ++i) insertShort(static_cast<uint8_t>(s[i])); }
        void insertStringId(const std::string &file, const std::string &name) { insertAscii(file); insertInt(0); insertAscii(name); }   // BaseLineMessage::insertStringId
        // insertInt(offset, value) / insertShort(offset, value): the in-place writes of setSize() / close() / finish().  The engine3 BaseMessage buffer starts with a 4 byte
        // transport header (00 09 + the sequence) that is not part of the game message: Core3's offsets and size() count it (the list size of
        // ResourceListForSurveyMessage at 10 is the int after the u16 operand count and the u32 crc; BaseLineMessage::setSize writes size() - 27 at 23)
        static const size_t kEngineHeader = 4;
        size_t engineSize() const { return b.size() + kEngineHeader; }
        void putIntAt(size_t engineOffset, uint32_t v) { const size_t o = engineOffset - kEngineHeader; for (int i = 0; i < 4; ++i) b[o + i] = static_cast<uint8_t>((v >> (8 * i)) & 0xff); }
        void putShortAt(size_t engineOffset, uint32_t v) { const size_t o = engineOffset - kEngineHeader; b[o] = static_cast<uint8_t>(v & 0xff); b[o + 1] = static_cast<uint8_t>((v >> 8) & 0xff); }
        Archive::ByteStream stream() const { return Archive::ByteStream(b.empty() ? nullptr : &b[0], b.size()); }
    };

    // server/zone/packets/object/ObjectControllerMessage.h: u16 5, u32 0x80CE5E46, u32 header1, u32 header2 (the message id), u64 object id, u32 0 (the value)
    inline Core3Writer objectControllerMessage(uint64_t objectId, uint32_t header1, uint32_t messageId)
    {
        Core3Writer w;
        w.insertShort(0x05);
        w.insertInt(0x80CE5E46);
        w.insertInt(header1);
        w.insertInt(messageId);
        w.insertLong(objectId);
        w.insertInt(0x00);
        return w;
    }

    // server/zone/packets/BaseLineMessage.h: u16 5, u32 0x68A75F0C, u64 id, u32 type, u8 package, u32 size (setSize: the bytes after offset 27), u16 operand count
    struct Core3Baseline : public Core3Writer
    {
        Core3Baseline(uint64_t id, uint32_t type, uint8_t package, uint16_t operands)
        {
            insertShort(0x05);
            insertInt(0x68A75F0C);
            insertLong(id);
            insertInt(type);
            insertByte(package);
            insertInt(0);
            insertShort(operands);
        }
        void setSize() { putIntAt(23, static_cast<uint32_t>(engineSize() - 27)); }
    };

    // server/zone/packets/DeltaMessage.h: u16 5, u32 0x12862153, u64 id, u32 type, u8 package, u32 size, u16 update count (written by close()); startUpdate counts
    struct Core3Delta : public Core3Writer
    {
        int updateCount;
        Core3Delta(uint64_t id, uint32_t type, uint8_t package) : updateCount(0)
        {
            insertShort(0x05);
            insertInt(0x12862153);
            insertLong(id);
            insertInt(type);
            insertByte(package);
            insertInt(0);
            insertShort(0);
        }
        void startUpdate(uint16_t index) { ++updateCount; insertShort(index); }
        void addIntUpdate(uint16_t index, uint32_t value) { startUpdate(index); insertInt(value); }
        void startList(uint32_t count, uint32_t updateCounter) { insertInt(count); insertInt(updateCounter); }
        void addListFloatElement(uint16_t index, float value) { insertByte(0x01); insertShort(index); insertFloat(value); }
        void removeListFloatElement(uint16_t index, float value) { insertByte(0x02); insertShort(index); insertFloat(value); }
        void close() { putIntAt(23, static_cast<uint32_t>(engineSize() - 27)); putShortAt(27, static_cast<uint32_t>(updateCount)); }
    };

    const uint32_t kMSCO = 0x4D53434F;   // 'MSCO'
    const uint32_t kPLAY = 0x504C4159;   // 'PLAY'
    const uint32_t kRCNO = 0x52434E4F;   // 'RCNO'

    // ---- the Core3 parsers (engine3 Message) ------------------------------------------------------------------------------------------------------------------------
    struct Core3Reader
    {
        Core3Reader(const uint8_t *d, size_t n) : data(d), size(n), offset(0), overrun(false) {}
        const uint8_t *data;
        size_t size, offset;
        bool overrun;
        uint32_t parseByte() { if (offset + 1 > size) { overrun = true; return 0; } return data[offset++]; }
        uint32_t parseShort() { const uint32_t lo = parseByte(); return lo | (parseByte() << 8); }
        uint32_t parseInt() { const uint32_t lo = parseShort(); return lo | (parseShort() << 16); }
        uint64_t parseLong() { const uint64_t lo = parseInt(); return lo | (static_cast<uint64_t>(parseInt()) << 32); }
        float parseFloat() { const uint32_t v = parseInt(); float f; std::memcpy(&f, &v, 4); return f; }
        std::string parseUnicode() { const uint32_t n = parseInt(); std::string s; for (uint32_t i = 0; i < n && !overrun; ++i) s.push_back(static_cast<char>(parseShort())); return s; }
        size_t remaining() const { return size - offset; }
    };

    // engine3 StringTokenizer over the command parameters (white space separated tokens; getIntToken / getLongToken read the next one)
    struct Core3Tokenizer
    {
        explicit Core3Tokenizer(const std::string &text) : in(text) {}
        std::istringstream in;
        bool hasMoreTokens() { in >> std::ws; return in.peek() != std::char_traits<char>::eof(); }
        int getIntToken() { std::string t; in >> t; return std::atoi(t.c_str()); }
        long long getLongToken() { std::string t; in >> t; return std::atoll(t.c_str()); }
    };

    // ---- the command queue host: every command the queue sends to the server --------------------------------------------------------------------------------------
    struct SentCommand
    {
        uint32_t sequence, hash;
        int64_t target;
        std::string params;
    };

    inline std::string narrow(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    class RecordingQueueHost : public ClientCommandQueue::Host
    {
    public:
        explicit RecordingQueueHost(int64_t player = 4242) : playerId(player) {}
        int64_t playerId;
        std::vector<SentCommand> sent;
        std::vector<std::string> messages;
        virtual bool hasPlayer() const { return true; }
        virtual bool hasPlayerCreature() const { return true; }
        virtual NetworkId getPlayerNetworkId() const { return NetworkId(playerId); }
        virtual NetworkId getPlayerIntendedTarget() const { return NetworkId(); }
        virtual NetworkId findObjectByName(const Unicode::String &) const { return NetworkId(); }
        virtual bool isTestIoWinMode() const { return false; }
        virtual void sendCommandToServer(uint32_t seq, uint32_t hash, const NetworkId &target, const Unicode::String &params)
        {
            SentCommand c = { seq, hash, target.getValue(), narrow(params) };
            sent.push_back(c);
        }
        virtual void sendRemoveToServer(uint32_t) {}
        virtual void sendSystemMessage(const Unicode::String &text) { messages.push_back(narrow(text)); }
        virtual Unicode::String localizeProse(const StringId &, const Unicode::String &, const Unicode::String &, const Unicode::String &) { return Unicode::String(); }
        virtual Unicode::String localizeProseTargetStringId(const StringId &, const StringId &) { return Unicode::String(); }
        virtual Unicode::String localize(const StringId &id) { return id.localize(); }
        virtual bool tryLocalize(const StringId &, Unicode::String &) { return false; }
        virtual Unicode::String getLocomotionText(int) { return Unicode::String(); }
        virtual Unicode::String getStateText(int) { return Unicode::String(); }

        bool hasCommand(const char *name, int64_t target, const char *params) const
        {
            const uint32_t hash = Crc::normalizeAndCalculate(name);
            for (size_t i = 0; i < sent.size(); ++i)
                if (sent[i].hash == hash && sent[i].target == target && (!params || sent[i].params == params))
                    return true;
            return false;
        }
        const SentCommand *find(const char *name) const
        {
            const uint32_t hash = Crc::normalizeAndCalculate(name);
            for (size_t i = 0; i < sent.size(); ++i)
                if (sent[i].hash == hash)
                    return &sent[i];
            return nullptr;
        }
    };
}

#endif
