// Dynamics.cpp -- see Dynamics.h.
#include "Dynamics.h"
#include "AlterResult.h"

Dynamics::Dynamics(Object *owner) : m_owner(owner) {}

Dynamics::~Dynamics()
{
    m_owner = nullptr;
}

float Dynamics::alter(float)
{
    return AlterResult::cms_keepNoAlter;
}
