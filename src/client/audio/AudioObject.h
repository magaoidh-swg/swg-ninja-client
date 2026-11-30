// AudioObject.h -- the seam between clientAudio and the Object / CellProperty classes (src/shared/object).
//
// The original clientAudio uses exactly three services of sharedObject's Object:
//   * Object::getTransform_o2w  (listener position/orientation, sound position, hardpoint base)
//   * Object::getParentCell == getCellProperty at the call  (occlusion / obstruction decisions)
//   * the WatchedByList embedded at Object+0x84 (Watcher<Object> members of Audio and Sound2)
// and, for hardpoint attachment, the object's appearance (Object+0x28): `appearance->vtable[1]()` asks "has hardpoints",
// `appearance->vtable[0x38](hardpointName, Transform&)` returns the hardpoint transform.
// AudioObject is the minimal interface the audio code needs; the game binds a real Object through ObjectAudioAdapter
// (src/client/game/audio), which implements the four virtuals.  Tests implement it with a mock.
#ifndef SWG_CLIENT_AUDIO_AUDIOOBJECT_H
#define SWG_CLIENT_AUDIO_AUDIOOBJECT_H

#include "Transform.h"
#include "Watcher.h"
#include "CrcString.h"

// Minimal view of CellProperty used by Sound2::isOccluded / isObstructed
// the original compares `cell->vtable_owner` at CellProperty+0x20 (the building object the cell belongs to).
struct AudioCell
{
    const void *ownerBuilding;   // CellProperty + 0x20

    // CellProperty::getWorldCellProperty: the cell of every object that is not inside a building.  Object::getParentCell
    // never returns null -- it walks the parent chain and falls back to this cell.  Its +0x20 member is not exposed by
    // any audio code path other than the owner comparison, and the world cell has no owning building, so it is modelled as null.
    static const AudioCell &world()
    {
        static const AudioCell cell = { nullptr };
        return cell;
    }
};

class AudioObject
{
public:
    AudioObject() {}
    virtual ~AudioObject() {}

    // Object::getTransform_o2w
    virtual const Transform &getTransform_o2w() const = 0;
    // CellProperty of the object's parent cell; the world cell for objects outside buildings (never returns null)
    virtual const AudioCell *getParentCell() const { return &AudioCell::world(); }
    // true when the object's appearance can report hardpoints (appearance->vtable[1])
    virtual bool hasHardpoints() const { return false; }
    // appearance->vtable[0x38]: appearance-relative hardpoint transform; false when the hardpoint does not exist
    virtual bool getHardpointTransform(const CrcString &hardpointName, Transform &out) const
    {
        (void)hardpointName;
        (void)out;
        return false;
    }

    // Object+0x84 WatchedByList (required by Watcher<T>)
    WatchedByList &getWatchedByList() const { return m_watchedBy; }

private:
    AudioObject(const AudioObject &);
    AudioObject &operator=(const AudioObject &);
    mutable WatchedByList m_watchedBy;
};

typedef Watcher<AudioObject> AudioObjectWatcher;

#endif
