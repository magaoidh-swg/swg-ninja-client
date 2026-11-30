// SwgCuiCommunityMessages.cpp -- see SwgCuiCommunityMessages.h.
#include "SwgCuiCommunityMessages.h"

#include "ControllerPayloads.h"
#include "Transceiver.h"

namespace
{
    // the process wide transceivers (static objects of the original)
    template <class T> T &once() { static T *const t = new T; return *t; }

    typedef MessageDispatch::Transceiver<const SwgCuiCommunityMessages::CharacterMatchResults &, SwgCuiCommunityMessages::CharacterMatchRetrieved> CharacterMatchRetrievedTransceiver;
    typedef MessageDispatch::Transceiver<const MatchMakingId &, SwgCuiCommunityMessages::WhoStatusChanged> WhoStatusChangedTransceiver;
    typedef MessageDispatch::Transceiver<const int &, SwgCuiCommunityMessages::SpokenLanguageChanged> SpokenLanguageChangedTransceiver;
}

void SwgCuiCommunityMessages::emitCharacterMatchRetrieved(const CharacterMatchResults &results) { once<CharacterMatchRetrievedTransceiver>().emitMessage(results); }
void SwgCuiCommunityMessages::emitWhoStatusChanged(const MatchMakingId &id) { once<WhoStatusChangedTransceiver>().emitMessage(id); }
void SwgCuiCommunityMessages::emitSpokenLanguageChanged(int languageId) { once<SpokenLanguageChangedTransceiver>().emitMessage(languageId); }

void SwgCuiCommunityMessages::convertResults(const MatchMakingCharacterResultsData &data, CharacterMatchResults &out)
{
    out.clear();
    for (size_t i = 0; i < data.results.size(); ++i)
    {
        const MatchMakingCharacterResultsData::Result &source = data.results[i];
        MatchMakingCharacterResult result;
        MatchMakingId id;
        id.setBits(source.values);                                       // MatchMakingId::setBits
        result.setMatchMakingId(id);
        result.setName(Unicode::String(source.name.begin(), source.name.end()));
        result.setCity(source.text0);
        result.setPlanet(source.text1);
        result.setSpecies(static_cast<int>(source.value));
        result.setGuildAbbrev(source.text2);
        result.setTitle(source.text3);
        out.push_back(result);
    }
}
