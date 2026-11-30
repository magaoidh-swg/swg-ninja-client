// ClientObject.cpp -- see ClientObject.h.
#include "ClientObject.h"

#include "AlterResult.h"
#include "ArrangementDescriptorList.h"
#include "ClientObjectExternals.h"
#include "ExitChain.h"
#include "GameObjectTypes.h"
#include "Fatal.h"
#include "LayerProperty.h"
#include "LocalizationManager.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "Property.h"
#include "SharedObjectTemplate.h"
#include "UnicodeUtils.h"
#include "SlotDescriptorList.h"

#include <algorithm>
#include <map>

namespace
{
    // function-local statics: ClientObjects may be destroyed after the statics of this translation unit during process shutdown
    bool s_viewer = false;
    uint32_t s_nextUniqueId = 1;
    // client side fake network ids start at 1,000,000,000,000,000 (also the initial value of the next fake id)
    const NetworkId::NetworkIdType s_firstFakeNetworkId = 1000000000000000LL;
    NetworkId::NetworkIdType s_nextFakeNetworkId = 1000000000000000LL;

    typedef std::map<uint32_t, ClientObject *> IdObjectMap;
    IdObjectMap &idObjectMap()                              // std::map<uint32, ClientObject *>
    {
        static IdObjectMap *const map = new IdObjectMap;
        return *map;
    }

    typedef MessageDispatch::Transceiver<const ClientObject::Messages::ContainerMsg &, ClientObject::Messages::AddedToContainer> AddedToContainerTransceiver;
    typedef MessageDispatch::Transceiver<const ClientObject::Messages::ContainerMsg &, ClientObject::Messages::RemovedFromContainer> RemovedFromContainerTransceiver;
    typedef MessageDispatch::Transceiver<const ClientObject &, ClientObject::Messages::ComplexityChange> ComplexityTransceiver;
    typedef MessageDispatch::Transceiver<const ClientObject &, ClientObject::Messages::BankBalance> BankTransceiver;
    typedef MessageDispatch::Transceiver<const ClientObject &, ClientObject::Messages::CashBalance> CashTransceiver;
    typedef MessageDispatch::Transceiver<const ClientObject::Messages::NameChanged::Payload &, ClientObject::Messages::NameChanged> NameChangedTransceiver;

    // the process wide transceiver objects
    AddedToContainerTransceiver &addedToContainerTransceiver() { static AddedToContainerTransceiver *const t = new AddedToContainerTransceiver; return *t; }
    RemovedFromContainerTransceiver &removedFromContainerTransceiver() { static RemovedFromContainerTransceiver *const t = new RemovedFromContainerTransceiver; return *t; }
    ComplexityTransceiver &complexityTransceiver() { static ComplexityTransceiver *const t = new ComplexityTransceiver; return *t; }
    BankTransceiver &bankTransceiver() { static BankTransceiver *const t = new BankTransceiver; return *t; }
    CashTransceiver &cashTransceiver() { static CashTransceiver *const t = new CashTransceiver; return *t; }
    NameChangedTransceiver &nameChangedTransceiver() { static NameChangedTransceiver *const t = new NameChangedTransceiver; return *t; }

    // property ids read from the getClassPropertyId functions
    const PropertyId s_slottedContainmentPropertyId = 0xed3067a9u;
    const PropertyId s_volumeContainmentPropertyId = 0x8701647cu;
    const PropertyId s_layerPropertyId = 0x78e8a2d2u;

    ClientObjectExternals::Hooks &hooks() { return ClientObjectExternals::hooks(); }

