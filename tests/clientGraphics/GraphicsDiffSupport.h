// GraphicsDiffSupport.h -- TEST-ONLY support for tests of code that draws through the Gl_api table.
//   * RecordingApi: a complete Gl_api table (all 104 slots, built from GlApiSlots.inc by type) whose every slot appends
//     {slot, argument words, pointee snapshots} to a log and returns a configurable value.
#ifndef SWG_TESTS_CLIENTGRAPHICS_GRAPHICSDIFFSUPPORT_H
#define SWG_TESTS_CLIENTGRAPHICS_GRAPHICSDIFFSUPPORT_H

#include "GraphicsApi.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

namespace RecordingApi
{
    struct Call
    {
        int                   slot;
        std::vector<uint32_t> words;      // one entry per argument (bool: low byte only; float: raw bits; pointer/reference: address)
        std::vector<uintptr_t> wide;      // the same entries at full width (a pointer argument keeps all its bits on x64; equal to words on x86); not compared
        std::vector<uint8_t>  snapshot;   // concatenated pointee bytes of the known by-reference types (Transform, Vector, ...)

        bool operator==(const Call &rhs) const { return slot == rhs.slot && words == rhs.words && snapshot == rhs.snapshot; }
    };

    inline std::vector<Call> &log() { static std::vector<Call> l; return l; }
    inline std::map<int, uint64_t> &returns() { static std::map<int, uint64_t> r; return r; }
    inline void setReturn(int slot, uint64_t value) { returns()[slot] = value; }
    inline uint64_t getReturn(int slot) { std::map<int, uint64_t>::const_iterator i = returns().find(slot); return i == returns().end() ? 0 : i->second; }

    inline void snapBytes(Call &c, const void *p, size_t n)
    {
        if (p) { const uint8_t *b = static_cast<const uint8_t *>(p); c.snapshot.insert(c.snapshot.end(), b, b + n); }
    }
    inline const void *argPtr(const Call &c, size_t i) { return reinterpret_cast<const void *>(c.wide[i]); }
    inline void putWord(Call &c, uint32_t word, uintptr_t full) { c.words.push_back(word); c.wide.push_back(full); }

    // contents of the by-reference / pointer arguments whose values matter, per slot
    inline void snapshotArguments(Call &c)
    {
        switch (c.slot)
        {
            case 1:  snapBytes(c, argPtr(c, 0), sizeof(Gl_install)); break;                      // install(Gl_install *)
            case 48: snapBytes(c, argPtr(c, 0), 48); snapBytes(c, argPtr(c, 1), 12); break;      // setWorldToCameraTransform(Transform, Vector)
            case 49: snapBytes(c, argPtr(c, 0), sizeof(GlMatrix4x4)); break;                     // setProjectionMatrix
            case 50: snapBytes(c, argPtr(c, 2), 4); break;                                       // setFog(..., PackedArgb)
            case 51: snapBytes(c, argPtr(c, 0), 48); snapBytes(c, argPtr(c, 1), 12); break;      // setObjectToWorldTransformAndScale
            case 54: snapBytes(c, argPtr(c, 4), 64); break;                                      // setTextureTransform(..., float *)
            case 56: snapBytes(c, argPtr(c, 0), 16u * c.words[1]); break;                         // setPixelShaderUserConstants(VectorRgba *, count)
            case 58:                                                                             // setLights(StlportLightVector &)
            {
                // the vector object itself holds addresses of its storage: only the element pointers are recorded
                const StlportLightVector *v = static_cast<const StlportLightVector *>(argPtr(c, 0));
                snapBytes(c, v->start, static_cast<size_t>(reinterpret_cast<const char *>(v->finish) - reinterpret_cast<const char *>(v->start)));
                break;
            }
            default: break;
        }
    }

    // argument -> word
    template <class A> typename std::enable_if<std::is_pointer<A>::value>::type
    pushArg(Call &c, A a) { putWord(c, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a)), reinterpret_cast<uintptr_t>(a)); }
    template <class A> typename std::enable_if<std::is_same<A, bool>::value>::type
    pushArg(Call &c, A a) { putWord(c, a ? 1u : 0u, a ? 1u : 0u); }
    template <class A> typename std::enable_if<std::is_same<A, float>::value>::type
    pushArg(Call &c, A a) { uint32_t u; std::memcpy(&u, &a, 4); putWord(c, u, u); }
    template <class A> typename std::enable_if<std::is_integral<A>::value && !std::is_same<A, bool>::value>::type
    pushArg(Call &c, A a) { putWord(c, static_cast<uint32_t>(a), static_cast<uint32_t>(a)); }
    template <class A> typename std::enable_if<std::is_enum<A>::value>::type
    pushArg(Call &c, A a) { putWord(c, static_cast<uint32_t>(a), static_cast<uint32_t>(a)); }
    template <class A> typename std::enable_if<std::is_reference<A>::value>::type
    pushArg(Call &c, A a)
    {
        typedef typename std::remove_reference<A>::type T;
        T *p = &a;
        putWord(c, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)), reinterpret_cast<uintptr_t>(p));
    }

    template <class R> struct Ret { static R get(int slot) { return static_cast<R>(getReturn(slot)); } };
    template <> struct Ret<void> { static void get(int) {} };
    template <class P> struct Ret<P *> { static P *get(int slot) { return reinterpret_cast<P *>(static_cast<uintptr_t>(getReturn(slot))); } };

    template <int I, class F> struct Stub;
    template <int I, class R, class... A>
    struct Stub<I, R(__cdecl *)(A...)>
    {
        static R __cdecl call(A... a)
        {
            Call c;
            c.slot = I;
            int dummy[] = {0, (pushArg<A>(c, a), 0)...};
            (void)dummy;
            snapshotArguments(c);
            log().push_back(c);
            return Ret<R>::get(I);
        }
    };

    inline Gl_api make()
    {
        Gl_api api;
        std::memset(&api, 0, sizeof(api));
#define GL_API_SLOT(index, ret, name, args, evidence) api.name = &Stub<index, ret(__cdecl *) args>::call;
#include "GlApiSlots.inc"
#undef GL_API_SLOT
        setReturn(0, 1);        // verify
        setReturn(1, 1);        // install
        setReturn(4, 0x200);    // getShaderCapability
        setReturn(5, 1);        // requiresVertexAndPixelShaders
        setReturn(7, 256);      // getVideoMemoryInMegabytes
        setReturn(17, 1);       // supportsHardwareMouseCursor
        return api;
    }

    inline const char *slotName(int slot)
    {
        switch (slot)
        {
#define GL_API_SLOT(index, ret, name, args, evidence) case index: return #name;
#include "GlApiSlots.inc"
#undef GL_API_SLOT
            default: return "?";
        }
    }
}

#endif
