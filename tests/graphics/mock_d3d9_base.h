// mock_d3d9_base.h -- tracing base for the Direct3D 9 mock.
// The mock records every COM call (interface.method + arguments) into one global trace; a test drives the graphics plugin
// (recon_s207_r.dll) against the mock and checks the calls the plugin made.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>

#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

namespace MockTrace
{
    void clear();
    const std::vector<std::string> &lines();
    void add(const std::string &line);
    void enable(bool on);
    bool enabled();
    int  idOf(const void *comPointer);               // 0 = unknown
    const char *kindOf(const void *comPointer);
    int  liveObjects();                              // objects not yet destroyed (leak check)
    std::string liveSummary();                       // "kind xN, ..." of the objects still alive
}

class MockObject
{
public:
    MockObject() {}
    virtual ~MockObject() {}
    int mockId = 0;
    const char *mockKind = "?";
    long mockRefs = 1;
    void *mockSelf = nullptr;
    void mockRegister(void *self);
    void mockUnregister();
    ULONG mockAddRef();
    ULONG mockRelease();
    virtual void onFinalRelease() {}
};

class Tracer
{
public:
    Tracer(MockObject *self, const char *method);
    void done();                                       // flush "Kind#id.Method(args)"

    template <class T>
    typename std::enable_if<std::is_arithmetic<T>::value || std::is_enum<T>::value>::type a(T v)
    {
        sep();
        char b[40];
        if (std::is_floating_point<T>::value) sprintf(b, "%.9g", (double)v);
        else if (std::is_enum<T>::value || std::is_signed<T>::value) sprintf(b, "%d", (int)v);
        else sprintf(b, "%u", (unsigned)v);
        m_text += b;
    }
    template <class T> void a(T **p) { sep(); m_text += p ? "out" : "null"; }
    template <class T> typename std::enable_if<!std::is_arithmetic<T>::value && !std::is_enum<T>::value>::type a(T *p) { ptr((const void *)p); }
    template <class T> typename std::enable_if<std::is_class<T>::value>::type a(const T &) { sep(); m_text += "obj"; }
    void a(const void *p) { ptr(p); }
    void a(HWND h) { sep(); char b[24]; sprintf(b, "hwnd%p", (void *)h); m_text += b; }
    void a(const D3DVIEWPORT9 *p);
    void a(const D3DMATRIX *p);
    void a(const RECT *p);
    void a(const POINT *p);
    void a(const D3DPRESENT_PARAMETERS *p);
    void a(D3DPRESENT_PARAMETERS *p) { a(static_cast<const D3DPRESENT_PARAMETERS *>(p)); }
    void a(const D3DLIGHT9 *p);
    void a(const D3DMATERIAL9 *p);
    void a(const D3DGAMMARAMP *p);
    void floats4(const float *p, UINT count);          // count float4 registers
    void shaderTokens(const DWORD *p);                 // hash + length of a shader token stream
    void vertexElements(const D3DVERTEXELEMENT9 *p);

private:
    void sep() { if (m_n++) m_text += ","; }
    void ptr(const void *p);
    std::string m_text;
    std::string m_name;
    int m_n = 0;
};