    // ContainerInterface: the object the ContainedByProperty of `object` points at (NULL when there is none)
    Object *getContainedByObject(const Object &object)
    {
        const ContainedByProperty *const containedBy = object.getContainedByProperty();   // vtable slot 9 (+0x24)
        if (!containedBy)
            return 0;
        return ObjectExternals::hooks().containedByPropertyGetContainedBy(containedBy);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// ClientSynchronizedUi

// package->unpack(source) (vtable +0xc of the AutoDeltaByteStream at +8), then slot 1
void ClientSynchronizedUi::applyBaselines(Archive::ReadIterator &source)
{
    m_package->unpack(source);
    endBaselines();
}

// unpackDeltas (+0x18) followed by clearDeltas (+0x1c)
void ClientSynchronizedUi::applyDeltas(Archive::ReadIterator &source)
{
    m_package->unpackDeltas(source);
    m_package->clearDeltas();
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// install

// The original: InstallTimer("ClientObject::install"); the viewer flag = viewer; ExitChain::add(an empty function, "ClientObject::remove")
void ClientObject::install(bool viewer)
{
    s_viewer = viewer;
}

bool ClientObject::isViewer() { return s_viewer; }

// NetworkId, then the 64 bit counter is incremented
const NetworkId ClientObject::getNextFakeNetworkId()
{
    const NetworkId result(s_nextFakeNetworkId);
    ++s_nextFakeNetworkId;
    return result;
}

// id >= the first fake network id (signed high word, unsigned low word == signed 64 bit compare)
bool ClientObject::isFakeNetworkId(const NetworkId &id)
{
    return id.getValue() >= s_firstFakeNetworkId;
}

// std::map<uint32, ClientObject *>::find
ClientObject *ClientObject::findClientObjectByUniqueId(uint32_t id)
{
    const IdObjectMap::const_iterator i = idObjectMap().find(id);
    return i == idObjectMap().end() ? 0 : i->second;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// construction

ClientObject::ClientObject(const SharedObjectTemplate *newTemplate)
    : Object(newTemplate, NetworkId::cms_invalid),
      m_arrangementDescriptor(0),
      m_authoritativeClientServerPackage(), m_authoritativeClientServerPackage_np(), m_firstParentAuthClientServerPackage(),
      m_firstParentAuthClientServerPackage_np(), m_sharedPackage(), m_sharedPackage_np(),
      m_synchronizedUi(0), m_transferInProgress(false), m_localizedNameDirty(true),
      m_containedByChange(0), m_arrangementChange(0), m_beginBaselines(false), m_initialized(false), m_localizedName(),
      m_volume(0), m_objectName(), m_nameStringId(), m_complexity(0.0f), m_authServerProcessId(0), m_cashBalance(0), m_bankBalance(0),
      m_clientCached(false), m_uniqueId(s_nextUniqueId++), m_auxilliaryObjectVector(0)
{
    construct(newTemplate, hooks().getTangibleNotification());
}

ClientObject::ClientObject(const SharedObjectTemplate *newTemplate, const ObjectNotification *notification)
    : Object(newTemplate, NetworkId::cms_invalid),
      m_arrangementDescriptor(0),
      m_authoritativeClientServerPackage(), m_authoritativeClientServerPackage_np(), m_firstParentAuthClientServerPackage(),
      m_firstParentAuthClientServerPackage_np(), m_sharedPackage(), m_sharedPackage_np(),
      m_synchronizedUi(0), m_transferInProgress(false), m_localizedNameDirty(true),
      m_containedByChange(0), m_arrangementChange(0), m_beginBaselines(false), m_initialized(false), m_localizedName(),
      m_volume(0), m_objectName(), m_nameStringId(), m_complexity(0.0f), m_authServerProcessId(0), m_cashBalance(0), m_bankBalance(0),
      m_clientCached(false), m_uniqueId(s_nextUniqueId++), m_auxilliaryObjectVector(0)
{
    construct(newTemplate, notification);
}

// the part after the member initialisers.  `notification` is the object that the original takes by reference (default
// ClientWorld::getTangibleNotification).
void ClientObject::construct(const SharedObjectTemplate *newTemplate, const ObjectNotification *notification)
{
    idObjectMap().insert(std::make_pair(m_uniqueId, this));

    if (newTemplate)
    {
        const TemplateStringId objectName = newTemplate->getObjectName();
        m_nameStringId = StringId(objectName.table, objectName.index);      // the source object is not set yet, no callback
    }

    // properties that allow the object to be added to containers and slots
    if (Property *const containedBy = hooks().createContainedByProperty(*this))
        addProperty(*containedBy);

    Property *const slottedContainment = hooks().createSlottedContainmentProperty(*this);
    if (slottedContainment)
        addProperty(*slottedContainment);

    if (newTemplate)
    {
        const std::string &arrangementName = newTemplate->getArrangementDescriptorFilename();
        if (!arrangementName.empty())
        {
            m_arrangementDescriptor = ArrangementDescriptorList::fetch(arrangementName);
            const int arrangementCount = m_arrangementDescriptor->getArrangementCount();
            for (int i = 0; i < arrangementCount; ++i)
                hooks().slottedContainmentAddArrangement(slottedContainment, m_arrangementDescriptor->getArrangement(i));
        }
    }

    addSharedVariable(m_complexity);                 // +0x214
    addSharedVariable(m_nameStringId);               // +0x1c8
    addSharedVariable(m_objectName);                 // +0x19c
    addSharedVariable(m_volume);                     // +0x188
    addClientServerVariable(m_bankBalance);          // +0x260
    addClientServerVariable(m_cashBalance);          // +0x244
    addSharedVariable_np(m_authServerProcessId);     // +0x230

    // In single player mode (or without a scene) every ClientObject gets a fake NetworkId and a volume of one.
    if (hooks().getSinglePlayer() || !hooks().hasScene())
    {
        setNetworkId(getNextFakeNetworkId());
        m_volume.set(1);
    }

    {
        const int volume = m_volume.get() < 1 ? 1 : m_volume.get();
        if (Property *const volumeContainment = hooks().createVolumeContainmentProperty(*this, volume))
            addProperty(*volumeContainment);
    }

    if (newTemplate)
    {
        switch (newTemplate->getContainerType())
        {
        case 1:   // CT_slotted
        case 5:   // CT_ridable
        {
            const SlotDescriptor *const slotDescriptor = SlotDescriptorList::fetch(newTemplate->getSlotDescriptorFilename());
            if (slotDescriptor)
            {
                // the original keeps the descriptor in the template (+0x348, resolved in postLoad) and borrows it; fetch added a reference
                if (Property *const container = hooks().createSlottedContainer(*this, slotDescriptor->getSlots()))
                    addProperty(*container);
                slotDescriptor->release();
            }
            break;
        }
        case 2:   // CT_volume
        case 3:   // CT_volumeIntangible
        case 4:   // CT_volumeGeneric
            if (Property *const container = hooks().createVolumeContainer(*this, newTemplate->getContainerVolumeLimit()))
                addProperty(*container);
            break;
        default:
            break;
        }

        const std::string &portalLayoutFileName = newTemplate->getPortalLayoutFilename();
        if (!portalLayoutFileName.empty())
        {
            if (Property *const portal = hooks().createPortalProperty(*this, portalLayoutFileName.c_str()))
            {
                addProperty(*portal);
                hooks().portalPropertyCreateAppearance(portal);
            }
        }
    }

    // the owner pointers of the callback variables (the callbacks fire from now on)
    m_objectName.setSourceObject(this);        // +0x1c4
    m_nameStringId.setSourceObject(this);      // +0x210
    m_complexity.setSourceObject(this);        // +0x22c
    m_bankBalance.setSourceObject(this);       // +0x278
    m_cashBalance.setSourceObject(this);       // +0x25c

    if (!s_viewer && notification)
        addNotification(*notification);

    if (newTemplate)
    {
        if (newTemplate->getNoBuildRadius() > 0.0f)
        {
            if (const ObjectNotification *const noBuild = hooks().getNoBuildNotification())
                addNotification(*noBuild);
        }
        if (newTemplate->getClearFloraRadius() > 0.0f)
        {
            if (const ObjectNotification *const clearFlora = hooks().getClearFloraNotification())
                addNotification(*clearFlora);
        }
    }
}

ClientObject::~ClientObject()
{
    getWatchedByList().clear();   // null every watcher first

    if (m_auxilliaryObjectVector)
    {
        for (std::vector<Object *>::iterator i = m_auxilliaryObjectVector->begin(); i != m_auxilliaryObjectVector->end(); ++i)
            delete *i;                          // virtual destructor with delete flag 1
        delete m_auxilliaryObjectVector;
        m_auxilliaryObjectVector = 0;
    }

    idObjectMap().erase(m_uniqueId);

    if (m_arrangementDescriptor)
    {
        m_arrangementDescriptor->release();
        m_arrangementDescriptor = 0;
    }

    if (m_containedByChange)
    {
        handleContainerChange();
        delete m_containedByChange;             // destroys both NetworkIds, then operator delete
        m_containedByChange = 0;
    }

    delete m_arrangementChange;
    m_arrangementChange = 0;
    delete m_synchronizedUi;
    m_synchronizedUi = 0;

    if (isInWorld())
        Object::removeFromWorld();              // called directly
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// trivial virtuals

ClientObject *ClientObject::asClientObject() { return this; }
const ClientObject *ClientObject::asClientObject() const { return this; }
CreatureObject *ClientObject::asCreatureObject() { return 0; }
const CreatureObject *ClientObject::asCreatureObject() const { return 0; }
StaticObject *ClientObject::asStaticObject() { return 0; }
const StaticObject *ClientObject::asStaticObject() const { return 0; }
TangibleObject *ClientObject::asTangibleObject() { return 0; }
const TangibleObject *ClientObject::asTangibleObject() const { return 0; }
ShipObject *ClientObject::asShipObject() { return 0; }
const ShipObject *ClientObject::asShipObject() const { return 0; }
bool ClientObject::isInitialized() const { return m_initialized; }
bool ClientObject::isTargettable() const { return false; }
int ClientObject::getVolume() const { return m_volume.get(); }
ClientSynchronizedUi *ClientObject::createSynchronizedUi() { return 0; }
void ClientObject::filterLocalizedName(Unicode::String &) const {}
void ClientObject::setParentCell(CellProperty *cellProperty) { Object::setParentCell(cellProperty); }

// ---------------------------------------------------------------------------------------------------------------------------------------
// alter

float ClientObject::alter(float time)
{
    float alterResult = Object::alter(time);               // called directly
    if (alterResult == AlterResult::cms_kill)
        return AlterResult::cms_kill;

    handleContainerChange();

    // altering the auxilliary objects
    if (m_auxilliaryObjectVector)
    {
        for (std::vector<Object *>::iterator i = m_auxilliaryObjectVector->begin(); i != m_auxilliaryObjectVector->end(); ++i)
        {
            if (*i)
            {
                const float auxAlterResult = (*i)->alter(time);   // vtable slot 4
                AlterResult::incorporateAlterResult(alterResult, auxAlterResult);
            }
        }
    }
    return alterResult;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// baselines / deltas

void ClientObject::applyBaselines(uint8_t packageId, const Archive::ByteStream &package)
{
    Archive::ReadIterator ri = package.begin();
    applyBaselines(packageId, ri);
}

void ClientObject::applyBaselines(uint8_t packageId, Archive::ReadIterator &ri)
{
    switch (packageId)
    {
    case PI_clientServer:
        m_authoritativeClientServerPackage.unpack(ri);
        break;
    case PI_shared:
        m_sharedPackage.unpack(ri);
        break;
    case PI_clientServerNp:
        m_authoritativeClientServerPackage_np.unpack(ri);
        break;
    case PI_sharedNp:
        m_sharedPackage_np.unpack(ri);
        break;
    case PI_ui:
        if (!m_synchronizedUi)
            WarningStrictFatal("Got a ui package for %s with no ui", getNetworkId().getValueString().c_str());   // string
        if (m_synchronizedUi)
            m_synchronizedUi->applyBaselines(ri);
        break;
    case PI_firstParentClientServer:
        m_firstParentAuthClientServerPackage.unpack(ri);
        break;
    case PI_firstParentClientServerNp:
        m_firstParentAuthClientServerPackage_np.unpack(ri);
        break;
    default:
        break;
    }
}

void ClientObject::applyDeltas(uint8_t packageId, const Archive::ByteStream &package)
{
    Archive::ReadIterator ri = package.begin();
    applyDeltas(packageId, ri);
}

void ClientObject::applyDeltas(uint8_t packageId, Archive::ReadIterator &ri)
{
    Archive::AutoDeltaByteStream *stream = 0;
    switch (packageId)
    {
    case PI_clientServer:
        stream = &m_authoritativeClientServerPackage;
        break;
    case PI_shared:
        stream = &m_sharedPackage;
        break;
    case PI_clientServerNp:
        stream = &m_authoritativeClientServerPackage_np;
        break;
    case PI_sharedNp:
        stream = &m_sharedPackage_np;
        break;
    case PI_ui:
        if (!m_synchronizedUi)
            WarningStrictFatal("Got a ui package for %s with no ui", getNetworkId().getValueString().c_str());
        if (m_synchronizedUi)
            m_synchronizedUi->applyDeltas(ri);
        return;
    case PI_firstParentClientServer:
        stream = &m_firstParentAuthClientServerPackage;
        break;
    case PI_firstParentClientServerNp:
        stream = &m_firstParentAuthClientServerPackage_np;
        break;
    default:
        return;
    }
    stream->unpackDeltas(ri);    // vtable +0x18
    stream->clearDeltas();       // vtable +0x1c
}

const Archive::AutoDeltaByteStream *ClientObject::getPackage(uint8_t packageId) const
{
    switch (packageId)
    {
    case PI_clientServer: return &m_authoritativeClientServerPackage;
    case PI_shared: return &m_sharedPackage;
    case PI_clientServerNp: return &m_authoritativeClientServerPackage_np;
    case PI_sharedNp: return &m_sharedPackage_np;
    case PI_firstParentClientServer: return &m_firstParentAuthClientServerPackage;
    case PI_firstParentClientServerNp: return &m_firstParentAuthClientServerPackage_np;
    default: return 0;
    }
}

void ClientObject::beginBaselines() { setBeginBaselines(true); }
void ClientObject::setBeginBaselines(bool beginBaselines) { m_beginBaselines = beginBaselines; }
bool ClientObject::isSettingBaselines() const { return m_beginBaselines; }

// the variable registration helpers: AutoDeltaByteStream::addVariable (vtable slot 4, +0x10)
void ClientObject::addClientServerVariable(Archive::AutoDeltaVariableBase &source) { m_authoritativeClientServerPackage.addVariable(source); }
void ClientObject::addClientServerVariable_np(Archive::AutoDeltaVariableBase &source) { m_authoritativeClientServerPackage_np.addVariable(source); }
void ClientObject::addFirstParentClientServerVariable(Archive::AutoDeltaVariableBase &source) { m_firstParentAuthClientServerPackage.addVariable(source); }
void ClientObject::addFirstParentClientServerVariable_np(Archive::AutoDeltaVariableBase &source) { m_firstParentAuthClientServerPackage_np.addVariable(source); }
void ClientObject::addSharedVariable(Archive::AutoDeltaVariableBase &source) { m_sharedPackage.addVariable(source); }
void ClientObject::addSharedVariable_np(Archive::AutoDeltaVariableBase &source) { m_sharedPackage_np.addVariable(source); }

// the container id becomes known (server side containment)
void ClientObject::updateContainment(const NetworkId &containerId, int slotArrangement)
{
    if (!hooks().getObjectById(containerId))
        hooks().requestUnknownObject(containerId);
    hooks().containedBySetNetworkId(getContainedByProperty(), containerId, false);   // vtable slot 8 (+0x20), ContainedByProperty::setContainedBy
    Property *const slotted = getProperty(s_slottedContainmentPropertyId);
    hooks().slottedContainmentSetCurrentArrangement(slotted, slotArrangement, false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the endBaselines step

void ClientObject::endBaselines()
{
    setBeginBaselines(false);
    m_initialized = true;

    if (Property *const volumeContainment = getProperty(s_volumeContainmentPropertyId))
    {
        const int volume = getVolume() < 1 ? 1 : getVolume();
        if (volume != hooks().volumeContainmentGetVolume(volumeContainment))
        {
            hooks().volumeContainmentSetVolume(volumeContainment, volume);
            if (Object *const containedBy = getContainedByObject(*this))
            {
                if (Property *const volumeContainer = containedBy->getVolumeContainerProperty())
                    hooks().volumeContainerRecalculate(volumeContainer);
            }
        }
    }

    // the player inside a cell is attached to the cell object
    if (hooks().getPlayer() == this)
    {
        Object *const container = getContainedByObject(*this);
        CellProperty *const cellProperty = container ? container->getCellProperty() : 0;   // dynamic_cast<CellObject *> in the original (CellObject adds the CellProperty)
        if (cellProperty && (!getAttachedTo() || getAttachedTo() != container))
        {
            const Vector worldPosition = getTransform_o2w().getPosition_p();
            setParentCell(cellProperty);                                                    // vtable slot 13
            hooks().cellSetPortalTransitionsEnabled(false);
            Vector newPosition = worldPosition;
            if (cellProperty != ObjectExternals::hooks().getWorldCellProperty())
                newPosition = container->getTransform_o2w().rotateTranslate_p2l(worldPosition);   // d . (column vectors of the cell transform)
            setPosition_p(newPosition);                                                     // writes +0x5c/+0x6c/+0x7c, then positionChanged(false, old) (vtable slot 20)
            hooks().cellSetPortalTransitionsEnabled(true);
        }
    }

    hooks().controllerEndBaselines(getController());   // dynamic_cast<ClientController *> then vtable slot 11 (+0x2c)

    if (const ClientDataFile *const clientData = getClientData())
        hooks().clientDataFileApplyEndBaselines(clientData, *this);

    if (isInWorld())
        scheduleForAlter();                                                                  // vtable slot 15 (+0x3c)
}

// new ClientController(this), Object::setController
void ClientObject::createDefaultController()
{
    Controller *const controller = hooks().createClientController(*this);
    setController(controller);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// names

const Unicode::String &ClientObject::getObjectName() const { return m_objectName.get(); }
const StringId &ClientObject::getObjectNameStringId() const { return m_nameStringId.get(); }

// DataResource::getName of the template
const char *ClientObject::getTemplateName() const
{
    const ObjectTemplate *const t = getObjectTemplate();
    return t ? static_cast<const DataResource *>(t)->getName() : static_cast<const char *>(0);
}

// the dirty flag is set before the comparison
void ClientObject::setObjectName(const Unicode::String &newName)
{
    m_localizedNameDirty = true;
    if (newName != m_objectName.get())
        m_objectName.set(newName);   // vtable slot 7 (+0x1c)
}

void ClientObject::setObjectNameStringId(const StringId &id)
{
    if (&id != &m_nameStringId.get() && id != m_nameStringId.get())
        m_nameStringId.set(id);
}

void ClientObject::setLocalizedNameDirty() { m_localizedNameDirty = true; }

void ClientObject::updateLocalizedName() const
{
    if (m_objectName.get().empty())
    {
        const StringId &stringId = m_nameStringId.get();
        if (!stringId.isInvalid())
            LocalizationManager::getManager().getLocalizedStringValue(stringId, m_localizedName, false);
        else
        {
            const char *const name = getTemplateName();
            if (!name)
                m_localizedName = Unicode::narrowToWide("error_name");      // string
            else
                m_localizedName = Unicode::narrowToWide(name);
        }
    }
    else
        m_localizedName = m_objectName.get();
    filterLocalizedName(m_localizedName);   // vtable slot 38 (+0x98)
}

const Unicode::String &ClientObject::getLocalizedName() const
{
    if (m_localizedNameDirty)
    {
        updateLocalizedName();
        m_localizedNameDirty = false;
    }
    return m_localizedName;
}

// the text up to the first blank
const Unicode::String ClientObject::getLocalizedFirstName() const
{
    const Unicode::String &name = getLocalizedName();
    const Unicode::String::size_type blank = name.find(static_cast<Unicode::unicode_char_t>(0x20));
    if (blank != Unicode::String::npos)
        return name.substr(0, blank);
    return name;
}

// the detailed description of the template (cached in a function static StringId)
const StringId &ClientObject::getDescriptionStringId() const
{
    static StringId s_descriptionStringId;
    const SharedObjectTemplate *const t = dynamic_cast<const SharedObjectTemplate *>(getObjectTemplate());
    if (t)
    {
        const TemplateStringId description = t->getDetailedDescription();
        s_descriptionStringId = StringId(description.table, description.index);
    }
    return s_descriptionStringId;
}

bool ClientObject::getLocalizedDescription(Unicode::String &out) const
{
    const StringId &id = getDescriptionStringId();
    if (id.isValid())
        return LocalizationManager::getManager().getLocalizedStringValue(id, out, false) == LocalizationManager::SVC_ok;
    out.clear();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// small accessors

// the ClientObject that contains this one (through the ContainedByProperty; NULL when there is none)
ClientObject *ClientObject::getContainedBy() const
{
    Object *const containedBy = getContainedByObject(*this);
    return containedBy ? containedBy->asClientObject() : 0;     // vtable +0x44 (slot 17)
}

void ClientObject::setVolumeClientSideOnly(int newVolume)
{
    if (newVolume != m_volume.get())
        m_volume.set(newVolume);
    if (Property *const volumeContainment = getProperty(s_volumeContainmentPropertyId))
        hooks().volumeContainmentSetVolume(volumeContainment, newVolume);
}

void ClientObject::setTransferInProgress(bool transferInProgress) { m_transferInProgress = transferInProgress; }
float ClientObject::getComplexity() const { return m_complexity.get(); }
void ClientObject::setComplexity(float complexity)
{
    if (complexity != m_complexity.get())
        m_complexity.set(complexity);
}
void ClientObject::setClientCached() { m_clientCached = true; }
bool ClientObject::isClientCached() const { return m_clientCached; }

// SharedObjectTemplate::getGameObjectType
int ClientObject::getGameObjectType() const
{
    const SharedObjectTemplate *const t = dynamic_cast<const SharedObjectTemplate *>(getObjectTemplate());
    return t ? t->getGameObjectType() : 0;
}

// GameObjectTypes::isTypeOf(getGameObjectType, type) (in sharedGame)
bool ClientObject::isGameObjectTypeOf(int type) const
{
    return GameObjectTypes::isTypeOf(static_cast<unsigned int>(getGameObjectType()), static_cast<unsigned int>(type));
}

// std::vector<Object *>::push_back on the lazily created vector (a NULL object is ignored)
void ClientObject::addAuxilliaryObject(Object *object)
{
    if (!object)
        return;
    if (!m_auxilliaryObjectVector)
        m_auxilliaryObjectVector = new std::vector<Object *>;
    m_auxilliaryObjectVector->push_back(object);
}

Object *ClientObject::getAuxilliaryObject(int index) { return (*m_auxilliaryObjectVector)[static_cast<size_t>(index)]; }
const Object *ClientObject::getAuxilliaryObject(int index) const { return (*m_auxilliaryObjectVector)[static_cast<size_t>(index)]; }

// dynamic_cast<ClientDataFile *>(SharedObjectTemplateClientData *) of the template's client data (+0x350, resolved by SharedObjectTemplate::postLoad
// through a hook that the object template package leaves unbound): the hook decides
const ClientDataFile *ClientObject::getClientData() const
{
    const SharedObjectTemplate *const t = dynamic_cast<const SharedObjectTemplate *>(getObjectTemplate());
    if (!t)
        return 0;
    return hooks().getClientDataFile(*t);
}

// LayerProperty (id 0x78e8a2d2) holds a TerrainGenerator::Layer pointer at +0xc
TerrainLayerBase *ClientObject::getLayer() const
{
    const Property *const property = getProperty(s_layerPropertyId);
    return property ? static_cast<const LayerProperty *>(property)->getLayer() : 0;
}

void ClientObject::setLayer(TerrainLayerBase *layer)
{
    Property *const existing = getProperty(s_layerPropertyId);
    LayerProperty *property = static_cast<LayerProperty *>(existing);
    if (!existing)
        property = new LayerProperty(*this);                                         // operator new(0x10)
    property->setLayer(layer);
    if (!existing)
    {
        addProperty(*property);
        // ClientObjectTerrainModificationNotification::getInstance, Object::addNotification
        if (const ObjectNotification *const notification = hooks().getTerrainModificationNotification())
            addNotification(*notification);
    }
}

void ClientObject::setSynchronizedUi(ClientSynchronizedUi *sync)
{
    if (m_synchronizedUi)
    {
        if (m_synchronizedUi != sync)
        {
            WarningStrictFatal("ClientObject::setSynchronizedUi received sui object without the previous one being cleared");   // string
            delete m_synchronizedUi;
            m_synchronizedUi = 0;
        }
    }
    m_synchronizedUi = sync;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// containment

void ClientObject::containedByModified(const NetworkId &oldValue, const NetworkId &newValue, bool local)
{
    if (oldValue != newValue)
    {
        if (!m_containedByChange)
            m_containedByChange = new ContainedByChange(oldValue, newValue, local);
        else
            m_containedByChange->m_newParent = newValue;                              // +8
        depersistContainedBy(oldValue, newValue, local);
        handleContainerChangeWithWorld();
    }
}

void ClientObject::arrangementModified(int oldValue, int newValue, bool local)
{
    if (oldValue != newValue)
    {
        if (m_arrangementChange)
            m_arrangementChange->m_newArrangement = newValue;                         // +4
        else
            m_arrangementChange = new ArrangementChange(oldValue, newValue, local);
    }
}

void ClientObject::depersistContainedBy(const NetworkId &oldParent, const NetworkId &newParent, bool local)
{
    if (!m_clientCached && local)
        return;

    ClientObject *const oldContainer = dynamic_cast<ClientObject *>(hooks().getObjectById(oldParent));
    if (oldContainer)
    {
        if (Property *const container = oldContainer->getContainerProperty())          // +0x88
            hooks().containerRemoveItem(container, *this);                              // vtable slot 13 (+0x34)
    }

    ClientObject *const newContainer = dynamic_cast<ClientObject *>(hooks().getObjectById(newParent));
    if (!newContainer)
        return;

    if (Property *const slottedContainer = newContainer->getSlottedContainerProperty())
    {
        hooks().slottedContainerAddItem(slottedContainer, *this, -1);
        return;
    }

    Property *const container = newContainer->getContainerProperty();
    if (!container)
        return;

    if (this == hooks().getPlayer() && isInitialized())
    {
        ClientObject *const owner = container->getOwner().asClientObject();              // vtable +0x44
        if (!owner)
            return;
        if (!owner->asCreatureObject())                                                   // vtable +0x60
            return;
    }

    if (isInitialized() && container->getPropertyId() == PropertyIds::cellProperty)
    {
        hooks().cellAddItem(container, *this);
        return;
    }
    hooks().containerAddItem(container, *this);                                           // vtable slot 12 (+0x30)
}

// adds / removes the object from the world according to the world state of its new container
void ClientObject::handleContainerChangeWithWorld()
{
    if (isAuthoritative())
        return;
    if (!isInitialized())
        return;

    const bool inWorld = isInWorld();
    bool shouldBeInWorld = true;
    if (m_containedByChange && m_containedByChange->m_newParent != NetworkId::cms_invalid)
    {
        Object *const newContainer = hooks().getObjectById(m_containedByChange->m_newParent);
        shouldBeInWorld = false;
        if (newContainer)
        {
            Property *const container = newContainer->getContainerProperty();
            if (container && hooks().containerExposesItem(container, *this) && container->getOwner().isInWorld())
                shouldBeInWorld = true;
        }
    }

    if (ObjectExternals::hooks().alterSchedulerIsInstalled())
    {
        if (!inWorld)
        {
            if (shouldBeInWorld)
                addToWorld();                                                              // vtable slot 2
        }
        else if (!shouldBeInWorld)
        {
            removeFromWorld();                                                             // vtable slot 3
        }
    }
}

void ClientObject::handleContainerChange()
{
    if (!m_containedByChange && !m_arrangementChange)
        return;

    Property *const slottedContainment = getProperty(s_slottedContainmentPropertyId);
    if (!slottedContainment)
        WarningStrictFatal("Could not find slotted arrangement property.");                 // string

    ClientObject *const newContainer = dynamic_cast<ClientObject *>(getContainedByObject(*this));   // dynamic_cast

    if (m_arrangementChange && (m_clientCached || !m_arrangementChange->m_isLocal) && newContainer)
    {
        if (Property *const slottedContainer = newContainer->getSlottedContainerProperty())
            hooks().slottedContainerChangeArrangement(slottedContainer, *this, m_arrangementChange->m_oldArrangement, m_arrangementChange->m_newArrangement);
    }

    if (!m_containedByChange)
    {
        if (newContainer)
            newContainer->removedFromContainer(*this);                                      // vtable slot 36 (+0x90)
    }
    else if (!m_transferInProgress || m_containedByChange->m_oldParent != NetworkId::cms_invalid)
    {
        ClientObject *const oldContainer = dynamic_cast<ClientObject *>(hooks().getObjectById(m_containedByChange->m_oldParent));
        if (oldContainer)
            oldContainer->removedFromContainer(*this);
    }

    if (newContainer && slottedContainment)
        newContainer->addedToContainer(*this, hooks().slottedContainmentGetCurrentArrangement(slottedContainment));   // vtable slot 35 (+0x8c)

    delete m_containedByChange;
    m_containedByChange = 0;
    delete m_arrangementChange;
    m_arrangementChange = 0;
}

// the volume container recalculates, then the AddedToContainer message is sent
void ClientObject::addedToContainer(ClientObject &containedObject, int)
{
    if (Property *const volumeContainer = getVolumeContainerProperty())
        hooks().volumeContainerRecalculate(volumeContainer);
    const Messages::ContainerMsg message(this, &containedObject);
    addedToContainerTransceiver().emitMessage(message);
}

void ClientObject::removedFromContainer(ClientObject &containedObject)
{
    if (Property *const volumeContainer = getVolumeContainerProperty())
        hooks().volumeContainerRecalculate(volumeContainer);
    const Messages::ContainerMsg message(this, &containedObject);
    removedFromContainerTransceiver().emitMessage(message);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// AutoDeltaVariable callbacks

void ClientObject::Callbacks::NameChange::modified(ClientObject &target, const Unicode::String &, const Unicode::String &, bool) const
{
    target.m_localizedNameDirty = true;                  // param_1[0x184] = 1
    nameChangedTransceiver().emitMessage(target);
}

void ClientObject::Callbacks::StringIdChange::modified(ClientObject &target, const StringId &, const StringId &, bool) const
{
    target.m_localizedNameDirty = true;
    nameChangedTransceiver().emitMessage(target);
}

void ClientObject::Callbacks::ComplexityChange::modified(ClientObject &target, const float &, const float &, bool) const
{
    complexityTransceiver().emitMessage(target);
}

void ClientObject::Callbacks::BankBalance::modified(ClientObject &target, const int &, const int &, bool) const
{
    bankTransceiver().emitMessage(target);
}

void ClientObject::Callbacks::CashBalance::modified(ClientObject &target, const int &, const int &, bool) const
{
    cashTransceiver().emitMessage(target);
}
