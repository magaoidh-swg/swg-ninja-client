// see ClientDataFile.h
// ClientDataFile.cpp -- ClientDataFile (construction, loading, preloading, event bindings, thrusters, breakpoints).  The apply half
// (apply, damage, on/off, glows, lights) is ClientDataFileApply.cpp, the nested blocks are ClientDataFileBlocks.cpp.
//
// Floating point follows the x87 operation order of the original; every intermediate that stays on the x87 stack is modelled in
// double (the PC_53 convention).
#include "ClientDataFile.h"

#include "AppearanceTemplate.h"
#include "ClientDataFileExternals.h"
#include "ClientDataFileMath.h"
#include "ClientDataTemplateList.h"
#include "ClientWeaponObjectTemplate.h"
#include "Appearance.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "HardpointObject.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "Random.h"
#include "RenderWorld.h"
#include "StlportSort.h"
#include "Tag.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

namespace
{
    const Tag TAG_CLDF = TAG(C,L,D,F);
    const Tag TAG_0000 = TAG(0,0,0,0);
    const Tag TAG_INFO = TAG(I,N,F,O);
    const Tag TAG_APPR = TAG(A,P,P,R);
    const Tag TAG_ASND = TAG(A,S,N,D);
    const Tag TAG_BANR = TAG(B,A,N,R);
    const Tag TAG_BRKP = TAG(B,R,K,P);
    const Tag TAG_CEFT = TAG(C,E,F,T);
    const Tag TAG_CHLD = TAG(C,H,L,D);
    const Tag TAG_CHL2 = TAG(C,H,L,2);
    const Tag TAG_CNCF = TAG(C,N,C,F);
    const Tag TAG_CONT = TAG(C,O,N,T);
    const Tag TAG_CSND = TAG(C,S,N,D);
    const Tag TAG_CSSI = TAG(C,S,S,I);
    const Tag TAG_DAMA = TAG(D,A,M,A);
    const Tag TAG_DSEF = TAG(D,S,E,F);
    const Tag TAG_DSTR = TAG(D,S,T,R);
    const Tag TAG_ENGS = TAG(E,N,G,S);
    const Tag TAG_EVNT = TAG(E,V,N,T);
    const Tag TAG_FLAG = TAG(F,L,A,G);
    const Tag TAG_GLOW = TAG(G,L,O,W);
    const Tag TAG_HARD = TAG(H,A,R,D);
    const Tag TAG_HLOB = TAG(H,L,O,B);
    const Tag TAG_HOBJ = TAG(H,O,B,J);
    const Tag TAG_IHOB = TAG(I,H,O,B);
    const Tag TAG_INTS = TAG(I,N,T,S);
    const Tag TAG_LOBJ = TAG(L,O,B,J);
    const Tag TAG_ONOF = TAG(O,N,O,F);
    const Tag TAG_PSOR = TAG(P,S,O,R);
    const Tag TAG_SUNT = TAG(S,U,N,T);
    const Tag TAG_TURR = TAG(T,U,R,R);
    const Tag TAG_VGEF = TAG(V,G,E,F);
    const Tag TAG_VTHR = TAG(V,T,H,R);
    const Tag TAG_WEAR = TAG(W,E,A,R);
    const Tag TAG_WING = TAG(W,I,N,G);
    const Tag TAG_DATA = TAG(D,A,T,A);

    MemoryBlockManager *s_memoryBlockManager = nullptr;
    const float kRandomScale = 4.656613e-10f;

    Vector readVector(Iff &iff)
    {
        const float x = iff.read_float();
        const float y = iff.read_float();
        const float z = iff.read_float();
        return Vector(x, y, z);
    }

    void requireChunk(Iff &iff, Tag tag, const char *where)
    {
        if (!iff.enterChunk(tag))
            Fatal("ClientDataFile: %s: expected chunk %s", where, tagToString(tag).c_str());
    }

    // the unknown block of the CLDF 0000 form: a form is entered and left again, a chunk likewise
    void skipCurrentBlock(Iff &iff)
    {
        if (iff.isCurrentForm())
        {
            iff.enterForm();
            iff.exitForm();
        }
        else
        {
            iff.enterChunk();
            iff.exitChunk();
        }
    }

    // DamageLevel::DamageSorter: *a < *b on the first float
    bool damageSorter(ClientDataFile::DamageLevel *const &a, ClientDataFile::DamageLevel *const &b)
    {
        return a->m_minimumDamageLevel < b->m_minimumDamageLevel;
    }

    // "cms_footstep": a ConstCharCrcLowerString over the literal, as in the original.  A CrcLowerString keeps its copy of the text in MemoryBlockManager storage;
    // created on the first footstep event, its atexit destructor would free that storage after
    // the exit chain had removed the memory block managers (an access violation at exit).  The static
    // string form owns no storage.
    const CrcLowerString &footstep()
    {
        static const ConstCharCrcLowerString s_footstep("footstep");
        return s_footstep;
    }

    // vector<std::string> lower_bound (the STLport / SGI algorithm, valid on unsorted data): the processBreakpoints stringVector is NOT sorted
    std::vector<std::string>::const_iterator lowerBound(const std::vector<std::string> &v, const std::string &value)
    {
        std::vector<std::string>::const_iterator first = v.begin();
        ptrdiff_t len = static_cast<ptrdiff_t>(v.size());
        while (len > 0)
        {
            const ptrdiff_t half = len >> 1;
            std::vector<std::string>::const_iterator middle = first + half;
            if (*middle < value)
            {
                first = middle + 1;
                len = len - half - 1;
            }
            else
                len = half;
        }
        return first;
    }
    bool binarySearch(const std::vector<std::string> &v, const std::string &value)
    {
        const std::vector<std::string>::const_iterator i = lowerBound(v, value);
        return i != v.end() && !(value < *i);
    }

