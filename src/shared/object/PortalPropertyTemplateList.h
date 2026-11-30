// PortalPropertyTemplateList.h -- the shared, reference counted set of loaded portal layouts (.pob), keyed by file name.
//
#ifndef SWG_SHARED_OBJECT_PORTALPROPERTYTEMPLATELIST_H
#define SWG_SHARED_OBJECT_PORTALPROPERTYTEMPLATELIST_H

class CrcString;
class PortalPropertyTemplate;

class PortalPropertyTemplateList
{
public:
    // the caller owns one reference (release with PortalPropertyTemplate::release).  Fatal when the file cannot be opened.
    static PortalPropertyTemplate *fetch(const CrcString &name);
    // called by the template destructor: drops the registration of this very template (a template that was constructed directly and never
    // registered is left alone, the original erased by name)
    static void deregister(const PortalPropertyTemplate &portalPropertyTemplate);
    // number of registered templates (the original has no accessor; test support, mirrors)
    static int getCount();

private:
    PortalPropertyTemplateList();
};

#endif
