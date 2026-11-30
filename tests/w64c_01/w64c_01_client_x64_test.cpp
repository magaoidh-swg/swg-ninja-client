// w64c_01_client_x64_test.cpp -- the client libraries on x64.
//
//   * the DPVS bridge: 46 imports on both architectures; on x64 (no dpvs.dll) the bridge is bound to the
//     reconstruction of the library (no stubs) and it answers: present, initialized, a cell / model / object / camera created and released
//   * ContextRegs.h: the SWG_CTX_* register names read the real registers of a captured CONTEXT (stack pointer inside the thread's stack, instruction
//     pointer inside this module) on x86 and x64 -- the stack walks of CuiInputScript and of the crash filters of the tests
//   * DirectInput record sizes: the sizes the 32-bit original relied on stay true where they do not hold a pointer (header 16, DIPROPDWORD 20,
//     DIPROPRANGE 24) and the ones with a pointer are the SDK's (x86 24 / 16, x64 32 / 24)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../common/ContextRegs.h"

#include "DpvsBridge.h"
#include "Fatal.h"

#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

static int s_failures = 0;
static int s_checks = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++s_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++s_failures;                                                                 \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                   \
        }                                                                                 \
    } while (0)

namespace
{
    void testContextRegs()
    {
        CONTEXT context = {};
        RtlCaptureContext(&context);
        NT_TIB *const tib = reinterpret_cast<NT_TIB *>(NtCurrentTeb());
        const uintptr_t sp = static_cast<uintptr_t>(SWG_CTX_SP(context));
        CHECK(sp >= reinterpret_cast<uintptr_t>(tib->StackLimit) && sp < reinterpret_cast<uintptr_t>(tib->StackBase));
        const uintptr_t bp = static_cast<uintptr_t>(SWG_CTX_BP(context));
        (void)bp;
        HMODULE module = nullptr;
        const uintptr_t ip = static_cast<uintptr_t>(SWG_CTX_IP(context));
        // the instruction pointer lies in a loaded module (x86: RtlCaptureContext records its own return in ntdll or here, x64: the caller)
        CHECK(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(ip), &module) && module != nullptr);
#if defined(_M_X64)
        CHECK(SWG_CTX_MACHINE == IMAGE_FILE_MACHINE_AMD64);
#else
        CHECK(SWG_CTX_MACHINE == IMAGE_FILE_MACHINE_I386);
#endif
    }

    void testDirectInputSizes()
    {
        CHECK(sizeof(DIPROPHEADER) == 16);
        CHECK(sizeof(DIPROPDWORD) == 20);
        CHECK(sizeof(DIPROPRANGE) == 24);
#if defined(_M_X64)
        CHECK(sizeof(DIDATAFORMAT) == 32 && sizeof(DIOBJECTDATAFORMAT) == 24 && sizeof(DIDEVICEOBJECTDATA) == 24);
#else
        CHECK(sizeof(DIDATAFORMAT) == 24 && sizeof(DIOBJECTDATAFORMAT) == 16 && sizeof(DIDEVICEOBJECTDATA) == 20);
#endif
    }

    void testBridge()
    {
        CHECK(DpvsBridge::getImportCount() == 46);
        CHECK(!DpvsBridge::isInitialized());
#if defined(_M_X64)
        // x64 binds the reconstruction of the library (no stubs): present without a dll, initialized, the entry points answer
        CHECK(DpvsBridge::load("C:\\w64c_01_no_such_directory"));
        CHECK(DpvsBridge::isLoaded());
        CHECK(DpvsBridge::initialize());
        CHECK(DpvsBridge::isInitialized());
        const char *version = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_0);
        CHECK(version && std::strstr(version, "dPVS") != nullptr);
        DPVS::Vector3 v = {0, 0, 0};
        DPVS::Cell *cell = DPVS::Cell::create();
        DPVS::SphereModel *sphere = DPVS::SphereModel::create(v, 1.0f);
        DPVS::Object *object = DPVS::Object::create(sphere);
        DPVS::Camera *camera = DPVS::Camera::create();
        CHECK(cell && sphere && object && camera);
        object->setCell(cell);
        CHECK(object->getCell() == cell);
        object->setUserPointer(object);
        CHECK(object->getUserPointer() == object);
        camera->release();
        object->release();
        sphere->release();
        cell->release();
        DpvsBridge::shutdown();
        CHECK(!DpvsBridge::isInitialized());
#endif
    }
}

int main()
{
    testContextRegs();
    testDirectInputSizes();
    testBridge();
    std::printf("w64c_01_client_x64_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