    // the rotate_l2p copy processBreakpoints calls: the products stay on the x87 stack and every row is stored to a float; row 0 is summed
    // (m02*z + m01*y) + x*m00, rows 1 and 2 are summed (m.2*z + m.0*x) + m.1*y.  Transform::rotate_l2p sums every row
    // (z + y) + x, which rounds differently for rows 1 and 2.
    Vector rotateLocalToParent4361f0(const Transform &transform, const Vector &v)
    {
        const Transform::matrix_t &m = transform.getMatrix();
        const float x = static_cast<float>((static_cast<double>(m[0][2]) * v.z + static_cast<double>(m[0][1]) * v.y) + static_cast<double>(v.x) * m[0][0]);
        const float y = static_cast<float>((static_cast<double>(m[1][2]) * v.z + static_cast<double>(m[1][0]) * v.x) + static_cast<double>(m[1][1]) * v.y);
        const float z = static_cast<float>((static_cast<double>(m[2][2]) * v.z + static_cast<double>(m[2][0]) * v.x) + static_cast<double>(m[2][1]) * v.y);
        return Vector(x, y, z);
    }
}

// ======================================================================
// memory block manager

void *ClientDataFile::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void ClientDataFile::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

// The memory block manager is shared; its element size is sizeof(ClientDataFile) (0x84 in the original).
void ClientDataFile::install()
{
    s_memoryBlockManager = new MemoryBlockManager("ClientDataFile memoryBlockManager", true, static_cast<int>(sizeof(ClientDataFile)), 0, 0, 0);
    ClientDataTemplateList::assignBinding(TAG_CLDF, &ClientDataFile::create);
    ExitChain::add(&ClientDataFile::remove, "ClientDataFile::remove", 0, false);
}

void ClientDataFile::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

ClientDataFile *ClientDataFile::create(const std::string &filename)
{
    return new ClientDataFile(filename.c_str());
}

// ======================================================================
// construction

ClientDataFile::ClientDataFile(const char *filename)
: SharedObjectTemplateClientData(filename),
  m_hasAmbientSoundFileName(false),
  m_destructionEffect(nullptr),
  m_hasInterpolatedSoundVector(false)
{
}

ClientDataFile::~ClientDataFile()
{
    for (std::map<CrcLowerString, const ClientEffectTemplate *>::iterator i = m_cachedClientEffectTemplateMap.begin(); i != m_cachedClientEffectTemplateMap.end(); ++i)
        if (i->second)
            ClientDataFileExternals::hooks().releaseClientEffectTemplate(i->second);
    m_cachedClientEffectTemplateMap.clear();

    for (std::map<CrcLowerString, const SoundTemplate *>::iterator i = m_cachedSoundTemplateMap.begin(); i != m_cachedSoundTemplateMap.end(); ++i)
        if (i->second)
            ClientDataFileExternals::hooks().releaseSoundTemplate(i->second);
    m_cachedSoundTemplateMap.clear();

    m_destructionSequence.reset();
    m_interpolatedSound.reset();
    if (m_destructionEffect)
    {
        ClientDataFileExternals::hooks().releaseClientEffectTemplate(m_destructionEffect);
        m_destructionEffect = nullptr;
    }

    for (size_t i = 0; i < m_glowDataVector.size(); ++i) delete m_glowDataVector[i];
    for (size_t i = 0; i < m_contrailDataVector.size(); ++i) delete m_contrailDataVector[i];
    for (size_t i = 0; i < m_vehicleGroundEffectDataList.size(); ++i) delete m_vehicleGroundEffectDataList[i];
    for (size_t i = 0; i < m_vehicleThrusterDataList.size(); ++i) delete m_vehicleThrusterDataList[i];
    for (size_t i = 0; i < m_customizationIntList.size(); ++i) delete m_customizationIntList[i];
    for (size_t i = 0; i < m_bannerList.size(); ++i) delete m_bannerList[i];
    for (size_t i = 0; i < m_flagList.size(); ++i) delete m_flagList[i];
    for (size_t i = 0; i < m_wearableList.size(); ++i) delete m_wearableList[i];
    for (size_t i = 0; i < m_onOffObjectList.size(); ++i) delete m_onOffObjectList[i];
    for (size_t i = 0; i < m_damageLevelList.size(); ++i) delete m_damageLevelList[i];
    for (size_t i = 0; i < m_hardpointLightObjectList.size(); ++i) delete m_hardpointLightObjectList[i];
    for (size_t i = 0; i < m_transformLightObjectList.size(); ++i) delete m_transformLightObjectList[i];
    for (size_t i = 0; i < m_initialHardpointChildObjectList.size(); ++i) delete m_initialHardpointChildObjectList[i];
    for (size_t i = 0; i < m_hardpointChildObjectList.size(); ++i) delete m_hardpointChildObjectList[i];
    for (size_t i = 0; i < m_transformChildObjectList.size(); ++i) delete m_transformChildObjectList[i];
}

// DataResource slot 5: ClientDataTemplateList::release (0x56a..)
void ClientDataFile::release() const
{
    ClientDataTemplateList::release(*this);
}

