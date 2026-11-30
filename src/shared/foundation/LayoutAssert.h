// the two layout assert macros
// LayoutAssert.h
//
// The reconstruction pins the ORIGINAL's 32-bit object layouts with static asserts (object sizes from operator new and the
// MemoryBlockManager element sizes, member offsets read from its machine code).  Those layouts are what the x86 build must keep, and
// they do not exist on x64 (pointers and vtable pointers are 8 bytes there).  Other asserts state layouts that must hold on every
// architecture: data that reaches files, the wire, the GPU or an API with a fixed format, the math value types, fixed-width facts and
// element counts.  Every layout assert of src/ says which kind it is with one of these macros:
//
//   SWG_ORIGINAL_LAYOUT(condition, "message")   the original's 32-bit layout: on x86 exactly static_assert(condition, "message");
//                                                on every other architecture it is compiled out (the condition is not evaluated)
//   SWG_PORTABLE_LAYOUT(condition, "message")   a layout every architecture must have: static_assert(condition, "message") everywhere
//
// Both take what static_assert takes (the message may be left out), commas inside the condition included (they are variadic).  On x86
// both are a plain static_assert, so the x86 build checks every one of them;
// proves that (ctest -R ^w64a_02_).  A PORTABLE assert that fails on x64 is a real x64 problem (a
// file or wire format that would change, or code that needs 32-bit pointers): fix the code, never weaken the assert.
// The header includes nothing: offsetof needs <cstddef> (or <stddef.h>), which the files using it include themselves.
#ifndef SWG_SHARED_FOUNDATION_LAYOUTASSERT_H
#define SWG_SHARED_FOUNDATION_LAYOUTASSERT_H

// 1 when compiling for the original's architecture (32-bit x86), 0 otherwise
#if defined(_M_IX86) || (defined(__i386__) && !defined(__x86_64__))
#define SWG_LAYOUT_ORIGINAL_ARCH 1
#else
#define SWG_LAYOUT_ORIGINAL_ARCH 0
#endif

#if SWG_LAYOUT_ORIGINAL_ARCH
#define SWG_ORIGINAL_LAYOUT(...) static_assert(__VA_ARGS__)
#else
#define SWG_ORIGINAL_LAYOUT(...) static_assert(true, "SWG_ORIGINAL_LAYOUT: the original's 32-bit layout is checked by the x86 build")
#endif

#define SWG_PORTABLE_LAYOUT(...) static_assert(__VA_ARGS__)

#endif
