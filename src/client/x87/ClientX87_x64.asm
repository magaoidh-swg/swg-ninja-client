; ClientX87_x64.asm -- the x87 sequences of the client libraries (particles, sky, water, graphics debug, sun tracking,
; fading text, force field, bloom, wind controllers, special support, terrain modification notification) as ml64 routines for x64.  The x86 build runs the
; same instructions as the original inline assembly (ClientX87.h; the product files keep their own blocks).
;
; Every routine is a leaf (no stack allocation, no non-volatile register touched, so it needs no unwind data) and follows the pattern of
; X87Instructions_x64.asm:
;   * the arguments are spilled to the caller's home area (the 32 bytes above the return address);
;   * fnstcw saves the caller's x87 control word, fldcw loads the word to compute under (the last argument: the calling thread's software x87 word,
;     X87::controlWord) -- the precision control and the rounding control govern every instruction AND every store, as on x86;
;   * the instructions of the x86 block, unchanged (intermediates stay in the 80 bit registers);
;   * the x87 stack is empty again at the end, fldcw restores the caller's word, a result returns in xmm0.

        .const
kOne    REAL4 1.0
kHalf   REAL4 0.5

        .code

; void swg_client_particle_sphere(double lat, float lon, float *out, unsigned controlWord)        lat: xmm0, lon: xmm1, out: r8, controlWord: r9d
; ParticleEmitterShapeSphere::getValue: out[0] = (float)cos(lon), out[1] = (float)(cos(lat) * sin(lon)), out[2] = (float)(sin(lat) * sin(lon))
swg_client_particle_sphere PROC
        movsd   qword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r9w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     qword ptr [rsp+8]               ; lat
        fld     dword ptr [rsp+16]              ; lon
        fsin
        fld     dword ptr [rsp+16]
        fcos
        fstp    dword ptr [r8]                  ; x
        fld     st(1)
        fcos
        fmul    st(0), st(1)
        fstp    dword ptr [r8+4]                ; y
        fxch    st(1)
        fsin
        fmul    st(0), st(1)
        fstp    dword ptr [r8+8]                ; z
        fstp    st(0)
        fldcw   word ptr [rsp+24]
        ret
swg_client_particle_sphere ENDP

; void swg_client_particle_direction(float spread, float angle, float *out, unsigned controlWord)   spread: xmm0, angle: xmm1, out: r8, controlWord: r9d
; ParticleMath::directionFromSpread (the directional emission); the word passed is the thread's with the precision control forced to 24 bits
swg_client_particle_direction PROC
        movss   dword ptr [rsp+8], xmm0         ; spread
        movss   dword ptr [rsp+16], xmm1        ; angle
        mov     word ptr [rsp+26], r9w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     dword ptr [rsp+16]
        fcos
        fld     dword ptr [rsp+8]
        fsin
        fchs
        fmulp   st(1), st(0)
        fstp    dword ptr [r8]
        fld     dword ptr [rsp+8]
        fcos
        fstp    dword ptr [r8+4]
        fld     dword ptr [rsp+16]
        fsin
        fld     dword ptr [rsp+8]
        fsin
        fchs
        fmulp   st(1), st(0)
        fchs
        fstp    dword ptr [r8+8]
        fldcw   word ptr [rsp+24]
        ret
swg_client_particle_direction ENDP

; float swg_client_sky_sin_times_sin(float a, float b, unsigned controlWord)       a: xmm0, b: xmm1, controlWord: r8d
; SkyMath::sinTimesSin: (float)(fsin(a) * fsin(b)), the product rounded to the precision control
swg_client_sky_sin_times_sin PROC
        movss   dword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r8w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     dword ptr [rsp+8]
        fsin
        fld     dword ptr [rsp+16]
        fsin
        fmulp   st(1), st(0)
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+24]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_sky_sin_times_sin ENDP

; float swg_client_sky_sin_times_cos(float a, float b, unsigned controlWord)       a: xmm0, b: xmm1, controlWord: r8d
; SkyMath::sinTimesCos: (float)(fsin(a) * fcos(b))
swg_client_sky_sin_times_cos PROC
        movss   dword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r8w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     dword ptr [rsp+8]
        fsin
        fld     dword ptr [rsp+16]
        fcos
        fmulp   st(1), st(0)
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+24]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_sky_sin_times_cos ENDP