void ClientDataFile::loadFromIff(Iff &iff)
{
    load(iff);
}

bool ClientDataFile::hasWearables() const
{
    return !m_wearableList.empty();
}

void ClientDataFile::load(Iff &iff)
{
    if (iff.enterForm(TAG_CLDF))
    {
        if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000)
            load_0000(iff);
        iff.exitForm();
    }

    // sort the damage levels by their minimum level (STLport introsort: the order of equal levels is part of the behaviour)
    if (!m_damageLevelList.empty())
        StlportSort::sort(m_damageLevelList.data(), m_damageLevelList.data() + m_damageLevelList.size(), &damageSorter);
}

void ClientDataFile::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);

    while (iff.getNumberOfBlocksLeft())
    {
        const Tag current = iff.getCurrentName();
        const bool isForm = iff.isCurrentForm();

        if (current == TAG_DAMA && isForm)
        {
            iff.enterForm(TAG_DAMA);
            DamageLevel *const damageLevel = new DamageLevel;

            requireChunk(iff, TAG_INFO, "DAMA");
            damageLevel->m_minimumDamageLevel = iff.read_float();
            damageLevel->m_maximumDamageLevel = iff.read_float();
            damageLevel->m_clientEffectTemplateName = iff.read_string();
            if (!damageLevel->m_clientEffectTemplateName.empty())
                damageLevel->m_clientEffectTemplate = ClientDataFileExternals::hooks().fetchClientEffectTemplate(damageLevel->m_clientEffectTemplateName.c_str());
            iff.exitChunk();

            requireChunk(iff, TAG_APPR, "DAMA");
            damageLevel->m_appearanceTemplateName = iff.read_string();
            if (!damageLevel->m_appearanceTemplateName.empty())
                damageLevel->m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(damageLevel->m_appearanceTemplateName.c_str());
            iff.exitChunk();

            if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_PSOR && iff.enterChunk(TAG_PSOR))
            {
                damageLevel->m_useHardpoint = false;
                damageLevel->m_position = readVector(iff);
                damageLevel->m_orientation.x = ClientDataFileMath::degreesToRadians(iff.read_float());
                damageLevel->m_orientation.y = ClientDataFileMath::degreesToRadians(iff.read_float());
                damageLevel->m_orientation.z = ClientDataFileMath::degreesToRadians(iff.read_float());
                iff.exitChunk();
            }
            else if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_HARD && iff.enterChunk(TAG_HARD))
            {
                damageLevel->m_useHardpoint = true;
                damageLevel->m_hardpointName = iff.read_string();
                iff.exitChunk();
            }

            requireChunk(iff, TAG_ASND, "DAMA");
            damageLevel->m_ambientSoundTemplateName = iff.read_string();
            iff.exitChunk();

            m_damageLevelList.push_back(damageLevel);
            iff.exitForm();
        }
        else if (current == TAG_ASND && !isForm)
        {
            if (!m_hasAmbientSoundFileName)
            {
                iff.enterChunk(TAG_ASND);
                m_ambientSoundFileName = iff.read_string();
                m_hasAmbientSoundFileName = true;
                iff.exitChunk();
            }
            else
                skipCurrentBlock(iff);                                  // only the first ambient sound counts
        }
        else if ((current == TAG_CEFT || current == TAG_CSND || current == TAG_EVNT) && !isForm)
        {
            iff.enterChunk(current);
            const std::string eventName = iff.read_string();
            const std::string effectName = iff.read_string();
            const CrcLowerString event(eventName.c_str());
            const CrcLowerString effect(effectName.c_str());
            m_eventToEffectMap[event] = effect;                         // later definitions win
            iff.exitChunk();
        }
        else if (current == TAG_CHLD && !isForm)
        {
            iff.enterChunk(TAG_CHLD);
            TransformChildObject *const child = new TransformChildObject;
            child->m_appearanceTemplateName = iff.read_string();
            if (!child->m_appearanceTemplateName.empty())
                child->m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(child->m_appearanceTemplateName.c_str());
            child->m_position = readVector(iff);
            child->m_orientation.x = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_orientation.y = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_orientation.z = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_rotationsPerSecond = readVector(iff);
            child->m_seesawsPerSecond = readVector(iff);
            child->m_seesawMagnitude = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_springOffset = readVector(iff);
            child->m_springsPerSecond = iff.read_float();
            m_transformChildObjectList.push_back(child);
            iff.exitChunk();
        }
        else if (current == TAG_CHL2 && !isForm)
        {
            iff.enterChunk(TAG_CHL2);
            TransformChildObject *const child = new TransformChildObject;
            child->m_objectTemplateName = iff.read_string();
            if (!child->m_objectTemplateName.empty())
                child->m_objectTemplate = ClientDataFileExternals::hooks().fetchObjectTemplate(child->m_objectTemplateName.c_str());
            child->m_position = readVector(iff);
            child->m_orientation.x = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_orientation.y = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_orientation.z = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_rotationsPerSecond = readVector(iff);
            child->m_seesawsPerSecond = readVector(iff);
            child->m_seesawMagnitude = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_springOffset = readVector(iff);
            child->m_springsPerSecond = iff.read_float();
            if (child->m_objectTemplate)
                m_transformChildObjectList.push_back(child);
            else
                delete child;                                           // an object template that cannot be found drops the child
            iff.exitChunk();
        }
        else if (current == TAG_CNCF && !isForm)
        {
            iff.enterChunk(TAG_CNCF);
            std::pair<Vector, float> entry;
            entry.first = readVector(iff);
            entry.second = iff.read_float();
            m_clearFloraEntryList.push_back(entry);
            iff.exitChunk();
        }
        else if (current == TAG_HLOB && !isForm)
        {
            iff.enterChunk(TAG_HLOB);
            HardpointLightObject *const light = new HardpointLightObject;
            light->read(iff);
            light->m_hardpointName = iff.read_string();
            m_hardpointLightObjectList.push_back(light);
            iff.exitChunk();
        }
        else if (current == TAG_HOBJ && !isForm)
        {
            iff.enterChunk(TAG_HOBJ);
            HardpointChildObject *const child = new HardpointChildObject;
            child->load(iff);
            m_hardpointChildObjectList.push_back(child);
            iff.exitChunk();
        }
        else if (current == TAG_IHOB && !isForm)
        {
            iff.enterChunk(TAG_IHOB);
            InitialHardpointChildObject *const child = new InitialHardpointChildObject;
            child->load(iff);
            m_initialHardpointChildObjectList.push_back(child);
            iff.exitChunk();
        }
        else if (current == TAG_LOBJ && !isForm)
        {
            iff.enterChunk(TAG_LOBJ);
            TransformLightObject *const light = new TransformLightObject;
            light->read(iff);
            light->m_position = readVector(iff);
            m_transformLightObjectList.push_back(light);
            iff.exitChunk();
        }
        else if (current == TAG_ONOF && isForm)
        {
            iff.enterForm(TAG_ONOF);
            OnOffObject *const onOffObject = new OnOffObject;

            requireChunk(iff, TAG_INFO, "ONOF");
            onOffObject->m_on = iff.read_int32() != 0;
            iff.exitChunk();

            requireChunk(iff, TAG_APPR, "ONOF");
            onOffObject->m_appearanceTemplateName = iff.read_string();
            if (!onOffObject->m_appearanceTemplateName.empty())
                onOffObject->m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(onOffObject->m_appearanceTemplateName.c_str());
            iff.exitChunk();

            if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_PSOR && iff.enterChunk(TAG_PSOR))
            {
                onOffObject->m_useHardpoint = false;
                onOffObject->m_position = readVector(iff);
                onOffObject->m_orientation.x = ClientDataFileMath::degreesToRadians(iff.read_float());
                onOffObject->m_orientation.y = ClientDataFileMath::degreesToRadians(iff.read_float());
                onOffObject->m_orientation.z = ClientDataFileMath::degreesToRadians(iff.read_float());
                iff.exitChunk();
            }
            else if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_HARD && iff.enterChunk(TAG_HARD))
            {
                onOffObject->m_useHardpoint = true;
                onOffObject->m_hardpointName = iff.read_string();
                iff.exitChunk();
            }

            m_onOffObjectList.push_back(onOffObject);
            iff.exitForm();
        }
        else if (current == TAG_SUNT && !isForm)
        {
            if (!m_sunTrackingObjectData)
            {
                m_sunTrackingObjectData.reset(new SunTrackingObjectData);
                SunTrackingObjectData &data = *m_sunTrackingObjectData;
                iff.enterChunk(TAG_SUNT);
                data.m_sunTrackingAppearanceTemplateName = iff.read_string();
                data.m_sunTrackingAppearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(data.m_sunTrackingAppearanceTemplateName.c_str());
                data.m_sunTrackingHardpointName.set(iff.read_string().c_str(), true);
                data.m_sunTrackingYawMaximumRadiansPerSecond = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_barrelAppearanceTemplateName = iff.read_string();
                data.m_barrelAppearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(data.m_barrelAppearanceTemplateName.c_str());
                data.m_barrelHardpointName.set(iff.read_string().c_str(), true);
                data.m_barrelPitchMinimumRadians = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_barrelPitchMaximumRadians = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_barrelPitchMaximumRadiansPerSecond = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_valid = true;
                iff.exitChunk();
            }
            else
                skipCurrentBlock(iff);                                  // (the retail code enters a form here -- a bug that never triggers on valid data)
        }
        else if (current == TAG_TURR && !isForm)
        {
            if (!m_turretObjectData)
            {
                m_turretObjectData.reset(new TurretObjectData);
                TurretObjectData &data = *m_turretObjectData;
                iff.enterChunk(TAG_TURR);
                data.m_turretAppearanceTemplateName = iff.read_string();
                data.m_turretAppearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(data.m_turretAppearanceTemplateName.c_str());
                data.m_turretHardpointName.set(iff.read_string().c_str(), true);
                data.m_turretYawMaximumRadiansPerSecond = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_barrelAppearanceTemplateName = iff.read_string();
                data.m_barrelAppearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(data.m_barrelAppearanceTemplateName.c_str());
                data.m_barrelHardpointName.set(iff.read_string().c_str(), true);
                data.m_barrelPitchMinimumRadians = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_barrelPitchMaximumRadians = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_barrelPitchMaximumRadiansPerSecond = ClientDataFileMath::degreesToRadians(iff.read_float());
                data.m_weaponObjectTemplateName = iff.read_string();
                const ObjectTemplate *const objectTemplate = ClientDataFileExternals::hooks().fetchObjectTemplate(data.m_weaponObjectTemplateName.c_str());
                data.m_weaponObjectTemplate = dynamic_cast<const ClientWeaponObjectTemplate *>(objectTemplate);
                data.m_muzzleHardpointName.set(iff.read_string().c_str(), true);
                data.m_speed = iff.read_float();
                data.m_expirationTime = iff.read_float();
                if (objectTemplate && !data.m_weaponObjectTemplate)
                    ClientDataFileExternals::hooks().releaseObjectTemplate(objectTemplate);      // not a weapon template: give the reference back
                data.m_valid = true;
                iff.exitChunk();
            }
            else
                skipCurrentBlock(iff);
        }
        else if (current == TAG_WEAR && isForm)
        {
            Wearable *const wearable = Wearable::load_0000(iff);
            if (wearable)
                m_wearableList.push_back(wearable);
        }
        else if (current == TAG_FLAG && isForm)
        {
            Flag *const flag = Flag::load_0000(iff);
            if (flag)
                m_flagList.push_back(flag);
        }
        else if (current == TAG_BANR && isForm)
        {
            Banner *const banner = Banner::load_0000(iff);
            if (banner)
                m_bannerList.push_back(banner);
        }
        else if (current == TAG_CSSI && !isForm)
        {
            iff.enterChunk(TAG_CSSI);
            std::string variableName = iff.read_string();
            if (variableName.size() > 255)
                variableName.resize(255);                               // read_string(char[256], ..): at most 255 characters
            const int value = iff.read_int32();
            iff.exitChunk();
            m_customizationIntList.push_back(new CustomizationInt(variableName.c_str(), value));
        }
        else if (current == TAG_VTHR && isForm)
        {
            VehicleThrusterData *const vtd = new VehicleThrusterData;
            iff.enterForm(TAG_VTHR);
            vtd->load(iff);
            iff.exitForm();
            m_vehicleThrusterDataList.push_back(vtd);
        }
        else if (current == TAG_VGEF && isForm)
        {
            VehicleGroundEffectData *const vged = new VehicleGroundEffectData;
            iff.enterForm(TAG_VGEF);
            vged->load(iff);
            iff.exitForm();
            m_vehicleGroundEffectDataList.push_back(vged);
        }
        else if (current == TAG_CONT && isForm)
        {
            ContrailData *const contrailData = new ContrailData;
            iff.enterForm(TAG_CONT);
            contrailData->load(iff);
            iff.exitForm();
            m_contrailDataVector.push_back(contrailData);
        }
        else if (current == TAG_WING && isForm)
        {
            iff.enterForm(TAG_WING);
            TransformChildObject *const child = new TransformChildObject;

            requireChunk(iff, TAG_DATA, "WING");
            child->m_objectTemplateName = iff.read_string();
            if (!child->m_objectTemplateName.empty())
                child->m_objectTemplate = ClientDataFileExternals::hooks().fetchObjectTemplate(child->m_objectTemplateName.c_str());
            child->m_rotation = ClientDataFileMath::degreesToRadians(iff.read_float());
            child->m_rotationTime = iff.read_float();
            child->m_soundTemplateName = iff.read_string();
            if (!child->m_soundTemplateName.empty())
                child->m_soundTemplate = ClientDataFileExternals::hooks().fetchSoundTemplate(child->m_soundTemplateName.c_str());
            iff.exitChunk();

            if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_PSOR && iff.enterChunk(TAG_PSOR))
            {
                child->m_useHardpoint = false;
                child->m_position = readVector(iff);
                child->m_orientation.x = ClientDataFileMath::degreesToRadians(iff.read_float());
                child->m_orientation.y = ClientDataFileMath::degreesToRadians(iff.read_float());
                child->m_orientation.z = ClientDataFileMath::degreesToRadians(iff.read_float());
                iff.exitChunk();
            }
            else if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_HARD && iff.enterChunk(TAG_HARD))
            {
                child->m_useHardpoint = true;
                child->m_hardpointName = iff.read_string();
                iff.exitChunk();
            }

            m_transformChildObjectList.push_back(child);
            iff.exitForm();
        }
        else if (current == TAG_GLOW && isForm)
        {
            GlowData *const glowData = new GlowData;
            iff.enterForm(TAG_GLOW);
            glowData->load(iff);
            iff.exitForm();
            m_glowDataVector.push_back(glowData);
        }
        else if (current == TAG_INTS && isForm)
        {
            if (!m_interpolatedSound)
            {
                m_interpolatedSound.reset(new InterpolatedSound);
                iff.enterForm(TAG_INTS);
                m_interpolatedSound->load(iff);
                iff.exitForm();
            }
            else
                skipCurrentBlock(iff);
        }
        else if (current == TAG_ENGS && isForm)
        {
            m_hasInterpolatedSoundVector = true;
            iff.enterForm(TAG_ENGS);
            while (iff.enterForm(TAG_INTS))
            {
                InterpolatedSound interpolatedSound;
                interpolatedSound.load(iff);
                m_interpolatedSoundVector.push_back(interpolatedSound);
                iff.exitForm();
            }
            iff.exitForm();
        }
        else if (current == TAG_BRKP && isForm)
        {
            Breakpoint breakpoint;
            iff.enterForm(TAG_BRKP);
            breakpoint.load(iff);
            iff.exitForm();
            m_breakpointVector.push_back(breakpoint);
        }
        else if (current == TAG_DSTR && isForm)
        {
            if (!m_destructionEffect)
            {
                iff.enterForm(TAG_DSTR);
                requireChunk(iff, TAG_INFO, "DSTR");
                const std::string effectName = iff.read_string();
                if (!effectName.empty())
                {
                    m_destructionEffect = ClientDataFileExternals::hooks().fetchClientEffectTemplate(effectName.c_str());
                    if (!m_destructionEffect)
                        Warning("ClientDataFile [%s] failed to load destruction client effect [%s]", getName(), effectName.c_str());     // the retail text has a "%" without "s" in the first conversion
                }
                iff.exitChunk();
                iff.exitForm();
            }
            else
                skipCurrentBlock(iff);
        }
        else if (current == TAG_DSEF && isForm)
        {
            if (!m_destructionSequence)
            {
                iff.enterForm(TAG_DSEF);
                m_destructionSequence.reset(new DestructionSequence);
                m_destructionSequence->load(iff);
                m_destructionSequence->preload();
                iff.exitForm();
            }
            else
                skipCurrentBlock(iff);
        }
        else
            skipCurrentBlock(iff);                                      // including VLEF, which this build does not know
    }

    iff.exitForm();
}

