// ShaderTemplateList.cpp -- see ShaderTemplateList.h.
#include "ShaderTemplateList.h"
#include "LessPointerComparator.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FrameStutter.h"
#include "Iff.h"
#include "Shader.h"
#include "ShaderHost.h"
#include "StaticShader.h"

#include <cstdio>
#include <map>
#include <mutex>
#include <string>

namespace
{
    const Tag TAG_NAME = TAG_STR("NAME");
    const char *const kDefaultShaderName = "shader/defaultshader.sht";

    typedef LessPointerComparator CrcPtrLess;   // CrcString::operator< on the pointees (src/shared/foundation/LessPointerComparator.h)
    typedef std::map<Tag, ShaderTemplateList::CreationFunction> CreationFunctionMap;
    typedef std::map<const CrcString *, ShaderTemplate *, CrcPtrLess> ShaderTemplateMap;

    bool                 s_installed = false;
    std::recursive_mutex s_mutex;
    CreationFunctionMap  s_creationFunctionMap;
    ShaderTemplateMap    s_shaderTemplateMap;

    const StaticShader *s_2dVertexColor = nullptr;
    const StaticShader *s_2dVertexColorA = nullptr;
    const StaticShader *s_3dVertexColor = nullptr;
    const StaticShader *s_3dVertexColorA = nullptr;
    const StaticShader *s_3dVertexColorAC = nullptr;
    const StaticShader *s_3dVertexColorAZ = nullptr;
    const StaticShader *s_3dVertexColorZ = nullptr;
    const StaticShader *s_3dVertexColorLZ = nullptr;
    const StaticShader *s_badVertexShader = nullptr;

    const StaticShader &required(const StaticShader *p, const char *what)
    {
        if (!p)
            Fatal("ShaderTemplateList::%s: vertex colour shaders are not preloaded", what);
        return *p;
    }
}

void ShaderTemplateList::install()
{
    // when TreeFile file logging is on the default shader file is opened once so it ends up in the log -- no logging layer here.
    s_installed = true;
}

void ShaderTemplateList::remove()
{
    s_installed = false;
    s_shaderTemplateMap.clear();
    s_creationFunctionMap.clear();
}

void ShaderTemplateList::enterCriticalSection() { s_mutex.lock(); }
void ShaderTemplateList::leaveCriticalSection() { s_mutex.unlock(); }
int ShaderTemplateList::size() { return static_cast<int>(s_shaderTemplateMap.size()); }
int ShaderTemplateList::registeredTypeCount() { return static_cast<int>(s_creationFunctionMap.size()); }

void ShaderTemplateList::registerShaderTemplateType(Tag tag, CreationFunction creationFunction)
{
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    s_creationFunctionMap.insert(std::make_pair(tag, creationFunction));     // an already registered tag keeps its function
}

void ShaderTemplateList::deregisterShaderTemplateType(Tag tag)
{
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    s_creationFunctionMap.erase(tag);
}

const ShaderTemplate *ShaderTemplateList::fetch(const CrcString &name) { return fetch(name, true); }

const ShaderTemplate *ShaderTemplateList::fetch(const char *name)
{
    TemporaryCrcString crcName(name, true);
    return fetch(crcName);
}

const ShaderTemplate *ShaderTemplateList::fetchNoCreate(const char *name)
{
    TemporaryCrcString crcName(name, true);
    return fetch(crcName, false);
}

const ShaderTemplate *ShaderTemplateList::fetch(const CrcString &name, bool create)
{
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    ShaderTemplateMap::iterator i = s_shaderTemplateMap.find(&name);
    if (i != s_shaderTemplateMap.end())
    {
        i->second->fetch();
        return i->second;
    }
    if (!create)
        return nullptr;

    FrameStutter::Scope stutterScope("shaderTemplate");          // diagnostics: a shader template loaded in a long frame
    std::vector<uint8_t> bytes;
    if (!ShaderHost::services().loadFile(name.getString(), bytes))
    {
        Warning("could not open shader template %s", name.getString());
        if (!ShaderHost::services().loadFile(kDefaultShaderName, bytes))
            Fatal("could not open %s", kDefaultShaderName);
    }
    Iff iff(bytes);
    return fetch(name, iff);
}

