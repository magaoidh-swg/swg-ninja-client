; TerrainX87_x64.asm -- the x87 sequences of sharedTerrain for x64 (ml64; assembled into swg_shared_terrain on x64 only,
; cmake/SwgX87Asm.cmake).  The x86 build runs the same instructions as inline assembly (X87.h, TerrainModificationHelper.cpp).
;
;
; The pattern of X87Instructions_x64.asm: leaf routines that keep their arguments in the caller's home area, save the caller's x87 control word (fnstcw),
; load the word to compute under (the last argument, X87::controlWord of the caller), run the x86 instructions unchanged (the final stores included) and
; load the caller's word back; the x87 stack is empty on return.

        .const
terrainHalf     REAL4   0.5                     ; the float constant of the direction filter

        .code

; double swg_terrain_x87_ln_ratio(double a, double b, unsigned controlWord)   a: xmm0, b: xmm1, controlWord: r8d
; ln(a) / ln(b): fldln2; fld b; fyl2x; fldln2; fld a; fyl2x; fdivrp
swg_terrain_x87_ln_ratio PROC
        movsd   qword ptr [rsp+8], xmm0         ; a
        movsd   qword ptr [rsp+16], xmm1        ; b
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fldln2
        fld     qword ptr [rsp+16]
        fyl2x
        fldln2
        fld     qword ptr [rsp+8]
        fyl2x
        fdivrp  st(1), st(0)
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_terrain_x87_ln_ratio ENDP

; float swg_terrain_x87_ln_over_float(double a, float c, unsigned controlWord)   a: xmm0, c: xmm1, controlWord: r8d
; float(ln(a) / c): fldln2; fld a; fyl2x; fdiv dword c; fstp dword
swg_terrain_x87_ln_over_float PROC
        movsd   qword ptr [rsp+8], xmm0         ; a
        movss   dword ptr [rsp+16], xmm1        ; c
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fldln2
        fld     qword ptr [rsp+8]
        fyl2x
        fdiv    dword ptr [rsp+16]
        fstp    dword ptr [rsp+16]
        fldcw   word ptr [rsp+26]
        movss   xmm0, dword ptr [rsp+16]
        ret
swg_terrain_x87_ln_over_float ENDP

; double swg_terrain_x87_pow_positive_with_float(double base, double exponent, float *asFloat, unsigned controlWord)
;                                                base: xmm0, exponent: xmm1, asFloat: r8, controlWord: r9d
; the CRT pow for base > 0, its result also stored as a float from the 80 bit register (fst dword; fstp qword)
swg_terrain_x87_pow_positive_with_float PROC
        movsd   qword ptr [rsp+8], xmm0         ; base
        movsd   qword ptr [rsp+16], xmm1        ; exponent
        mov     word ptr [rsp+24], r9w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     qword ptr [rsp+8]
        fld     qword ptr [rsp+16]
        fxch    st(1)
        fyl2x
        fld     st(0)
        frndint
        fsubr   st(1), st(0)
        fxch    st(1)
        fchs
        f2xm1
        fld1
        faddp   st(1), st(0)
        fscale
        fstp    st(1)
        fst     dword ptr [r8]
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_terrain_x87_pow_positive_with_float ENDP

; double swg_terrain_x87_direction_value(double y, double x, float k, unsigned controlWord)   y: xmm0, x: xmm1, k: xmm2, controlWord: r9d
; atan2(y, x) * k + 0.5: fld y; fld x; fpatan; fmul dword k; fadd dword 0.5; fstp qword
swg_terrain_x87_direction_value PROC
        movsd   qword ptr [rsp+8], xmm0         ; y
        movsd   qword ptr [rsp+16], xmm1        ; x
        movss   dword ptr [rsp+24], xmm2        ; k
        mov     word ptr [rsp+28], r9w
        fnstcw  word ptr [rsp+30]
        fldcw   word ptr [rsp+28]
        fld     qword ptr [rsp+8]
        fld     qword ptr [rsp+16]
        fpatan
        fmul    dword ptr [rsp+24]
        fadd    dword ptr [terrainHalf]
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+30]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_terrain_x87_direction_value ENDP

; void swg_terrain_rotate_transform2d(float *p, float angle, unsigned controlWord)   p: rcx (m00 +0, m01 +4, tx +8, m10 +0xc, m11 +0x10, ty +0x14),
;                                                                                    angle: xmm1, controlWord: r8d
; m00' = m00 cos - m01 sin, m01' = m01 cos + m00 sin, m10' = m10 cos - m11 sin, m11' = m11 cos + m10 sin, every product and sum in the x87 registers
; (the x86 code takes copies of m10 / m11 first: the third store overwrites m10 before its second use)
swg_terrain_rotate_transform2d PROC
        movss   dword ptr [rsp+8], xmm1         ; angle
        mov     eax, dword ptr [rcx+0Ch]
        mov     dword ptr [rsp+12], eax         ; oldM10
        mov     eax, dword ptr [rcx+10h]
        mov     dword ptr [rsp+16], eax         ; oldM11
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     dword ptr [rsp+8]
        fsin
        fld     dword ptr [rsp+8]
        fcos
        fld     dword ptr [rcx]
        fld     dword ptr [rcx+4]
        fld     st(1)
        fmul    st(0), st(3)
        fld     st(1)
        fmul    st(0), st(5)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx]
        fmul    st(0), st(2)
        fxch    st(1)
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+4]
        fld     dword ptr [rsp+12]              ; oldM10
        fmul    st(0), st(1)
        fld     dword ptr [rsp+16]              ; oldM11
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+0Ch]
        fld     dword ptr [rsp+16]              ; oldM11
        fmul    st(0), st(1)
        fld     dword ptr [rsp+12]              ; oldM10
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+10h]
        fstp    st(0)
        fstp    st(0)
        fldcw   word ptr [rsp+26]
        ret
swg_terrain_rotate_transform2d ENDP

        END
