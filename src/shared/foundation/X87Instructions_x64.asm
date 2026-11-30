; X87Instructions_x64.asm -- the x87 routines of X87Instructions.h for x64 (ml64; assembled into swg_shared_foundation_core on
; x64 only, cmake/SwgX87Asm.cmake).  The x86 build runs the same instructions as inline assembly (X87Instructions.h).
;
; Every routine is a leaf (no stack allocation, no non-volatile register touched, so it needs no unwind data) and follows one pattern:
;   * the arguments go to the caller's home area (the 32 bytes above the return address the x64 convention reserves for the callee);
;   * fnstcw saves the caller's x87 control word, fldcw loads the word to compute under (the last argument: the calling thread's software x87 word of
;     X87::controlWord) -- precision control and rounding control of every instruction AND of the final store are the word's, as on x86
;   * the instructions of the x86 sequence, unchanged;
;   * the result is stored (fstp: the x87 stack is empty again), fldcw restores the caller's word, the result returns in xmm0.

        .code

; double swg_x87_fsin(double a, unsigned controlWord)                       a: xmm0, controlWord: edx
swg_x87_fsin PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fsin
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_x87_fsin ENDP

; float swg_x87_fsin_to_float(double a, unsigned controlWord)               a: xmm0, controlWord: edx
swg_x87_fsin_to_float PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fsin
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_x87_fsin_to_float ENDP

; double swg_x87_fcos(double a, unsigned controlWord)                       a: xmm0, controlWord: edx
swg_x87_fcos PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fcos
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_x87_fcos ENDP

; float swg_x87_fcos_to_float(double a, unsigned controlWord)               a: xmm0, controlWord: edx
swg_x87_fcos_to_float PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fcos
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_x87_fcos_to_float ENDP

; double swg_x87_fptan(double a, unsigned controlWord)                      a: xmm0, controlWord: edx
; fptan pushes 1.0 above tan(a); fstp st(0) drops it
swg_x87_fptan PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fptan
        fstp    st(0)
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_x87_fptan ENDP

; double swg_x87_fpatan(double y, double x, unsigned controlWord)          y: xmm0, x: xmm1, controlWord: r8d
; fld y; fld x; fpatan (ST1 = y, ST0 = x): atan2(y, x)
swg_x87_fpatan PROC
        movsd   qword ptr [rsp+8], xmm0
        movsd   qword ptr [rsp+16], xmm1
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     qword ptr [rsp+8]
        fld     qword ptr [rsp+16]
        fpatan
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_x87_fpatan ENDP

; float swg_x87_fpatan_to_float(double y, double x, unsigned controlWord)  y: xmm0, x: xmm1, controlWord: r8d
swg_x87_fpatan_to_float PROC
        movsd   qword ptr [rsp+8], xmm0
        movsd   qword ptr [rsp+16], xmm1
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     qword ptr [rsp+8]
        fld     qword ptr [rsp+16]
        fpatan
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_x87_fpatan_to_float ENDP

; double swg_x87_ln(double v, unsigned controlWord)                         v: xmm0, controlWord: edx
; fldln2; fld v; fyl2x: ST1 * log2(ST0) with ST1 = ln 2
swg_x87_ln PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fldln2
        fld     qword ptr [rsp+8]
        fyl2x
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_x87_ln ENDP

; double swg_x87_pow_positive(double base, double exponent, unsigned controlWord)   base: xmm0, exponent: xmm1, controlWord: r8d
; the CRT pow for a finite base > 0: fyl2x, then 2^v by the sequence
swg_x87_pow_positive PROC
        movsd   qword ptr [rsp+8], xmm0
        movsd   qword ptr [rsp+16], xmm1
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     qword ptr [rsp+16]              ; exponent
        fld     qword ptr [rsp+8]               ; base
        fyl2x                                   ; v = exponent * log2(base)
        fld     st(0)
        frndint                                 ; n = round(v) (rounding control of the word)
        fsubr   st(1), st                       ; ST1 = n - v
        fxch    st(1)
        fchs                                    ; v - n
        f2xm1
        fld1
        faddp   st(1), st                       ; 2^(v - n), rounded to the precision control
        fscale                                  ; * 2^n
        fstp    st(1)
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_x87_pow_positive ENDP

; float swg_x87_acos_to_float(double x, unsigned controlWord)               x: xmm0, controlWord: edx
; the CRT acos core for |x| < 1: fpatan(sqrt((1 + x) * (1 - x)), x), stored to a float
swg_x87_acos_to_float PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fld1
        fadd    st(0), st(1)
        fld1
        fsub    st(0), st(2)
        fmulp   st(1), st(0)
        fsqrt
        fxch    st(1)
        fpatan
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_x87_acos_to_float ENDP

        END