const ShaderTemplate *ShaderTemplateList::fetch(Iff &iff)
{
    PersistentCrcString crcString;
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    return fetch(crcString, iff);
}

const ShaderTemplate *ShaderTemplateList::fetch(const CrcString &name, Iff &iff)
{
    // a NAME chunk references a shader file
    if (!iff.atEndOfForm() && !iff.isCurrentForm() && iff.getCurrentName() == TAG_NAME)
    {
        iff.enterChunk(TAG_NAME);
        const std::string filename = iff.read_string();
        iff.exitChunk();
        TemporaryCrcString crc(filename.c_str(), true);
        return fetch(crc);
    }

    ShaderTemplate *const shaderTemplate = create(name, iff);
    shaderTemplate->fetch();

    // keep track of named templates
    const char *const cStringName = shaderTemplate->getName().getString();
    if (cStringName && *cStringName)
        s_shaderTemplateMap.insert(std::make_pair(static_cast<const CrcString *>(&shaderTemplate->getName()), shaderTemplate));
    return shaderTemplate;
}

ShaderTemplate *ShaderTemplateList::create(const CrcString &name, Iff &iff)
{
    const Tag targetTag = iff.atEndOfForm() ? 0 : iff.getCurrentName();
    CreationFunctionMap::iterator findIt = s_creationFunctionMap.find(targetTag);
    if (findIt == s_creationFunctionMap.end())
    {
        std::string mappings;
        char entry[64];
        for (CreationFunctionMap::iterator i = s_creationFunctionMap.begin(); i != s_creationFunctionMap.end(); ++i)
        {
            std::snprintf(entry, sizeof(entry), "%s:%p\n", tagToString(i->first).c_str(), reinterpret_cast<const void *>(i->second));
            mappings += entry;
        }
        Fatal("Unknown shader template tag %s for %s\n%s", tagToString(targetTag).c_str(), name.getString(), mappings.c_str());
        return nullptr;
    }
    ShaderTemplate *result = (*findIt->second)(name, iff);
    if (!result)
        Fatal("creationFunction %p for shader template tag %s returned NULL for %s", reinterpret_cast<const void *>(findIt->second),
              tagToString(targetTag).c_str(), name.getString());
    return result;
}

void ShaderTemplateList::stopTracking(const ShaderTemplate *shaderTemplate)
{
    std::lock_guard<std::recursive_mutex> lock(s_mutex);
    const char *name = shaderTemplate->getName().getString();
    if (name && *name)
        s_shaderTemplateMap.erase(&shaderTemplate->getName());
}

// ---------------------------------------------------------------------------------------------------------------------------------
const Shader *ShaderTemplateList::fetchShader(const char *name)
{
    const ShaderTemplate *t = fetch(name);
    const Shader *shader = t->fetchShader();
    t->release();
    return shader;
}

const Shader *ShaderTemplateList::fetchShader(const CrcString &name)
{
    const ShaderTemplate *t = fetch(name);
    const Shader *shader = t->fetchShader();
    t->release();
    return shader;
}

const Shader *ShaderTemplateList::fetchShader(Iff &iff)
{
    const ShaderTemplate *t = fetch(iff);
    const Shader *shader = t->fetchShader();
    t->release();
    return shader;
}

Shader *ShaderTemplateList::fetchModifiableShader(const char *name)
{
    const ShaderTemplate *t = fetch(name);
    Shader *shader = t->fetchModifiableShader();
    t->release();
    return shader;
}

Shader *ShaderTemplateList::fetchModifiableShader(const CrcString &name)
{
    const ShaderTemplate *t = fetch(name);
    Shader *shader = t->fetchModifiableShader();
    t->release();
    return shader;
}

