; TerrainAppearanceX87_x64.asm -- the x87 sequence of sharedTerrain's appearance library for x64 (ml64; assembled into
; swg_shared_terrain_appearance on x64 only, cmake/SwgX87Asm.cmake).  The x86 build runs the same instructions as inline assembly
; (SpaceTerrainAppearanceTemplate.cpp).
;
; The pattern of X87Instructions_x64.asm (sharedFoundation): a leaf routine that keeps its arguments in the caller's home area, saves the caller's x87
; control word, loads the word to compute under (the last argument: X87::controlWord of the caller), runs the x86 instructions and loads the caller's
; word back; the x87 stack is empty on return.

        .code

; float swg_terrain_space_degrees_to_radians(float degrees, float pi, float oneEightieth, unsigned controlWord)
;       degrees: xmm0, pi: xmm1, oneEightieth: xmm2, controlWord: r9d
swg_terrain_space_degrees_to_radians PROC
        movss   dword ptr [rsp+8], xmm0         ; degrees
        movss   dword ptr [rsp+12], xmm1        ; PI
        movss   dword ptr [rsp+16], xmm2        ; 1/180
        mov     word ptr [rsp+24], r9w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     dword ptr [rsp+8]
        fmul    dword ptr [rsp+12]
        fmul    dword ptr [rsp+16]
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_terrain_space_degrees_to_radians ENDP

        END
