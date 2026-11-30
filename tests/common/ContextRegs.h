// ContextRegs.h -- the register names of the Win32 CONTEXT record, per architecture, for the crash reports of the tests.
// On x86 the macros are the Eip / Esp / Ebp / ... members exactly as the tests used them (a ULONG widened to ULONG_PTR changes nothing);
// on x64 they are Rip / Rsp / Rbp / ....  The tests print or walk these values only to name where a test crashed.
#ifndef SWG_TESTS_COMMON_CONTEXTREGS_H
#define SWG_TESTS_COMMON_CONTEXTREGS_H

#if defined(_M_X64)
#define SWG_CTX_IP(c) static_cast<ULONG_PTR>((c).Rip)
#define SWG_CTX_SP(c) static_cast<ULONG_PTR>((c).Rsp)
#define SWG_CTX_BP(c) static_cast<ULONG_PTR>((c).Rbp)
#define SWG_CTX_AX(c) static_cast<ULONG_PTR>((c).Rax)
#define SWG_CTX_CX(c) static_cast<ULONG_PTR>((c).Rcx)
#define SWG_CTX_DX(c) static_cast<ULONG_PTR>((c).Rdx)
#define SWG_CTX_SI(c) static_cast<ULONG_PTR>((c).Rsi)
#define SWG_CTX_DI(c) static_cast<ULONG_PTR>((c).Rdi)
#define SWG_CTX_MACHINE IMAGE_FILE_MACHINE_AMD64
#else
#define SWG_CTX_IP(c) static_cast<ULONG_PTR>((c).Eip)
#define SWG_CTX_SP(c) static_cast<ULONG_PTR>((c).Esp)
#define SWG_CTX_BP(c) static_cast<ULONG_PTR>((c).Ebp)
#define SWG_CTX_AX(c) static_cast<ULONG_PTR>((c).Eax)
#define SWG_CTX_CX(c) static_cast<ULONG_PTR>((c).Ecx)
#define SWG_CTX_DX(c) static_cast<ULONG_PTR>((c).Edx)
#define SWG_CTX_SI(c) static_cast<ULONG_PTR>((c).Esi)
#define SWG_CTX_DI(c) static_cast<ULONG_PTR>((c).Edi)
#define SWG_CTX_MACHINE IMAGE_FILE_MACHINE_I386
#endif

#endif