// ======================================================================
// preloading

void ClientDataFile::preloadAssets() const
{
    for (size_t i = 0; i < m_transformChildObjectList.size(); ++i)
    {
        const TransformChildObject *const child = m_transformChildObjectList[i];
        if (child->m_objectTemplate)
            child->m_objectTemplate->preloadAssets();
        if (child->m_appearanceTemplate)
            child->m_appearanceTemplate->preloadAssets();
    }
    for (size_t i = 0; i < m_hardpointChildObjectList.size(); ++i)
        if (m_hardpointChildObjectList[i]->m_appearanceTemplate)
            m_hardpointChildObjectList[i]->m_appearanceTemplate->preloadAssets();
    for (size_t i = 0; i < m_initialHardpointChildObjectList.size(); ++i)
        if (m_initialHardpointChildObjectList[i]->m_appearanceTemplate)
            m_initialHardpointChildObjectList[i]->m_appearanceTemplate->preloadAssets();

    if (m_sunTrackingObjectData && m_sunTrackingObjectData->m_valid)
    {
        m_sunTrackingObjectData->m_sunTrackingAppearanceTemplate->preloadAssets();
        m_sunTrackingObjectData->m_barrelAppearanceTemplate->preloadAssets();
    }
    if (m_turretObjectData && m_turretObjectData->m_valid)
    {
        m_turretObjectData->m_turretAppearanceTemplate->preloadAssets();
        m_turretObjectData->m_barrelAppearanceTemplate->preloadAssets();
        m_turretObjectData->m_weaponObjectTemplate->preloadAssets();
    }

    for (size_t i = 0; i < m_damageLevelList.size(); ++i)
        if (m_damageLevelList[i]->m_appearanceTemplate)
            m_damageLevelList[i]->m_appearanceTemplate->preloadAssets();
    for (size_t i = 0; i < m_onOffObjectList.size(); ++i)
        if (m_onOffObjectList[i]->m_appearanceTemplate)
            m_onOffObjectList[i]->m_appearanceTemplate->preloadAssets();

    if (m_hasAmbientSoundFileName && !m_ambientSoundFileName.empty())
        cacheSoundTemplate(m_ambientSoundFileName.c_str());
    for (size_t i = 0; i < m_damageLevelList.size(); ++i)
        if (!m_damageLevelList[i]->m_ambientSoundTemplateName.empty())
            cacheSoundTemplate(m_damageLevelList[i]->m_ambientSoundTemplateName.c_str());
    for (size_t i = 0; i < m_onOffObjectList.size(); ++i)
        if (!m_onOffObjectList[i]->m_ambientSoundTemplateName.empty())
            cacheSoundTemplate(m_onOffObjectList[i]->m_ambientSoundTemplateName.c_str());

    for (std::map<CrcLowerString, CrcLowerString>::const_iterator i = m_eventToEffectMap.begin(); i != m_eventToEffectMap.end(); ++i)
    {
        const char *const string = i->second.getString();
        if (string)
        {
            switch (string[0])
            {
            case 'c':
                cacheClientEffectTemplate(string);
                break;
            case 's':
            case 'v':
                cacheSoundTemplate(string);
                break;
            default:
                break;
            }
        }
    }

    if (m_interpolatedSound && !m_interpolatedSound->m_soundTemplateName.empty())
        cacheSoundTemplate(m_interpolatedSound->m_soundTemplateName.c_str());

    for (size_t i = 0; i < m_wearableList.size(); ++i)
        if (m_wearableList[i])
            m_wearableList[i]->preloadAssets();
    for (size_t i = 0; i < m_flagList.size(); ++i)
        m_flagList[i]->preloadAssets();
    for (size_t i = 0; i < m_bannerList.size(); ++i)
        m_bannerList[i]->preloadAssets();

    for (size_t i = 0; i < m_vehicleThrusterDataList.size(); ++i)
    {
        const VehicleThrusterData *const vtd = m_vehicleThrusterDataList[i];
        if (vtd)
        {
            cacheSoundTemplate(vtd->m_soundData.m_idle.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_accel.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_decel.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_run.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_damageIdle.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_damageAccel.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_damageDecel.c_str());
            cacheSoundTemplate(vtd->m_soundData.m_damageRun.c_str());
        }
    }
}

