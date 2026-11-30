// NetworkIdManager.h -- the process wide NetworkId -> Object map.
//
#ifndef SWG_SHARED_OBJECT_NETWORKIDMANAGER_H
#define SWG_SHARED_OBJECT_NETWORKIDMANAGER_H

#include "NetworkId.h"

#include <cstddef>
#include <vector>

class Object;

class NetworkIdManager
{
public:
    static void addObject(Object &object);
    static Object *getObjectById(const NetworkId &id);
    static void removeObject(const Object &object);
    static size_t getObjectCount();
    static std::vector<Object *> getAllObjects();               // unordered snapshot (diagnostics / leak reports)
    static void clearForTesting();
};

#endif