Shader *ShaderTemplateList::fetchModifiableShader(Iff &iff)
{
    const ShaderTemplate *t = fetch(iff);
    Shader *shader = t->fetchModifiableShader();
    t->release();
    return shader;
}

// ---------------------------------------------------------------------------------------------------------------------------------
void ShaderTemplateList::preloadVertexColorShaderTemplates()
{
    s_2dVertexColor   = static_cast<const StaticShader *>(fetchShader("shader/2d_vertexcolor.sht"));
    s_2dVertexColorA  = static_cast<const StaticShader *>(fetchShader("shader/2d_vertexcolora.sht"));
    s_3dVertexColor   = static_cast<const StaticShader *>(fetchShader("shader/3d_vertexcolor.sht"));
    s_3dVertexColorA  = static_cast<const StaticShader *>(fetchShader("shader/3d_vertexcolora.sht"));
    s_3dVertexColorAC = static_cast<const StaticShader *>(fetchShader("shader/3d_vertexcolorac.sht"));
    s_3dVertexColorAZ = static_cast<const StaticShader *>(fetchShader("shader/3d_vertexcoloraz.sht"));
    s_3dVertexColorZ  = static_cast<const StaticShader *>(fetchShader("shader/3d_vertexcolorz.sht"));
    s_3dVertexColorLZ = static_cast<const StaticShader *>(fetchShader("shader/3d_vertexcolorlz.sht"));
    s_badVertexShader = static_cast<const StaticShader *>(fetchShader("shader/bad_vertex_shader.sht"));
}

void ShaderTemplateList::releaseVertexColorShaderTemplates()
{
    if (s_3dVertexColor)
    {
        s_2dVertexColor->release();
        s_2dVertexColorA->release();
        s_3dVertexColor->release();
        s_3dVertexColorA->release();
        s_3dVertexColorAC->release();
        s_3dVertexColorAZ->release();
        s_3dVertexColorZ->release();
        s_3dVertexColorLZ->release();
        s_badVertexShader->release();
        s_2dVertexColor = s_2dVertexColorA = s_3dVertexColor = s_3dVertexColorA = nullptr;
        s_3dVertexColorAC = s_3dVertexColorAZ = s_3dVertexColorZ = s_3dVertexColorLZ = s_badVertexShader = nullptr;
    }
}

const StaticShader &ShaderTemplateList::get2dVertexColorStaticShader() { return required(s_2dVertexColor, "get2dVertexColorStaticShader"); }
const StaticShader &ShaderTemplateList::get2dVertexColorAStaticShader() { return required(s_2dVertexColorA, "get2dVertexColorAStaticShader"); }
const StaticShader *ShaderTemplateList::find2dVertexColorAStaticShader() { return s_2dVertexColorA; }
const StaticShader &ShaderTemplateList::get3dVertexColorStaticShader() { return required(s_3dVertexColor, "get3dVertexColorStaticShader"); }
const StaticShader &ShaderTemplateList::get3dVertexColorAStaticShader() { return required(s_3dVertexColorA, "get3dVertexColorAStaticShader"); }
const StaticShader &ShaderTemplateList::get3dVertexColorACStaticShader() { return required(s_3dVertexColorAC, "get3dVertexColorACStaticShader"); }
const StaticShader &ShaderTemplateList::get3dVertexColorAZStaticShader() { return required(s_3dVertexColorAZ, "get3dVertexColorAZStaticShader"); }
const StaticShader &ShaderTemplateList::get3dVertexColorZStaticShader() { return required(s_3dVertexColorZ, "get3dVertexColorZStaticShader"); }
const StaticShader &ShaderTemplateList::get3dVertexColorLZStaticShader() { return required(s_3dVertexColorLZ, "get3dVertexColorLZStaticShader"); }
const StaticShader *ShaderTemplateList::getBadVertexShaderStaticShader() { return s_badVertexShader; }
