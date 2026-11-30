// ---------------------------------------------------------------------------------------------------------------------
// hand-written part

SharedObjectTemplate *SharedObjectTemplate::asSharedObjectTemplate() { return this; }
SharedObjectTemplate const *SharedObjectTemplate::asSharedObjectTemplate() const { return this; }

// DataResource::preloadAssets; if (m_clientAssets == 0) m_clientAssets = new ClientAssets(this)
// (fetches the appearance template for appearanceFilename and the portal property template for
// portalLayoutFilename). UNIMPLEMENTED beyond creating the empty holder: the AppearanceTemplateList and
// PortalPropertyTemplateList belong to other libraries.
void SharedObjectTemplate::preloadAssets() const
{
    DataResource::preloadAssets();
    if (!m_clientAssets)
    {
        m_clientAssets.reset(new ClientAssets());
        m_clientAssets->appearanceTemplate = 0;
        m_clientAssets->portalPropertyTemplate = 0;
        if (m_appearanceFilename.isLoaded() || m_portalLayoutFilename.isLoaded())
            ObjectTemplateSupport::reportUnimplemented("SharedObjectTemplate::preloadAssets: appearance and portal property template preloading");
    }
}

// dtor of the holder releases both templates
void SharedObjectTemplate::garbageCollect() const
{
    DataResource::garbageCollect();
    m_clientAssets.reset();
}

namespace
{
    SharedObjectTemplate::ClientDataLoader s_clientDataLoader = 0;
}

// SetupClientGame passes -> ClientDataTemplateList::fetch
void SharedObjectTemplate::setClientDataLoader(ClientDataLoader loader) { s_clientDataLoader = loader; }
SharedObjectTemplate::ClientDataLoader SharedObjectTemplate::getClientDataLoader() { return s_clientDataLoader; }

// 0x350 (ClientObject reads it)
const SharedObjectTemplateClientData *SharedObjectTemplate::getClientData() const { return static_cast<const SharedObjectTemplateClientData *>(m_clientData); }

#include "ArrangementDescriptorList.h"
#include "SlotDescriptorList.h"

// resolves slotDescriptorFilename -> m_slotDescriptor, arrangementDescriptorFilename ->
// m_arrangementDescriptor and, through the hook, clientDataFile -> m_clientData.
// The descriptors come from SlotDescriptorList / ArrangementDescriptorList (src/shared/container).  The client data: when the hook is set and the
// parameter (this template's or, if it did not load it, the nearest base template's) is not empty, the hook's result is kept
// at +0x350 (the template never releases it, as the original).  The base walk here notes no missing parameter.
void SharedObjectTemplate::postLoad()
{
    ObjectTemplate::postLoad();
    // the filename parameter of this template or, when it did not load it, of the nearest base template; a non empty name is fetched and kept
    // (the template never releases the descriptors, as the original).  The lists exist once SetupSharedObject has run (tests that load templates without it keep NULL).
    if (SlotDescriptorList::isInstalled())
    {
        const SharedObjectTemplate *t = this;
        while (t && !t->m_slotDescriptorFilename.isLoaded())
            t = t->baseTemplate();
        if (t && !t->m_slotDescriptorFilename.getValue().empty())
            m_slotDescriptor = const_cast<SlotDescriptor *>(SlotDescriptorList::fetch(t->m_slotDescriptorFilename.getValue()));
    }
    if (ArrangementDescriptorList::isInstalled())
    {
        const SharedObjectTemplate *t = this;
        while (t && !t->m_arrangementDescriptorFilename.isLoaded())
            t = t->baseTemplate();
        if (t && !t->m_arrangementDescriptorFilename.getValue().empty())
            m_arrangementDescriptor = const_cast<ArrangementDescriptor *>(ArrangementDescriptorList::fetch(t->m_arrangementDescriptorFilename.getValue()));
    }
    if (s_clientDataLoader)
    {
        const SharedObjectTemplate *t = this;
        while (t && !t->m_clientDataFile.isLoaded())
            t = t->baseTemplate();
        if (t && !t->m_clientDataFile.getValue().empty())
            m_clientData = const_cast<SharedObjectTemplateClientData *>(s_clientDataLoader(t->m_clientDataFile.getValue().c_str()));
    }
    else if (m_clientDataFile.isLoaded())
        ObjectTemplateSupport::reportUnimplemented("SharedObjectTemplate::postLoad: no client data loader is set");
}
