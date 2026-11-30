// SharedObjectTemplateInterface.h -- pure-virtual bridge that lets shared code ask the (client or server) game object
// layer questions about a SharedObjectTemplate.
//
// The vtable of the original is { [0] deleting destructor, [1..4] pure virtual }.  The four pure slots are
// getSharedTemplate(Object const *), isShipObject(Object const *), getShipChassisType(Object const *) and
// getShipComponentCrc(Object const *, int chassisSlot); ClientSharedObjectTemplateInterface implements them.
#ifndef SWG_SHARED_GAME_SHAREDOBJECTTEMPLATEINTERFACE_H
#define SWG_SHARED_GAME_SHAREDOBJECTTEMPLATEINTERFACE_H

#include <cstdint>

class Object;
class SharedObjectTemplate;

class SharedObjectTemplateInterface
{
public:
    SharedObjectTemplateInterface();
    virtual ~SharedObjectTemplateInterface();

    virtual SharedObjectTemplate const *getSharedTemplate(Object const *object) const = 0;
    virtual bool isShipObject(Object const *object) const = 0;
    virtual uint32_t getShipChassisType(Object const *object) const = 0;
    virtual uint32_t getShipComponentCrc(Object const *object, int chassisSlot) const = 0;

private:
    SharedObjectTemplateInterface(SharedObjectTemplateInterface const &);
    SharedObjectTemplateInterface &operator=(SharedObjectTemplateInterface const &);
};

#endif
