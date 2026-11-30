// StartTrailsAction.h -- the runtime action of the "TSTR" playback action template: starts the swoosh trails of a combat action on the attacker -- one trail per
// bit of the combat action's trail bit field (the script's int variable; ConfigClientGame forceTrailsOnAllActions sets them all): bit 0 left ankle, bit 1 right
// ankle, bit 2 left hand, bit 3 right hand (single point swooshes on those skeleton hardpoints), bit 4 the weapon trails (tr1s..tr1e and tr2s..tr2e of the actor's
// appearance: a two point swoosh between the pair, one point when only the start exists), coloured with the weapon's swoosh colour.  The trails live on as
// child objects of the actor until StopTrailsActionTemplate or the action's cleanup / destruction stops them.
//
#ifndef SWG_CLIENT_GAME_COMBAT_STARTTRAILSACTION_H
#define SWG_CLIENT_GAME_COMBAT_STARTTRAILSACTION_H

#include "PlaybackAction.h"
#include "Watcher.h"

#include <memory>
#include <string>
#include <vector>

class Object;
class StartTrailsActionTemplate;
class VectorArgb;

class StartTrailsAction : public PlaybackAction
{
public:
    enum TrailBits
    {
        TB_leftAnkle = 0x01,     // "lankle"
        TB_rightAnkle = 0x02,    // "rankle"
        TB_leftHand = 0x04,      // "hold_l"
        TB_rightHand = 0x08,     // "hold_r"
        TB_weapon = 0x10         // "tr1s" / "tr1e", "tr2s" / "tr2e" of the actor's appearance
    };

    static void install();
    static void remove();
    static bool isInstalled();

    explicit StartTrailsAction(const StartTrailsActionTemplate &actionTemplate);
    virtual ~StartTrailsAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);                 // slot 4 (always false)

    // every trail object still alive is told to stop (SwooshAppearance::kill when it has an appearance, else Object::kill) and is scheduled for
    // alter; the watchers and the vector go.  Called by StopTrailsActionTemplate::update through GamePlaybackServices::Hooks::stopTrails.
    void stopTrails();

    // creates the trail objects of `trailBits` on `actor` (children of it), appending their watchers to `trails`
    static void createTrails(unsigned trailBits, std::vector<std::unique_ptr<Watcher<Object> > > &trails, Object &actor, const std::string &swooshName,
                             const VectorArgb &color);

    // test support
    bool hasTrailList() const { return m_hasTrails; }
    int  getTrailCount() const { return static_cast<int>(m_trails.size()); }
    Object *getTrailObject(int index) const { return m_trails[static_cast<size_t>(index)]->getPointer(); }

private:
    StartTrailsAction(const StartTrailsAction &);
    StartTrailsAction &operator=(const StartTrailsAction &);

    const StartTrailsActionTemplate &getOurTemplate() const;

    bool m_hasTrails;                                                              // +8 != 0
    std::vector<std::unique_ptr<Watcher<Object> > > m_trails;                       // *(+8)
};

#endif
