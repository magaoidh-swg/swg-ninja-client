; X87ClientSequences_x64.asm -- the x87 sequences of the client's game / camera / space / UI code as ml64 routines (assembled into
; swg_shared_foundation_core on x64 only, cmake/SwgX87Asm.cmake).  The x86 build keeps the original inline assembly in the client files; X87ClientSequences.h
; holds the same blocks as inline assembly for the tests.
;
; Same pattern as X87Instructions_x64.asm: every routine is a leaf (no stack allocation, no non-volatile register touched, so it needs no unwind data)
; uses the 32 byte home area above the return address as scratch, saves the caller's x87 control word with fnstcw, loads the word to compute under with fldcw
; (the software word, X87::controlWord, passed by the C++ wrapper -- except the radar routines, whose sequence sets 0x037f itself), runs the
; instructions of the x86 block unchanged (the final stores included), leaves the x87 stack empty and loads the caller's word back.

        .code

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; SpaceRadarBlip.cpp, the first block of the CRT hypot-like helper: fnstcw; fldcw 0x037f (64 bit mantissa); a / big and b / big stored as doubles,
; squares added, stored, square root, stored.
; double swg_client_radar_norm_root(double a, double b, double big)        a: xmm0, b: xmm1, big: xmm2
swg_client_radar_norm_root PROC
        movsd   qword ptr [rsp+8], xmm0
        movsd   qword ptr [rsp+16], xmm1
        movsd   qword ptr [rsp+24], xmm2
        fnstcw  word ptr [rsp+32]
        mov     word ptr [rsp+34], 037Fh
        fldcw   word ptr [rsp+34]
        fld     qword ptr [rsp+8]
        fdiv    qword ptr [rsp+24]
        fstp    qword ptr [rsp+8]
        fld     qword ptr [rsp+16]
        fdiv    qword ptr [rsp+24]
        fstp    qword ptr [rsp+16]
        fld     qword ptr [rsp+8]
        fmul    qword ptr [rsp+8]
        fld     qword ptr [rsp+16]
        fmul    qword ptr [rsp+16]
        faddp   st(1), st(0)
        fstp    qword ptr [rsp+8]
        fld     qword ptr [rsp+8]
        fsqrt
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+32]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_client_radar_norm_root ENDP

; the second block (the control word is still 0x037f there; the block ends with fldcw of the saved word): fld a; fmul b; fstp qword
; double swg_client_radar_ext_mul(double a, double b)                      a: xmm0, b: xmm1
swg_client_radar_ext_mul PROC
        movsd   qword ptr [rsp+8], xmm0
        movsd   qword ptr [rsp+16], xmm1
        fnstcw  word ptr [rsp+32]
        mov     word ptr [rsp+34], 037Fh
        fldcw   word ptr [rsp+34]
        fld     qword ptr [rsp+8]
        fmul    qword ptr [rsp+16]
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+32]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_client_radar_ext_mul ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; Camera.cpp x87TanHalf: fld angle; fmul 0.5f; fptan; fstp st(0); fstp dword
; float swg_client_tan_half(float angle, unsigned controlWord)             angle: xmm0, controlWord: edx
swg_client_tan_half PROC
        movss   dword ptr [rsp+8], xmm0
        mov     dword ptr [rsp+12], 3F000000h
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     dword ptr [rsp+8]
        fmul    dword ptr [rsp+12]
        fptan
        fstp    st(0)
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_tan_half ENDP