; double swg_client_water_fcos_times(double angle, float factor, unsigned controlWord)    angle: xmm0, factor: xmm1, controlWord: r8d
; GlobalWaterMesh: fld angle; fcos; fmul dword factor; fstp qword
swg_client_water_fcos_times PROC
        movsd   qword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r8w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     qword ptr [rsp+8]
        fcos
        fmul    dword ptr [rsp+16]
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+24]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_client_water_fcos_times ENDP

; double swg_client_water_fsin_times(double angle, float factor, unsigned controlWord)    angle: xmm0, factor: xmm1, controlWord: r8d
; GlobalWaterMesh: fld angle; fsin; fmul dword factor; fstp qword
swg_client_water_fsin_times PROC
        movsd   qword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r8w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     qword ptr [rsp+8]
        fsin
        fmul    dword ptr [rsp+16]
        fstp    qword ptr [rsp+8]
        fldcw   word ptr [rsp+24]
        movsd   xmm0, qword ptr [rsp+8]
        ret
swg_client_water_fsin_times ENDP

; float swg_client_sun_phi(float x, float y, float z, unsigned controlWord)        x: xmm0, y: xmm1, z: xmm2, controlWord: r9d
; SunTrackingObject::x87Phi: fpatan(-y, sqrt(z*z + x*x)), the products in extended precision
swg_client_sun_phi PROC
        movss   dword ptr [rsp+8], xmm0         ; x
        movss   dword ptr [rsp+16], xmm1        ; y
        movss   dword ptr [rsp+24], xmm2        ; z
        mov     word ptr [rsp+34], r9w
        fnstcw  word ptr [rsp+32]
        fldcw   word ptr [rsp+34]
        fld     dword ptr [rsp+16]
        fchs
        fld     dword ptr [rsp+24]
        fmul    dword ptr [rsp+24]
        fld     dword ptr [rsp+8]
        fmul    dword ptr [rsp+8]
        faddp   st(1), st(0)
        fsqrt
        fpatan
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+32]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_sun_phi ENDP

; float swg_client_fade_rate(float alpha, float lifetime, unsigned controlWord)    alpha: xmm0, lifetime: xmm1, controlWord: r8d
; FadingTextAppearance::FadingTextAppearance: fld alpha; fdiv lifetime; fstp rate
swg_client_fade_rate PROC
        movss   dword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r8w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     dword ptr [rsp+8]
        fdiv    dword ptr [rsp+16]
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+24]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_fade_rate ENDP

; float swg_client_fade_alpha(float time, float rate, float alpha, unsigned controlWord)   time: xmm0, rate: xmm1, alpha: xmm2, controlWord: r9d
; FadingTextAppearance::alter: fld time; fmul rate; fsubr alpha; fstp result
swg_client_fade_alpha PROC
        movss   dword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        movss   dword ptr [rsp+24], xmm2
        mov     word ptr [rsp+34], r9w
        fnstcw  word ptr [rsp+32]
        fldcw   word ptr [rsp+34]
        fld     dword ptr [rsp+8]
        fmul    dword ptr [rsp+16]
        fsubr   dword ptr [rsp+24]
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+32]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_fade_alpha ENDP

; void swg_client_force_field(float *args, unsigned controlWord)                    args: rcx, controlWord: edx
; ForceFieldAppearance::alter.  args: [0] time  [1] newTime (in: m_time, out: m_time + time)  [2] pi  [3] six  [4] pointFour  [5] one  [6] half
;                                                [7] lerpS (out)  [8] lerpT (out)
swg_client_force_field PROC
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        fld     dword ptr [rcx]                 ; time
        fadd    dword ptr [rcx+4]               ; + newTime
        fst     dword ptr [rcx+4]
        fld     dword ptr [rcx+8]               ; pi
        fmul    st(0), st(1)
        fmul    dword ptr [rcx+12]              ; six
        fcos
        fadd    dword ptr [rcx+20]              ; one
        fmul    dword ptr [rcx+24]              ; half
        fstp    dword ptr [rcx+28]              ; lerpS
        fmul    dword ptr [rcx+8]               ; * pi
        fmul    dword ptr [rcx+16]              ; * pointFour
        fcos
        fadd    dword ptr [rcx+20]
        fmul    dword ptr [rcx+24]
        fstp    dword ptr [rcx+32]              ; lerpT
        fldcw   word ptr [rsp+18]
        ret
