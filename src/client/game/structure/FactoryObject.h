// FactoryObject.h -- a factory crate: a tangible object whose volume container holds the (identical) items it manufactured; the client reads the template
// of the first item to show what the crate contains.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_FACTORYOBJECT_H
#define SWG_CLIENT_GAME_STRUCTURE_FACTORYOBJECT_H

#include "TangibleObject.h"

class ObjectTemplate;
class SharedFactoryObjectTemplate;

class FactoryObject : public TangibleObject
{
public:
    explicit FactoryObject(const SharedFactoryObjectTemplate *newTemplate);
    virtual ~FactoryObject();

    const char *getContainedTemplateName() const;
    const ObjectTemplate *getContainedObjectTemplate() const;
    const ClientObject *getContainedObject() const;

private:
    FactoryObject();
    FactoryObject(const FactoryObject &);
    FactoryObject &operator=(const FactoryObject &);
};

#endif
