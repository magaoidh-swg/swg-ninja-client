// ObjectNotification.cpp -- see ObjectNotification.h.
#include "ObjectNotification.h"

ObjectNotification::ObjectNotification() {}
ObjectNotification::~ObjectNotification() {}       // deleting form

int ObjectNotification::getPriority() const { return 0; }

void ObjectNotification::addToWorld(Object &) const {}
void ObjectNotification::removeFromWorld(Object &) const {}

bool ObjectNotification::positionChanged(Object &, bool, const Vector &) const { return true; }
void ObjectNotification::rotationChanged(Object &, bool) const {}
bool ObjectNotification::positionAndRotationChanged(Object &, bool, const Vector &) const { return true; }
void ObjectNotification::cellChanged(Object &, bool) const {}
void ObjectNotification::extentChanged(Object &) const {}
void ObjectNotification::pobFixupComplete(Object &) const {}
