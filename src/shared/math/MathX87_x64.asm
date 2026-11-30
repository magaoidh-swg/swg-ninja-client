; MathX87_x64.asm -- the x87 sequences of sharedMath for x64 (ml64; assembled into swg_shared_math on x64 only,
; cmake/SwgX87Asm.cmake).  The x86 build runs the same instructions as inline assembly (Transform.cpp, PolySolver.cpp).
;
; The pattern of X87Instructions_x64.asm: leaf routines that keep their arguments and temporaries in the caller's home area (32 bytes above the return
; address), save the caller's x87 control word (fnstcw), load the word to compute under (an argument: X87::controlWord of the caller), run the x86
; instructions unchanged and load the caller's word back; the x87 stack is empty on return.

        .code

; void swg_math_transform_yaw_l(float *matrix, float radians, unsigned controlWord)   matrix: rcx (3x4 floats), radians: xmm1, controlWord: r8d
; rotation about local Y: m[i][0] / m[i][2] (offsets 0, 8; 0x10, 0x18; 0x20, 0x28)
; home area: [rsp+8] radians (then the x86 code's reuse of that slot for an element), [rsp+12] t4, [rsp+16] t8, [rsp+20] tc,
;            [rsp+24] the word to compute under, [rsp+26] the caller's word
swg_math_transform_yaw_l PROC
        movss   dword ptr [rsp+8], xmm1
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     dword ptr [rsp+8]
        mov     eax, dword ptr [rcx+10h]
        fsin
        mov     edx, dword ptr [rcx+18h]
        mov     dword ptr [rsp+12], eax
        mov     eax, dword ptr [rcx+20h]
        mov     dword ptr [rsp+20], eax
        fld     dword ptr [rsp+8]
        fcos
        mov     dword ptr [rsp+8], edx
        mov     edx, dword ptr [rcx+28h]
        mov     dword ptr [rsp+16], edx
        fld     dword ptr [rcx]
        fld     dword ptr [rcx+8]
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
        fstp    dword ptr [rcx+8]
        fld     dword ptr [rsp+12]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+8]
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+10h]
        fld     dword ptr [rsp+8]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+12]
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+18h]
        fld     dword ptr [rsp+20]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+16]
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+20h]
        fld     dword ptr [rsp+16]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+20]
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+28h]
        fstp    st(0)
        fstp    st(0)
        fldcw   word ptr [rsp+26]
        ret
swg_math_transform_yaw_l ENDP

; void swg_math_transform_pitch_l(float *matrix, float radians, unsigned controlWord)   matrix: rcx (3x4 floats), radians: xmm1, controlWord: r8d
; rotation about local X: m[i][1] / m[i][2] (offsets 4, 8; 0x14, 0x18; 0x24, 0x28)
; home area: [rsp+8] radians (then the x86 code's reuse of that slot for an element), [rsp+12] t4, [rsp+16] t8, [rsp+20] tc,
;            [rsp+24] the word to compute under, [rsp+26] the caller's word
swg_math_transform_pitch_l PROC
        movss   dword ptr [rsp+8], xmm1
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     dword ptr [rsp+8]
        mov     eax, dword ptr [rcx+14h]
        fsin
        mov     edx, dword ptr [rcx+18h]
        mov     dword ptr [rsp+12], eax
        mov     eax, dword ptr [rcx+24h]
        mov     dword ptr [rsp+20], eax
        fld     dword ptr [rsp+8]
        fcos
        mov     dword ptr [rsp+8], edx
        mov     edx, dword ptr [rcx+28h]
        mov     dword ptr [rsp+16], edx
        fld     dword ptr [rcx+4]
        fld     dword ptr [rcx+8]
        fld     st(1)
        fmul    st(0), st(3)
        fld     st(1)
        fmul    st(0), st(5)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+4]
        fmul    st(0), st(2)
        fxch    st(1)
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+8]
        fld     dword ptr [rsp+12]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+8]
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+14h]
        fld     dword ptr [rsp+8]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+12]
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+18h]
        fld     dword ptr [rsp+20]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+16]
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+24h]
        fld     dword ptr [rsp+16]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+20]
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+28h]
        fstp    st(0)
        fstp    st(0)
        fldcw   word ptr [rsp+26]
        ret
swg_math_transform_pitch_l ENDP