void ClientDataFile::cacheClientEffectTemplate(const char *fileName) const
{
    const CrcLowerString key(fileName);                                 // TemporaryCrcString(fileName, true)
    if (m_cachedClientEffectTemplateMap.find(key) != m_cachedClientEffectTemplateMap.end())
        return;
    // a name whose template does not exist is cached with a NULL template (the binary keeps a new PersistentCrcString as the key)
    const ClientEffectTemplate *const clientEffectTemplate = ClientDataFileExternals::hooks().fetchClientEffectTemplate(fileName);
    m_cachedClientEffectTemplateMap.insert(std::make_pair(key, clientEffectTemplate));
}

void ClientDataFile::cacheSoundTemplate(const char *fileName) const
{
    const CrcLowerString key(fileName);
    if (m_cachedSoundTemplateMap.find(key) != m_cachedSoundTemplateMap.end())
        return;
    const SoundTemplate *const soundTemplate = ClientDataFileExternals::hooks().fetchSoundTemplate(fileName);
    m_cachedSoundTemplateMap.insert(std::make_pair(key, soundTemplate));
}

// ======================================================================
// queries

const CrcLowerString &ClientDataFile::getEffectForEvent(const CrcLowerString &event) const
{
    if (!m_eventToEffectMap.empty())
    {
        std::map<CrcLowerString, CrcLowerString>::const_iterator i = m_eventToEffectMap.find(event);
        if (i == m_eventToEffectMap.end())
        {
            // fall back to the generic footstep when the event name contains "footstep"
            if (std::strstr(event.getString(), footstep().getString()) != nullptr)
                i = m_eventToEffectMap.find(footstep());
        }
        if (i != m_eventToEffectMap.end())
        {
            const char *const string = i->second.getString();
            switch (string[0])
            {
            case 'c':
                cacheClientEffectTemplate(string);
                break;
            case 's':
            case 'v':
                cacheSoundTemplate(string);
                break;
            default:
                break;
            }
            return i->second;
        }
    }
    return CrcLowerString::getEmpty();
}