; Camera.cpp x87CotHalf: fld angle; fmul 0.5f; fptan; fstp st(0); fdivr 1.0f; fstp dword
; float swg_client_cot_half(float angle, unsigned controlWord)             angle: xmm0, controlWord: edx
swg_client_cot_half PROC
        movss   dword ptr [rsp+8], xmm0
        mov     dword ptr [rsp+12], 3F000000h
        mov     dword ptr [rsp+20], 3F800000h
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     dword ptr [rsp+8]
        fmul    dword ptr [rsp+12]
        fptan
        fstp    st(0)
        fdivr   dword ptr [rsp+20]
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_cot_half ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; WanderController.cpp degreesToRadians: fld qword degrees; fld pi (the float 0x40490fdb); fmul st, st(1); fmul 1/180 (the float 0x3bb60b61); fstp dword; fstp st(0)
; float swg_client_wander_degrees_to_radians(double degrees, unsigned controlWord)   degrees: xmm0, controlWord: edx
swg_client_wander_degrees_to_radians PROC
        movsd   qword ptr [rsp+8], xmm0
        mov     dword ptr [rsp+16], 40490FDBh
        mov     dword ptr [rsp+20], 3BB60B61h
        mov     word ptr [rsp+24], dx
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     qword ptr [rsp+8]
        fld     dword ptr [rsp+16]
        fmul    st(0), st(1)
        fmul    dword ptr [rsp+20]
        fstp    dword ptr [rsp+8]
        fstp    st(0)
        fldcw   word ptr [rsp+26]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_wander_degrees_to_radians ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; GameNetwork.cpp (the elapsed seconds of a sync stamp): fild delta; fmul dword factor; fstp dword
; float swg_client_fild_mul_to_float(int delta, float factor, unsigned controlWord)   delta: ecx, factor: xmm1, controlWord: r8d
swg_client_fild_mul_to_float PROC
        mov     dword ptr [rsp+8], ecx
        movss   dword ptr [rsp+12], xmm1
        mov     word ptr [rsp+16], r8w
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fild    dword ptr [rsp+8]
        fmul    dword ptr [rsp+12]
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+18]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_fild_mul_to_float ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; SpaceDeath.cpp curvePoint: the four curve shapes.
; void swg_client_curve_point(int shape, float *io, unsigned controlWord)  shape: ecx (0 scaledCosine, 1 negatedCosine, 2 quarterCosine, 3 quarterCosineFlatZ),
;                                                                          io: rdx = { t, scale, radius, factor, x, y, z } (the last three are the results),
;                                                                          controlWord: r8d
swg_client_curve_point PROC
        mov     dword ptr [rsp+8], 3F000000h          ; half
        mov     word ptr [rsp+16], r8w
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        cmp     ecx, 0
        je      shape0
        cmp     ecx, 1
        je      shape1
        cmp     ecx, 2
        je      shape2
        cmp     ecx, 3
        je      shape3
        jmp     done
shape0:
        fld     dword ptr [rdx]
        fcos
        fmul    dword ptr [rdx+4]
        fmul    dword ptr [rdx+8]
        fst     dword ptr [rdx+16]
        fmul    dword ptr [rdx+12]
        fstp    dword ptr [rdx+20]
        fld     dword ptr [rdx]
        fsin
        fmul    dword ptr [rdx+4]
        fmul    dword ptr [rdx+8]
        fstp    dword ptr [rdx+24]
        jmp     done
shape1:
        fld     dword ptr [rdx]
        fcos
        fmul    dword ptr [rdx+4]
        fmul    dword ptr [rdx+8]
        fchs
        fst     dword ptr [rdx+16]
        fmul    dword ptr [rdx+12]
        fstp    dword ptr [rdx+20]
        fld     dword ptr [rdx]
        fsin
        fmul    dword ptr [rdx+4]
        fmul    dword ptr [rdx+8]
        fstp    dword ptr [rdx+24]
        jmp     done
shape2:
        fld     dword ptr [rdx]
        fcos
        fld     dword ptr [rdx+4]
        fmul    st(0), st(1)
        fmul    dword ptr [rdx+8]
        fmul    dword ptr [rdx+12]
        fstp    dword ptr [rdx+16]
        fmul    dword ptr [rdx+8]
        fmul    dword ptr [rsp+8]
        fstp    dword ptr [rdx+20]
        fld     dword ptr [rdx]
        fsin
        fmul    dword ptr [rdx+4]
        fmul    dword ptr [rdx+8]
        fstp    dword ptr [rdx+24]
        jmp     done
shape3:
        fld     dword ptr [rdx]
        fcos
        fld     dword ptr [rdx+4]
        fmul    st(0), st(1)
        fmul    dword ptr [rdx+8]
        fmul    dword ptr [rdx+12]
        fstp    dword ptr [rdx+16]
        fmul    dword ptr [rdx+8]
        fmul    dword ptr [rsp+8]
        fstp    dword ptr [rdx+20]
        fld     dword ptr [rdx]
        fsin
        fmul    dword ptr [rdx+8]
        fstp    dword ptr [rdx+24]
