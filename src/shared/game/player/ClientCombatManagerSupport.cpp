// ClientCombatManagerSupport.cpp -- see ClientCombatManagerSupport.h.
#include "ClientCombatManagerSupport.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Iff.h"
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"

#include <cstring>
#include <set>

namespace
{
    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }       // CrcString::operator<
    };
    typedef std::set<const CrcString *, LessCrcStringPointer> ActionNameSet;

    const Tag TAG_CBTM = TAG_STR("CBTM");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_ENTR = TAG_STR("ENTR");
    const Tag TAG_KEY = TAG_STR("KEY ");

    bool s_installed = false;
    ActionNameSet s_actionNameSet;

    void removeAtExit() { ClientCombatManagerSupport::remove(); }

    void load_0002(Iff &iff)
    {
        iff.enterForm(TAG_0002);
        while (!iff.atEndOfForm())
        {
            iff.enterForm(TAG_ENTR);
            iff.enterChunk(TAG_KEY);
            std::string value = iff.read_string();
            // The original copies the key with Iff::read_string, which IGNORES its length argument (0x3ff) and overflows the 1 KB stack buffer for longer
            // keys; this implementation keeps the intended bound (char buffer[1024]; buffer[1023] = 0) instead of reproducing a stack smash.
            if (value.size() > 1023)
                value.resize(1023);
            iff.exitChunk();

            const CrcString *newKey = new PersistentCrcString(value.c_str(), true);
            if (!s_actionNameSet.insert(newKey).second)
            {
                UtilityDiag::warning("ClientCombatManagerSupport: the combat manager iff has multiple entries for combat action name [%s], please fix so that only one entry appears for each combat action name key.", newKey->getString());
                delete newKey;
            }
            iff.exitForm();
        }
        iff.exitForm();
    }

    void load(const char *pathName)
    {
        Iff iff;
        IffSource::open(pathName, iff, false);
        iff.enterForm(TAG_CBTM);
        const Tag version = iff.getCurrentName();
        if (version == TAG_0002)
            load_0002(iff);
        else
        {
            char buffer[5];
            for (int i = 0; i < 4; ++i)
            {
                const unsigned char c = static_cast<unsigned char>(version >> (24 - 8 * i));
                buffer[i] = (c >= 32 && c < 127) ? static_cast<char>(c) : '?';                         // isprint-style test
            }
            buffer[4] = '\0';
            UtilityDiag::fatal("ClientCombatManagerSupport: unsupported client combat manager file version [%s].", buffer);
        }
        iff.exitForm();
    }
}

void ClientCombatManagerSupport::install(const char *clientCombatManagerPath)
{
    if (s_installed)
        UtilityDiag::fatal("ClientCombatManagerSupport already installed.");
    load(clientCombatManagerPath);
    s_installed = true;
    ExitChain::add(removeAtExit, "ClientCombatManagerSupport");
}

void ClientCombatManagerSupport::remove()
{
    if (!s_installed)
        UtilityDiag::fatal("ClientCombatManagerSupport not installed.");
    s_installed = false;
    for (ActionNameSet::iterator i = s_actionNameSet.begin(); i != s_actionNameSet.end(); ++i)
        delete *i;
    s_actionNameSet.clear();
}

bool ClientCombatManagerSupport::doesCombatActionNameExist(const CrcString &combatActionName)
{
    if (!s_installed)
        UtilityDiag::fatal("ClientCombatManagerSupport not installed.");
    return s_actionNameSet.find(&combatActionName) != s_actionNameSet.end();
}

bool ClientCombatManagerSupport::isInstalled() { return s_installed; }
int ClientCombatManagerSupport::getActionCount() { return static_cast<int>(s_actionNameSet.size()); }