; void swg_math_transform_roll_l(float *matrix, float radians, unsigned controlWord)   matrix: rcx (3x4 floats), radians: xmm1, controlWord: r8d
; rotation about local Z: m[i][0] / m[i][1] (offsets 0, 4; 0x10, 0x14; 0x20, 0x24)
; home area: [rsp+8] radians (then the x86 code's reuse of that slot for an element), [rsp+12] t4, [rsp+16] t8, [rsp+20] tc,
;            [rsp+24] the word to compute under, [rsp+26] the caller's word
swg_math_transform_roll_l PROC
        movss   dword ptr [rsp+8], xmm1
        mov     word ptr [rsp+24], r8w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     dword ptr [rsp+8]
        mov     eax, dword ptr [rcx+10h]
        fsin
        mov     edx, dword ptr [rcx+14h]
        mov     dword ptr [rsp+12], eax
        mov     eax, dword ptr [rcx+20h]
        mov     dword ptr [rsp+20], eax
        fld     dword ptr [rsp+8]
        fcos
        mov     dword ptr [rsp+8], edx
        mov     edx, dword ptr [rcx+24h]
        mov     dword ptr [rsp+16], edx
        fld     dword ptr [rcx]
        fld     dword ptr [rcx+4]
        fld     st(1)
        fmul    st(0), st(3)
        fld     st(1)
        fmul    st(0), st(5)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx]
        fmul    st(0), st(2)
        fxch    st(1)
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+4]
        fld     dword ptr [rsp+12]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+8]
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+10h]
        fld     dword ptr [rsp+8]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+12]
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+14h]
        fld     dword ptr [rsp+20]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+16]
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    dword ptr [rcx+20h]
        fld     dword ptr [rsp+16]
        fmul    st(0), st(1)
        fld     dword ptr [rsp+20]
        fmul    st(0), st(3)
        fsubp   st(1), st(0)
        fstp    dword ptr [rcx+24h]
        fstp    st(0)
        fstp    st(0)
        fldcw   word ptr [rsp+26]
        ret
swg_math_transform_roll_l ENDP

; void swg_math_polysolver_trig_roots(double arg, double p, double *roots, const double *constants, int edge, unsigned controlWord)
;      arg: xmm0, p: xmm1, roots: r8 (3 doubles), constants: r9 ({1/3, pi/3}), edge: [rsp+40], controlWord: [rsp+48]
; th = acos(arg) / 3 (CRT acos: fpatan(sqrt((1 + arg) (1 - arg)), arg); fldz for arg == +1 (edge 1), fldpi for arg == -1 (edge 2)),
; R = 2 sqrt(-p); roots R cos(th), -R cos(th + pi/3), -R cos(th - pi/3)
swg_math_polysolver_trig_roots PROC
        movsd   qword ptr [rsp+8], xmm0         ; arg
        movsd   qword ptr [rsp+16], xmm1        ; p
        fnstcw  word ptr [rsp+24]               ; the caller's word
        fldcw   word ptr [rsp+48]               ; the word to compute under (sixth argument)
        mov     eax, dword ptr [rsp+40]         ; edge (fifth argument)
        cmp     eax, 1
        je      acosPlusOne
        cmp     eax, 2
        je      acosMinusOne
        fld     qword ptr [rsp+8]
        fld1
        fadd    st, st(1)
        fld1
        fsub    st, st(2)
        fmulp   st(1), st
        fsqrt
        fxch    st(1)
        fpatan
        jmp     haveAngle
acosPlusOne:
        fldz
        jmp     haveAngle
acosMinusOne:
        fldpi
haveAngle:
        fmul    qword ptr [r9]                  ; * 1/3
        fld     qword ptr [rsp+16]
        fchs
        fsqrt
        fadd    st, st
        fld     st(1)
        fcos
        fmul    st, st(1)
        fstp    qword ptr [r8]
        fld     st(1)
        fadd    qword ptr [r9+8]                ; + pi/3
        fcos
        fmul    st, st(1)
        fchs
        fstp    qword ptr [r8+8]
        fxch    st(1)
        fsub    qword ptr [r9+8]                ; - pi/3
        fcos
        fmul    st, st(1)
        fchs
        fstp    qword ptr [r8+16]
        fstp    st(0)
        fldcw   word ptr [rsp+24]
        ret
swg_math_polysolver_trig_roots ENDP

        END