done:
        fldcw   word ptr [rsp+18]
        ret
swg_client_curve_point ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; CameraMath.h x87YawCorrection: fpatan, fpatan, fsubp, fsubr, fstp -- both fpatan results stay in extended registers
; float swg_client_yaw_correction(const float *v, unsigned controlWord)    v: rcx = { yaw, newX, newZ, oldX, oldZ }, controlWord: edx
swg_client_yaw_correction PROC
        mov     word ptr [rsp+8], dx
        fnstcw  word ptr [rsp+10]
        fldcw   word ptr [rsp+8]
        fld     dword ptr [rcx+4]
        fld     dword ptr [rcx+8]
        fpatan
        fld     dword ptr [rcx+12]
        fld     dword ptr [rcx+16]
        fpatan
        fsubp   st(1), st(0)
        fsubr   dword ptr [rcx]
        fstp    dword ptr [rsp+12]
        fldcw   word ptr [rsp+10]
        movss   xmm0, dword ptr [rsp+12]
        ret
swg_client_yaw_correction ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; SpaceEnvironment::computePitch: z z + x x on the FPU, the root, then fpatan(-y, root)
; float swg_client_compute_pitch(const float *v, unsigned controlWord)     v: rcx = { x, y, z }, controlWord: edx
swg_client_compute_pitch PROC
        mov     word ptr [rsp+8], dx
        fnstcw  word ptr [rsp+10]
        fldcw   word ptr [rsp+8]
        fld     dword ptr [rcx]
        fld     dword ptr [rcx+8]
        fld     st(0)
        fmul    st(0), st(1)
        fld     st(2)
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fstp    st(2)
        fstp    st(0)
        fsqrt
        fld     dword ptr [rcx+4]
        fchs
        fxch    st(1)
        fpatan
        fstp    dword ptr [rsp+12]
        fldcw   word ptr [rsp+10]
        movss   xmm0, dword ptr [rsp+12]
        ret
swg_client_compute_pitch ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; SpaceAllTargetsMath.h turns: fld x; fld y; fpatan; fdiv dword 2pi; fstp dword
; float swg_client_turns(float x, float y, float divisor, unsigned controlWord)   x: xmm0, y: xmm1, divisor: xmm2, controlWord: r9d
swg_client_turns PROC
        movss   dword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+12], xmm1
        movss   dword ptr [rsp+16], xmm2
        mov     word ptr [rsp+24], r9w
        fnstcw  word ptr [rsp+26]
        fldcw   word ptr [rsp+24]
        fld     dword ptr [rsp+8]
        fld     dword ptr [rsp+12]
        fpatan
        fdiv    dword ptr [rsp+16]
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+26]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_turns ENDP

; ---------------------------------------------------------------------------------------------------------------------------------------------------
; CustomerServiceManager.cpp headingDegrees: fld x; fld z; fpatan; fdiv pi; fmul 180; the control word with the rounding control
; set to chop; fistp qword; the word back
; __int64 swg_client_heading_truncated(const float *v, unsigned controlWord)   v: rcx = { x, z, pi, 180 }, controlWord: edx
swg_client_heading_truncated PROC
        mov     word ptr [rsp+8], dx
        fnstcw  word ptr [rsp+10]
        fldcw   word ptr [rsp+8]
        fld     dword ptr [rcx]
        fld     dword ptr [rcx+4]
        fpatan
        fdiv    dword ptr [rcx+8]
        fmul    dword ptr [rcx+12]
        fnstcw  word ptr [rsp+12]
        mov     ax, word ptr [rsp+12]
        or      ax, 0C00h
        mov     word ptr [rsp+14], ax
        fldcw   word ptr [rsp+14]
        fistp   qword ptr [rsp+16]
        fldcw   word ptr [rsp+10]
        mov     rax, qword ptr [rsp+16]
        ret
swg_client_heading_truncated ENDP

        END