swg_client_force_field ENDP

; void swg_client_bloom_blur_weights(float *args, unsigned controlWord)             args: rcx, controlWord: edx
; Bloom::setBlurConstants.  args: [0] sigma  [1] multiplier  [2] e  [3] pi  (floats), at +16 the pointer to the table of 16 x 4 floats
; the 17th constant, the sampling step, is the caller's.  The gaussian weights with the CRT pow core (fyl2x + the tail)
; their sum, and the normalisation by multiplier / sum, all in the registers of the x87 stack.
; scratch in the home area: +16 word new control word, +18 word saved word, +20 inverseTwoVariance, +24 norm, +28 index, +32 x
swg_client_bloom_blur_weights PROC
        mov     word ptr [rsp+16], dx
        fnstcw  word ptr [rsp+18]
        fldcw   word ptr [rsp+16]
        mov     r8, qword ptr [rcx+16]          ; table
        fld     dword ptr [rcx]                 ; sigma
        fld     st(0)
        fmul    st(0), st(1)
        fadd    st(0), st(0)
        fdivr   dword ptr [kOne]                ; 1 / (2 sigma^2)
        fstp    dword ptr [rsp+20]
        fld     dword ptr [rcx+12]              ; pi
        fadd    st(0), st(0)
        fsqrt
        fmul    st(0), st(1)
        fdivr   dword ptr [kOne]                ; 1 / (sigma sqrt(2 pi))
        fstp    dword ptr [rsp+24]
        fstp    st(0)
        xor     r10d, r10d
weightLoop:
        mov     dword ptr [rsp+28], r10d
        fild    dword ptr [rsp+28]
        fstp    dword ptr [rsp+32]
        fld     dword ptr [rcx+8]               ; e
        fld     dword ptr [rsp+32]
        fmul    dword ptr [rsp+32]
        fmul    dword ptr [rsp+20]
        fchs
        fxch    st(1)                           ; CRT pow(e, -(x * x / (2 sigma^2)))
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
        fmul    dword ptr [rsp+24]
        cmp     r10d, 0
        jne     notCentre
        fmul    dword ptr [kHalf]
notCentre:
        mov     eax, r10d
        shl     eax, 4
        add     rax, r8
        inc     r10d
        fst     dword ptr [rax]
        fst     dword ptr [rax+4]
        fst     dword ptr [rax+8]
        fstp    dword ptr [rax+12]
        cmp     r10d, 16
        jl      weightLoop
        fldz
        mov     rax, r8
        mov     r9d, 16
sumLoop:
        fld     dword ptr [rax]
        add     rax, 16
        dec     r9d
        fadd    st(0), st(0)
        faddp   st(1), st(0)
        jne     sumLoop
        fdivr   dword ptr [kOne]                ; 1 / sum
        mov     rax, r8
        mov     r9d, 16
scaleLoop:
        fld     st(0)
        add     rax, 16
        dec     r9d
        fmul    dword ptr [rax-16]
        fmul    dword ptr [rcx+4]               ; multiplier
        fst     dword ptr [rax-16]
        fst     dword ptr [rax-12]
        fst     dword ptr [rax-8]
        fstp    dword ptr [rax-4]
        jne     scaleLoop
        fstp    st(0)
        fldcw   word ptr [rsp+18]
        ret
swg_client_bloom_blur_weights ENDP

; float swg_client_negated_atan2(float st1, float st0, unsigned controlWord)        st1: xmm0, st0: xmm1, controlWord: r8d
; SpecialSupport::x87NegatedAtan2: fld st1; fld st0; fpatan; fchs; fstp dword
swg_client_negated_atan2 PROC
        movss   dword ptr [rsp+8], xmm0
        movss   dword ptr [rsp+16], xmm1
        mov     word ptr [rsp+26], r8w
        fnstcw  word ptr [rsp+24]
        fldcw   word ptr [rsp+26]
        fld     dword ptr [rsp+8]
        fld     dword ptr [rsp+16]
        fpatan
        fchs
        fstp    dword ptr [rsp+8]
        fldcw   word ptr [rsp+24]
        movss   xmm0, dword ptr [rsp+8]
        ret
swg_client_negated_atan2 ENDP

        END
