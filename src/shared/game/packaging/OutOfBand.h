// OutOfBand.h -- OutOfBand<ValueType>: an OutOfBandBase that carries a pointer to its decoded payload.
//
#ifndef SWG_SHARED_GAME_PACKAGING_OUTOFBAND_H
#define SWG_SHARED_GAME_PACKAGING_OUTOFBAND_H

#include "OutOfBandBase.h"

template <typename ValueType>
class OutOfBand : public OutOfBandBase
{
public:
    OutOfBand(char typeId, int position, ValueType *object) : OutOfBandBase(typeId, position), object(object) {}
    ~OutOfBand() {}

    const ValueType *getObject() const { return object; }
    ValueType *getObject() { return object; }

private:
    OutOfBand &operator=(const OutOfBand &rhs);
    OutOfBand(const OutOfBand &source);

    ValueType *const object;
};

#endif
