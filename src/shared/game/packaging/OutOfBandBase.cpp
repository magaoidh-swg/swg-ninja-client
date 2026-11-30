// OutOfBandBase.cpp -- see OutOfBandBase.h.
#include "OutOfBandBase.h"

OutOfBandBase::OutOfBandBase(char t, int p) : position(p), typeId(static_cast<unsigned char>(t))
{
}

OutOfBandBase::~OutOfBandBase()
{
}

int OutOfBandBase::getPosition() const
{
    return position;
}

unsigned char OutOfBandBase::getTypeId() const
{
    return typeId;
}