int ClientDataFile::findVehicleThrusterIndex(float damageLevel) const
{
    int index = static_cast<int>(m_vehicleThrusterDataList.size());
    for (std::vector<VehicleThrusterData *>::const_reverse_iterator i = m_vehicleThrusterDataList.rbegin(); i != m_vehicleThrusterDataList.rend(); ++i)
    {
        --index;
        if ((*i)->m_damageLevelMin <= damageLevel)
            return index;
    }
    return -1;
}

bool ClientDataFile::updateVehicleThrusters(Object &obj, float oldDamageLevel, float newDamageLevel, ObjectVector &thrusters, VehicleThrusterSoundData &sounds) const
{
    const int newIndex = findVehicleThrusterIndex(newDamageLevel);
    const int oldIndex = findVehicleThrusterIndex(oldDamageLevel);
    if (oldIndex != newIndex)
        return updateVehicleThrusters(obj, newIndex, thrusters, sounds);
    return false;
}

bool ClientDataFile::updateVehicleThrusters(Object &obj, int vehicleThrusterIndex, ObjectVector &thrusters, VehicleThrusterSoundData &sounds) const
{
    if (vehicleThrusterIndex < 0 || m_vehicleThrusterDataList.empty() || vehicleThrusterIndex >= static_cast<int>(m_vehicleThrusterDataList.size()))
        return false;                                                   // (the retail test is `index <= size`: index == size would read past the list)

    for (size_t i = 0; i < thrusters.size(); ++i)
        thrusters[i]->kill();                                           // vtable slot 6
    thrusters.clear();

    const VehicleThrusterData *const vtd = m_vehicleThrusterDataList[static_cast<size_t>(vehicleThrusterIndex)];
    thrusters.reserve(vtd->m_hardpointEffects.size());

    for (size_t i = 0; i < vtd->m_hardpointEffects.size(); ++i)
    {
        const HardpointChildObject *const hardpointChildObject = vtd->m_hardpointEffects[i];
        HardpointObject *const objectToAdd = new HardpointObject(CrcLowerString(hardpointChildObject->m_hardpointName.c_str()));
        objectToAdd->setDebugName("thruster");
        if (hardpointChildObject->m_appearanceTemplate)
        {
            Appearance *const thrusterAppearance = hardpointChildObject->m_appearanceTemplate->createAppearance();
            thrusterAppearance->useRenderEffectsFlag(true);
            objectToAdd->setAppearance(thrusterAppearance);
        }
        RenderWorld::addObjectNotifications(*objectToAdd);
        if (!addHardpointObjectToFirstAppropriateParent(*objectToAdd, obj))
            obj.addChildObject_o(objectToAdd);
        thrusters.push_back(objectToAdd);
    }

    sounds = vtd->m_soundData;
    return true;
}

bool ClientDataFile::initVehicleThrusters(Object &obj, ObjectVector &thrusters, VehicleThrusterSoundData &sounds) const
{
    return updateVehicleThrusters(obj, 0, thrusters, sounds);
}

bool ClientDataFile::processBreakpoints(const Object &object, float probabilityDelta, PlaneVector &planeVector) const
{
    if (m_breakpointVector.empty())
        return false;
    return processBreakpoints(object, m_breakpointVector, probabilityDelta, planeVector);
}

bool ClientDataFile::processBreakpoints(const Object &object, const BreakpointVector &breakpoints, float probabilityDelta, PlaneVector &planeVector) const
{
    if (breakpoints.empty())
        return false;

    planeVector.reserve(breakpoints.size());
    StringVector stringVector;                                          // the names processed so far, in processing order (NOT sorted: see lowerBound)
    stringVector.reserve(breakpoints.size());
    const Appearance *const appearance = object.getAppearance();

    for (BreakpointVector::const_iterator it = breakpoints.begin(); it != breakpoints.end(); ++it)
    {
        const Breakpoint &breakpoint = *it;

        // a previously processed breakpoint is required to process this one
        if (!breakpoint.m_dependency.empty() && !binarySearch(stringVector, breakpoint.m_dependency))
            continue;
        // a previously processed breakpoint excludes this one
        if (!breakpoint.m_exclusion.empty() && binarySearch(stringVector, breakpoint.m_exclusion))
            continue;

        // (float)random * 4.656613e-10 <= probabilityDelta + probability, compared on the x87 stack
        if (!(static_cast<double>(Random::random()) * static_cast<double>(kRandomScale) <= static_cast<double>(probabilityDelta) + static_cast<double>(breakpoint.m_probability)))
            continue;

        stringVector.push_back(breakpoint.m_name);

        Transform transform;                                            // identity
        if (!appearance || breakpoint.m_hardpointName.empty())
        {
            transform.move_p(breakpoint.m_point);
            const Vector &normal = breakpoint.m_normal;
            // if the normal is not pointing towards +y or -y use +y as the j frame, else +z, else +x
            const double dotY = static_cast<double>(Vector::unitY.x) * normal.x + static_cast<double>(Vector::unitY.y) * normal.y + static_cast<double>(Vector::unitY.z) * normal.z;
            const double dotZ = static_cast<double>(Vector::unitZ.x) * normal.x + static_cast<double>(Vector::unitZ.y) * normal.y + static_cast<double>(Vector::unitZ.z) * normal.z;
            const double limit = static_cast<double>(0.9f);
            // fabs; fcomp [0.9f]; test ah,5; jp: taken unless |dot| < 0.9 -- an unordered compare (NaN) takes it as well
            if (!(std::fabs(dotY) < limit))
            {
                if (!(std::fabs(dotZ) < limit))
                    transform.setLocalFrameKJ_p(normal, Vector::unitX);
                else
                    transform.setLocalFrameKJ_p(normal, Vector::unitZ);
            }
            else
                transform.setLocalFrameKJ_p(normal, Vector::unitY);
        }
        else
        {
            const TemporaryCrcString hardpointName(breakpoint.m_hardpointName.c_str(), true);
            if (!appearance->findHardpoint(hardpointName, transform))
                Warning("ClientDataFile [%s] breakpoint hardpoint [%s] not found", getName(), breakpoint.m_hardpointName.c_str());
        }

        // the point delta: y is drawn first (and from -x .. y, as in the retail code), then x, then z
        const float pointDeltaY = Random::randomReal(-breakpoint.m_pointDelta.x, breakpoint.m_pointDelta.y);
        const float pointDeltaX = Random::randomReal(-breakpoint.m_pointDelta.x, breakpoint.m_pointDelta.x);
        const float pointDeltaZ = Random::randomReal(-breakpoint.m_pointDelta.z, breakpoint.m_pointDelta.z);
        transform.move_p(rotateLocalToParent4361f0(transform, Vector(pointDeltaX, pointDeltaY, pointDeltaZ)));     // the rotation, then the three float adds

        // the normal delta: pitch (y) first, then yaw (x); the draw for z is consumed and unused
        const float normalDeltaY = Random::randomReal(-breakpoint.m_normalDelta.y, breakpoint.m_normalDelta.y);
        const float normalDeltaX = Random::randomReal(-breakpoint.m_normalDelta.x, breakpoint.m_normalDelta.x);
        Random::random();
        transform.yaw_l(normalDeltaX);
        transform.pitch_l(normalDeltaY);

        // Plane(transform.getLocalFrameK_p(), transform.getPosition_p()): d = -(nx*px + ny*py + nz*pz) on the x87 stack
        const Vector normal = transform.getLocalFrameK_p();
        const Vector position = transform.getPosition_p();
        const float d = static_cast<float>(-((static_cast<double>(normal.x) * position.x + static_cast<double>(normal.y) * position.y) + static_cast<double>(normal.z) * position.z));
        planeVector.push_back(Plane(normal, d));
    }

    // nothing survived the dice: try again with a better chance (through the file's own breakpoint list, as the retail code does)
    if (planeVector.empty() && probabilityDelta < 1.0f)
        return processBreakpoints(object, static_cast<float>(static_cast<double>(probabilityDelta) + 0.25), planeVector);
    return true;
}

void ClientDataFile::getAllChildObjects(StringVector &results) const
{
    for (size_t i = 0; i < m_transformChildObjectList.size(); ++i)
        if (!m_transformChildObjectList[i]->m_objectTemplateName.empty())
            results.push_back(m_transformChildObjectList[i]->m_objectTemplateName);
}

void ClientDataFile::getAllChildAppearances(StringVector &results) const
{
    for (size_t i = 0; i < m_transformChildObjectList.size(); ++i)
        if (!m_transformChildObjectList[i]->m_appearanceTemplateName.empty())
            results.push_back(m_transformChildObjectList[i]->m_appearanceTemplateName);
    for (size_t i = 0; i < m_hardpointChildObjectList.size(); ++i)
        if (!m_hardpointChildObjectList[i]->m_appearanceTemplateName.empty())
            results.push_back(m_hardpointChildObjectList[i]->m_appearanceTemplateName);
}
