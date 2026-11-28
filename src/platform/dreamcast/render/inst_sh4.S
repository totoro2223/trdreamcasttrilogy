! Hand-written SH-4 for the per-instance numbers of the batcher (batcher.c):
! an instance's world matrix and its model-view matrix.
!
!   void dc_world_matrix(const MATRIX *m, float out[12]);
!   void dc_model_view(const float view[16], const float model[16],
!                      float out[16], float *scale);
!
! dc_world_matrix: M_WorldMatrix. MATRIX is twelve int64 (rows of four); each
! becomes (float)(int32)(v >> 16) * 65536 + (float)(v & 0xFFFF), times
! 1 / (1 << W2V_SHIFT) (W2V_SHIFT is 14), as Output_MatrixToFloat does.
!
! dc_model_view: M_ModelView. out[c][r] = sum over k of view[k][r] * model[c][k]
! (GL's layout, column first), and *scale = the length of model's first three
! entries. Uses only fr0-fr11, and leaves XMTRX alone.

    .text
    .align 2
    .global _dc_world_matrix
    .global _dc_model_view

_dc_world_matrix:
    mov.l   .Lc65536,r0
    lds     r0,fpul
    fsts    fpul,fr2
    mov.l   .Lkw2v,r0
    lds     r0,fpul
    fsts    fpul,fr3
    mov     #12,r3
1:  mov.l   @r4+,r1                 ! the low word
    mov.l   @r4+,r2                 ! the high word
    shll16  r2
    mov     r1,r6
    shlr16  r6
    or      r6,r2                   ! (int32)(v >> 16)
    extu.w  r1,r1                   ! v & 0xFFFF
    lds     r2,fpul
    float   fpul,fr0
    fmul    fr2,fr0
    lds     r1,fpul
    float   fpul,fr1
    fadd    fr1,fr0
    fmul    fr3,fr0
    fmov.s  fr0,@r5
    add     #4,r5
    dt      r3
    bf      1b
    rts
    nop

! dc_fill_matrix: Output_FillMatrix (render/../output/utils.c). The same
! numbers as dc_world_matrix, laid out as GL's columns: out[c][r] for the
! three rows, the fourth row 0 0 0 1.
!   void dc_fill_matrix(const MATRIX *m, float out[16]);
    .global _dc_fill_matrix
_dc_fill_matrix:
    mov.l   .Lc65536,r0
    lds     r0,fpul
    fsts    fpul,fr2
    mov.l   .Lkw2v,r0
    lds     r0,fpul
    fsts    fpul,fr3
    mov     r5,r7                   ! the row's first column
    mov     #3,r3
2:  mov     r7,r5
    mov     #4,r0
1:  mov.l   @r4+,r1                 ! the low word
    mov.l   @r4+,r2                 ! the high word
    shll16  r2
    mov     r1,r6
    shlr16  r6
    or      r6,r2                   ! (int32)(v >> 16)
    extu.w  r1,r1                   ! v & 0xFFFF
    lds     r2,fpul
    float   fpul,fr0
    fmul    fr2,fr0
    lds     r1,fpul
    float   fpul,fr1
    fadd    fr1,fr0
    fmul    fr3,fr0
    fmov.s  fr0,@r5
    dt      r0
    bf/s    1b
    add     #16,r5                  ! the next column
    dt      r3
    bf/s    2b
    add     #4,r7                   ! the next row
    ! r7 is on out + 12: the fourth row.
    fldi0   fr0
    fldi1   fr1
    fmov.s  fr0,@r7
    add     #16,r7
    fmov.s  fr0,@r7
    add     #16,r7
    fmov.s  fr0,@r7
    add     #16,r7
    rts
    fmov.s  fr1,@r7

_dc_model_view:
    mov     r5,r1
    fmov.s  @r1+,fr1
    fmov.s  @r1+,fr2
    fmov.s  @r1+,fr3
    fmul    fr1,fr1                 ! as the C does it: x*x, then fused y*y, z*z
    fmov    fr2,fr0
    fmac    fr0,fr2,fr1
    fmov    fr3,fr0
    fmac    fr0,fr3,fr1
    fsqrt   fr1
    fmov.s  fr1,@r7
    mov     #0,r2                   ! r: the byte offset of the row
2:  mov     r4,r1
    add     r2,r1                   ! &view[0][r]
    fmov.s  @r1,fr4
    add     #16,r1
    fmov.s  @r1,fr5
    add     #16,r1
    fmov.s  @r1,fr6
    add     #16,r1
    fmov.s  @r1,fr7
    mov     r5,r1                   ! the model's columns
    mov     r6,r3
    add     r2,r3                   ! &out[0][r]
    mov     #4,r7
3:  fmov.s  @r1+,fr8
    fmov.s  @r1+,fr9
    fmov.s  @r1+,fr10
    fmov.s  @r1+,fr11
    fmov    fr4,fr1                 ! the C's order: a0*b0, then fused a1*b1,
    fmul    fr8,fr1                 ! a2*b2, a3*b3
    fmov    fr5,fr0
    fmac    fr0,fr9,fr1
    fmov    fr6,fr0
    fmac    fr0,fr10,fr1
    fmov    fr7,fr0
    fmac    fr0,fr11,fr1
    fmov.s  fr1,@r3
    add     #16,r3
    dt      r7
    bf      3b
    add     #4,r2
    mov     #16,r0
    cmp/eq  r2,r0
    bf      2b
    rts
    nop

    .align 2
.Lc65536:
    .long   0x47800000
.Lkw2v:
    .long   0x38800000

! void dc_light_dir(const float *mv, const float *v, const float *k, float *out)
! void dc_light_dir_n(...)    the same, but v is scaled to length 1 first
!                             (when it has any length)
! void dc_light_dir_div(...)  the same as dc_light_dir, but divides by *k
!
! A light's direction from the view space into the object's: out[c] is the
! dot product of row c of the matrix (mv[c][0..2], rows of four floats) and v,
! times *k (batcher.c, M_ReadInstanceLight).
    .global _dc_light_dir
    .global _dc_light_dir_n
    .global _dc_light_dir_div
    .align 2
_dc_light_dir:
    bra     ld_common
    mov     #0,r3
_dc_light_dir_n:
    bra     ld_common
    mov     #1,r3
_dc_light_dir_div:
    mov     #2,r3
ld_common:
    mov     r5,r1
    fmov.s  @r1+,fr4
    fmov.s  @r1+,fr5
    fmov.s  @r1+,fr6
    mov     r3,r0
    cmp/eq  #1,r0
    bf      2f
    fmov    fr4,fr11
    fmul    fr4,fr11                ! x*x, then fused y*y and z*z: the C's way
    fmov    fr5,fr0
    fmac    fr0,fr5,fr11
    fmov    fr6,fr0
    fmac    fr0,fr6,fr11            ! fr11 = the length squared
    fldi0   fr7
    fcmp/gt fr7,fr11
    bf      2f
    fsrra   fr11
    fmul    fr11,fr4
    fmul    fr11,fr5
    fmul    fr11,fr6
2:  fmov.s  @r6,fr7
    mov     #3,r2
3:  fmov.s  @r4+,fr8
    fmov.s  @r4+,fr9
    fmov.s  @r4+,fr10
    add     #4,r4
    fmov    fr8,fr11
    fmul    fr4,fr11                ! m0*v0, then fused m1*v1 and m2*v2
    fmov    fr9,fr0
    fmac    fr0,fr5,fr11
    fmov    fr10,fr0
    fmac    fr0,fr6,fr11
    mov     r3,r0
    cmp/eq  #2,r0
    bf      4f
    fdiv    fr7,fr11
    bra     5f
    nop
4:  fmul    fr7,fr11
5:  fmov.s  fr11,@r7
    add     #4,r7
    dt      r2
    bf      3b
    rts
    nop

! void dc_room_sphere(const float world[12], const float bounds[6], float out[4]);
!
! An instance's bounding sphere in the world (batcher.c, M_PrepareRoomLights):
! out[0..2] the middle of the box (lo, hi) taken through the world matrix (rows
! of four), out[3] the radius, sqrt(half squared * the matrix's x scale squared).
    .global _dc_room_sphere
    .align 2
_dc_room_sphere:
    mov     r5,r1
    fmov.s  @r1+,fr0
    fmov.s  @r1+,fr1
    fmov.s  @r1+,fr2
    fmov.s  @r1+,fr4
    fmov.s  @r1+,fr5
    fmov.s  @r1+,fr6
    mov.l   .Lhalf2,r0
    lds     r0,fpul
    fsts    fpul,fr7
    fsub    fr0,fr4
    fsub    fr1,fr5
    fsub    fr2,fr6
    fmul    fr7,fr4
    fmul    fr7,fr5
    fmul    fr7,fr6
    fadd    fr4,fr0
    fadd    fr5,fr1
    fadd    fr6,fr2
    fmul    fr4,fr4
    fmul    fr5,fr5
    fmul    fr6,fr6
    fadd    fr5,fr4
    fadd    fr6,fr4                 ! half squared
    fldi1   fr3
    mov     r4,r1
    mov     #3,r2
1:  fmov.s  @r1+,fr8
    fmov.s  @r1+,fr9
    fmov.s  @r1+,fr10
    fmov.s  @r1+,fr11
    fipr    fv0,fv8
    fmov.s  fr11,@r6
    add     #4,r6
    dt      r2
    bf      1b
    mov     r4,r1
    fmov.s  @r1,fr8
    add     #16,r1
    fmov.s  @r1,fr9
    add     #16,r1
    fmov.s  @r1,fr10
    fldi0   fr11
    fipr    fv8,fv8                 ! the x scale squared
    fmul    fr11,fr4
    fsqrt   fr4
    fmov.s  fr4,@r6
    rts
    nop
    .align 2
.Lhalf2:
    .long   0x3F000000

! void dc_scan_vertices(const OUTPUT_MESH_VERTEX *v, int32_t n, int32_t *out);
!
! What a mesh's vertices say as a whole (batcher.c, MeshBatcher_AddMesh), n at
! least 1. In: out[10] a mask, out[11] the value its flags must show for
! "plain". Out (words): 0 the flags ANDed  1 the flags ORed  2 1 if every colour
! is white (all four bytes 255)  3 1 if (flags & mask) == value for every vertex
! 4-6 unused  7-9 hi... as laid out: 4 lo x  5 lo y  6 lo z  7 hi x  8 hi y
! 9 hi z (whole units). The vertex is 28 bytes: colour at 4, x y z at 8 10 12
! (int16), flags at 22 (uint16).
    .global _dc_scan_vertices
    .align 2
_dc_scan_vertices:
    mov.w   @(8,r4),r0
    mov.l   r0,@(16,r6)
    mov.l   r0,@(28,r6)
    mov.w   @(10,r4),r0
    mov.l   r0,@(20,r6)
    mov.l   r0,@(32,r6)
    mov.w   @(12,r4),r0
    mov.l   r0,@(24,r6)
    mov.l   r0,@(36,r6)
    mov     #-1,r0
    extu.w  r0,r0
    mov.l   r0,@(0,r6)
    mov     #0,r0
    mov.l   r0,@(4,r6)
    mov     #1,r0
    mov.l   r0,@(8,r6)
    mov.l   r0,@(12,r6)
    .macro BND p, lo, hi
    mov.w   @(\p,r4),r0
    mov.l   @(\lo,r6),r2
    cmp/gt  r0,r2
    bf      1f
    mov.l   r0,@(\lo,r6)
1:  mov.l   @(\hi,r6),r2
    cmp/gt  r2,r0
    bf      1f
    mov.l   r0,@(\hi,r6)
1:
    .endm
sv_loop:
    mov.w   @(22,r4),r0
    extu.w  r0,r1
    mov.l   @(0,r6),r2
    and     r1,r2
    mov.l   r2,@(0,r6)
    mov.l   @(4,r6),r2
    or      r1,r2
    mov.l   r2,@(4,r6)
    mov.l   @(40,r6),r2
    and     r1,r2
    mov.l   @(44,r6),r3
    cmp/eq  r3,r2
    movt    r2
    mov.l   @(12,r6),r3
    and     r2,r3
    mov.l   r3,@(12,r6)
    mov.l   @(4,r4),r2
    add     #1,r2
    tst     r2,r2
    movt    r2
    mov.l   @(8,r6),r3
    and     r2,r3
    mov.l   r3,@(8,r6)
    BND     8, 16, 28
    BND     10, 20, 32
    BND     12, 24, 36
    add     #28,r4
    dt      r5
    bf      sv_loop
    rts
    nop

! void dc_room_lights(const DC_ROOM_LIGHTS *c);   batcher.c M_PrepareRoomLights
!
! The room's dynamic lights that reach an instance's bounding sphere, as the
! C loop: a LUM light (kind 0) becomes an M_POINT_LIGHT (pos, radius^2,
! 2^shade, 1 / 2^(2 falloff - shade), its radius 2^falloff); an RGB light
! (kind 1) an M_RGB_LIGHT (pos, radius = falloff / 2, 1 / radius, colour)
! when its radius is 1 or more. At most 32 of each; the loop stops at 32 LUM.
! M_Exp2 is worked out here for a whole power from -30 to 30 (the float's
! bits, exact as the C's), else the C's own M_Exp2 (its argument in fr5).
! c: 0 the DC_UNIFORM_LIGHTS  4 the sphere's centre (x y z)  16 its radius
!    20 the M_POINT_LIGHTs  24 &num_lights  28 the M_RGB_LIGHTs  32 &num_rgb
! DC_UNIFORM_LIGHT (48 bytes): 0 pos  16 colour  32 shade  36 falloff
! 40 kind (a float). M_POINT_LIGHT 24 bytes, M_RGB_LIGHT 32 (pos, radius,
! 1 / radius, colour).

! 2^fr5 into fr0. Clobbers r0-r7, fr0-fr11 (the C on the slow path).
    .macro EXP2
    ftrc    fr5,fpul
    sts     fpul,r1
    float   fpul,fr0
    fcmp/eq fr5,fr0
    bf      71f
    mov     #-30,r2
    cmp/ge  r2,r1
    bf      71f
    mov     #30,r2
    cmp/gt  r2,r1
    bt      71f
    mov     r1,r2
    add     #127,r2
    shll16  r2
    shll2   r2
    shll2   r2
    shll2   r2
    shll    r2                      ! (127 + i) << 23
    lds     r2,fpul
    bra     72f
    fsts    fpul,fr0
71: mov.l   .Lrl_exp2,r1
    jsr     @r1
    nop
72:
    .endm

! The squared distance from the light at r9 to the centre (fr12-fr14) into
! fr1.
    .macro DIST
    fmov.s  @r9,fr1
    fsub    fr12,fr1
    fmul    fr1,fr1
    mov     r9,r1
    add     #4,r1
    fmov.s  @r1+,fr2
    fsub    fr13,fr2
    fmul    fr2,fr2
    fmov.s  @r1,fr3
    fsub    fr14,fr3
    fmul    fr3,fr3
    fadd    fr2,fr1
    fadd    fr3,fr1
    .endm

    .global _dc_room_lights
    .align 2
_dc_room_lights:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    fmov.s  fr12,@-r15
    fmov.s  fr13,@-r15
    fmov.s  fr14,@-r15
    fmov.s  fr15,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @r9,r10                 ! how many lights
    add     #16,r9                  ! the first
    mov.l   @(24,r8),r1
    mov.l   @r1,r11                 ! num_lights
    mov.l   @(32,r8),r1
    mov.l   @r1,r12                 ! num_rgb
    mov     r8,r1
    add     #4,r1
    fmov.s  @r1+,fr12
    fmov.s  @r1+,fr13
    fmov.s  @r1+,fr14
    fmov.s  @r1+,fr15               ! the sphere's radius
    mov     #0,r13
rl_loop:
    cmp/ge  r10,r13
    bt      rl_done
    mov     #32,r0
    cmp/ge  r0,r11
    bt      rl_done
    mov     r9,r1
    add     #40,r1
    fmov.s  @r1,fr0                 ! kind
    fldi1   fr1
    fcmp/eq fr1,fr0
    bt      rl_rgb
    fldi0   fr1
    fcmp/eq fr1,fr0
    bf      rl_next
    mov     r9,r1                   ! LUM
    add     #36,r1
    fmov.s  @r1,fr5
    EXP2                            ! the radius
    DIST
    fmov    fr0,fr4
    fadd    fr15,fr4
    fmul    fr4,fr4                 ! reach^2
    fcmp/gt fr4,fr1
    bt      rl_next
    mov     r11,r14                 ! 24 n: 16 n + 8 n
    shll2   r14
    shll2   r14
    mov     r11,r1
    shll2   r1
    shll    r1                      ! 8 n
    add     r1,r14
    mov.l   @(20,r8),r1
    add     r1,r14                  ! the M_POINT_LIGHT
    mov.l   @r9,r1
    mov.l   r1,@r14
    mov.l   @(4,r9),r1
    mov.l   r1,@(4,r14)
    mov.l   @(8,r9),r1
    mov.l   r1,@(8,r14)
    fmul    fr0,fr0
    mov     r14,r1
    add     #12,r1
    fmov.s  fr0,@r1                 ! radius^2
    mov     r9,r1
    add     #32,r1
    fmov.s  @r1,fr5
    EXP2
    mov     r14,r1
    add     #16,r1
    fmov.s  fr0,@r1                 ! 2^shade
    mov     r9,r1
    add     #36,r1
    fmov.s  @r1,fr5
    fadd    fr5,fr5
    add     #-4,r1
    fmov.s  @r1,fr1
    fsub    fr1,fr5                 ! 2 falloff - shade
    EXP2
    fldi1   fr1
    fdiv    fr0,fr1
    mov     r14,r1
    add     #20,r1
    fmov.s  fr1,@r1
    bra     rl_next
    add     #1,r11
rl_rgb:
    mov     r9,r1
    add     #36,r1
    fmov.s  @r1,fr0
    mov.l   .Lrl_half,r1
    lds     r1,fpul
    fsts    fpul,fr1
    fmul    fr1,fr0                 ! the radius
    fldi1   fr1
    fcmp/gt fr0,fr1
    bt      rl_next
    mov     #32,r0
    cmp/ge  r0,r12
    bt      rl_next
    DIST
    fmov    fr0,fr4
    fadd    fr15,fr4
    fmul    fr4,fr4
    fcmp/gt fr4,fr1
    bt      rl_next
    mov     r12,r14
    shll2   r14
    shll2   r14
    shll    r14                     ! 32 n
    mov.l   @(28,r8),r1
    add     r1,r14                  ! the M_RGB_LIGHT
    mov.l   @r9,r1
    mov.l   r1,@r14
    mov.l   @(4,r9),r1
    mov.l   r1,@(4,r14)
    mov.l   @(8,r9),r1
    mov.l   r1,@(8,r14)
    mov     r14,r1
    add     #12,r1
    fmov.s  fr0,@r1                 ! radius
    fldi1   fr1
    fdiv    fr0,fr1
    add     #4,r1
    fmov.s  fr1,@r1                 ! 1 / radius
    mov.l   @(16,r9),r1
    mov.l   r1,@(20,r14)
    mov.l   @(20,r9),r1
    mov.l   r1,@(24,r14)
    mov.l   @(24,r9),r1
    mov.l   r1,@(28,r14)
    add     #1,r12
rl_next:
    add     #48,r9
    bra     rl_loop
    add     #1,r13
rl_done:
    mov.l   @(24,r8),r1
    mov.l   r11,@r1
    mov.l   @(32,r8),r1
    mov.l   r12,@r1
    fmov.s  @r15+,fr15
    fmov.s  @r15+,fr14
    fmov.s  @r15+,fr13
    fmov.s  @r15+,fr12
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Lrl_exp2:
    .long   _DC_Batcher_Exp2
.Lrl_half:
    .long   0x3F000000

! void dc_nat_water(const DC_NAT_WATER *w);   batcher.c M_NatWater
!
! A baked batch's water vertices for this frame, as the PSX does them: each
! one's own colour plus its lane's value (m_WaterTab), each byte held to
! 0..255, then M_Colour (times the tint and the curve, in 8.8, saturated).
! Vertices whose place is 0xFF have no water and are left alone.
! w: 0 the batch's first vertex (OUTPUT_MESH_VERTEX, 28 bytes, colour r g b a
!    at 4)  4 their places (bytes)  8 the batch's buffer (M_XVERT, argb at
!    24)  12 how many  16 the water's table (int32)  20 ka  24 kr  28 kg
!    32 kb

! A byte (r1) plus the lane's value (r2) held to 0..255, times \k (r4..r7
! loaded), >> 8, saturated, into r0.
    .macro WCH k
    add     r2,r1
    cmp/pz  r1
    bt      21f
    mov     #0,r1
21: mov.l   .Lnw_255,r0
    cmp/gt  r0,r1
    bf      22f
    mov     r0,r1
22: mul.l   \k,r1
    sts     macl,r1
    shlr8   r1
    mov     r1,r0
    shlr8   r0
    neg     r0,r0
    or      r1,r0
    extu.b  r0,r0                   ! M_Sat8
    .endm

    .global _dc_nat_water
    .align 2
_dc_nat_water:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    mov.l   @r4,r8                  ! vertices
    mov.l   @(4,r4),r9              ! places
    mov.l   @(8,r4),r10             ! buffer
    mov.l   @(12,r4),r11            ! count
    mov.l   @(16,r4),r12            ! the table
    mov.l   @(20,r4),r13            ! ka
    mov.l   @(24,r4),r5             ! kr
    mov.l   @(28,r4),r6             ! kg
    mov.l   @(32,r4),r7             ! kb
    tst     r11,r11
    bt      nw_done
nw_loop:
    mov.b   @r9+,r0
    extu.b  r0,r0
    mov.l   .Lnw_ff,r1
    cmp/eq  r1,r0                   ! 0xFF: no water on it
    bt      nw_next
    shll2   r0
    mov.l   @(r0,r12),r2            ! the lane's value
    mov     r8,r3
    add     #4,r3                   ! the colour
    mov.b   @(3,r3),r0
    extu.b  r0,r1                   ! a
    mul.l   r13,r1
    sts     macl,r1
    shlr8   r1
    mov     r1,r0
    shlr8   r0
    neg     r0,r0
    or      r1,r0
    extu.b  r0,r14
    shll16  r14
    shll8   r14                     ! alpha, in place
    mov.b   @r3,r0
    extu.b  r0,r1
    WCH     r5
    shll16  r0
    or      r0,r14
    mov.b   @(1,r3),r0
    extu.b  r0,r1
    WCH     r6
    shll8   r0
    or      r0,r14
    mov.b   @(2,r3),r0
    extu.b  r0,r1
    WCH     r7
    or      r0,r14
    mov     r10,r0
    add     #24,r0
    mov.l   r14,@r0
nw_next:
    add     #28,r8
    dt      r11
    bf/s    nw_loop
    add     #32,r10
nw_done:
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Lnw_255:
    .long   255
.Lnw_ff:
    .long   255

! void dc_tr3_light(const DC_TR3_LIGHT *b);   batcher.c M_ReadInstanceLight, TR3
!
! TR3's object light for an instance: the ambient copied, and for an object
! lit by the room the three lights with any colour, each one's direction
! taken into the object's space (dc_light_dir_n: to length 1, over 1 << 14),
! its colour copied, the brightest also as l (away from it, times 1 << 14,
! as TR1 and TR2's vector) for the cel shading.
! b: 0 the OUTPUT_LIGHT_INFO  4 the M_INSTANCE_LIGHT  8 the model-view
!    12 1: lit by the room's object light (else the ambient only)
! OUTPUT_LIGHT_INFO: 20 tr3_ambient  32 tr3_light_color[3]  68 dir_view[3]
!   (int32).  M_INSTANCE_LIGHT: 0 l  16 has_direction  24 tr3_ambient
!   36 tr3_count  40 tr3_dir[3]  76 tr3_color[3]
! Frame: 0 v (3 floats)  12 k  16 best  20 sum
    .global _dc_tr3_light
    .align 2
_dc_tr3_light:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    sts.l   pr,@-r15
    add     #-24,r15
    mov.l   @r4,r8                  ! info
    mov.l   @(4,r4),r9              ! out
    mov.l   @(8,r4),r10             ! mv
    mov.l   @(12,r4),r0
    mov.l   @(20,r8),r1             ! the ambient
    mov.l   r1,@(24,r9)
    mov.l   @(24,r8),r1
    mov.l   r1,@(28,r9)
    mov.l   @(28,r8),r1
    mov.l   r1,@(32,r9)
    tst     r0,r0
    bt      tl_done
    mov.l   .Ltl_k,r1
    mov.l   r1,@(12,r15)            ! 1 / (1 << 14)
    mov     #0,r1
    mov.l   r1,@(16,r15)            ! best: 0.0
    mov     #0,r11                  ! the light
tl_loop:
    mov     r11,r12
    shll2   r12
    mov     r12,r0
    add     r12,r12
    add     r0,r12                  ! 12 i
    mov     r8,r1
    add     #32,r1
    add     r12,r1                  ! its colour
    fmov.s  @r1+,fr0
    fmov.s  @r1+,fr1
    fmov.s  @r1,fr2
    fadd    fr1,fr0
    fadd    fr2,fr0                 ! sum
    fldi0   fr1
    fcmp/gt fr1,fr0
    bf      tl_next
    mov     r15,r1
    add     #20,r1
    fmov.s  fr0,@r1                 ! the sum
    mov     r8,r1
    add     #68,r1
    add     r12,r1                  ! its direction (int32)
    mov.l   @r1+,r0
    lds     r0,fpul
    float   fpul,fr0
    fmov.s  fr0,@r15
    mov.l   @r1+,r0
    lds     r0,fpul
    float   fpul,fr0
    mov     r15,r2
    add     #4,r2
    fmov.s  fr0,@r2
    mov.l   @r1,r0
    lds     r0,fpul
    float   fpul,fr0
    add     #4,r2
    fmov.s  fr0,@r2
    mov.l   @(36,r9),r0             ! where it goes: tr3_dir[count]
    mov     r0,r2
    shll2   r2
    mov     r2,r3
    add     r2,r2
    add     r3,r2
    mov     r9,r7
    add     #40,r7
    add     r2,r7
    mov     r10,r4
    mov     r15,r5
    mov     r15,r6
    add     #12,r6
    mov.l   .Ltl_dir,r1
    jsr     @r1
    nop
    mov.l   @(36,r9),r0             ! its colour: tr3_color[count]
    mov     r0,r2
    shll2   r2
    mov     r2,r3
    add     r2,r2
    add     r3,r2
    mov     r9,r3
    add     #76,r3
    add     r2,r3
    mov     r8,r1
    add     #32,r1
    add     r12,r1
    mov.l   @r1,r0
    mov.l   r0,@r3
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r3)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r3)
    mov     r15,r1
    add     #20,r1
    fmov.s  @r1,fr0                 ! the sum
    add     #-4,r1
    fmov.s  @r1,fr1                 ! the best
    fcmp/gt fr1,fr0
    bf      1f
    fmov.s  fr0,@r1                 ! the brightest yet: also as l
    mov     r9,r3
    add     #40,r3
    add     r2,r3                   ! its direction
    mov.l   .Ltl_16k,r0
    lds     r0,fpul
    fsts    fpul,fr3
    fmov.s  @r3+,fr0
    fneg    fr0
    fmul    fr3,fr0
    fmov.s  fr0,@r9
    fmov.s  @r3+,fr0
    fneg    fr0
    fmul    fr3,fr0
    mov     r9,r0
    add     #4,r0
    fmov.s  fr0,@r0
    fmov.s  @r3,fr0
    fneg    fr0
    fmul    fr3,fr0
    add     #4,r0
    fmov.s  fr0,@r0
    mov     r9,r1
    add     #16,r1
    mov     #1,r0
    mov.b   r0,@r1                  ! has_direction
1:  mov.l   @(36,r9),r0
    add     #1,r0
    mov.l   r0,@(36,r9)             ! tr3_count
tl_next:
    add     #1,r11
    mov     r11,r0
    cmp/eq  #3,r0
    bf      tl_loop
tl_done:
    add     #24,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Ltl_k:
    .long   0x38800000
.Ltl_16k:
    .long   0x46800000
.Ltl_dir:
    .long   _dc_light_dir_n

! dc_obj_key: M_ObjKey's hash (batcher.c), FNV-1a over the nine ints the C
! makes, then the light's floats with their low bits dropped (bits >> shift):
! the adder, l, and for TR3 the doubling, the ambient and each light's
! direction and colour by turns.
!   uint32_t dc_obj_key(const uint32_t ints[9], const M_INSTANCE_LIGHT *il,
!                       int32_t shift);
! M_INSTANCE_LIGHT: 0 l[3], 12 adder, 17 tr3 (bool), 20 tr3_double,
! 24 tr3_ambient[3], 36 tr3_count, 40 tr3_dir[3][3], 76 tr3_color[3][3].
    .macro OKH
    shld    r6,r2
    xor     r2,r0
    mul.l   r1,r0
    sts     macl,r0
    .endm
    .macro OKF off
    mov.l   @(\off,r5),r2
    OKH
    .endm

    .align 2
    .global _dc_obj_key
_dc_obj_key:
    mov.l   .Lokb,r0
    mov.l   .Lokp,r1
    neg     r6,r6                   ! shld right
    mov     #9,r3
1:  mov.l   @r4+,r2
    xor     r2,r0
    mul.l   r1,r0
    dt      r3
    bf/s    1b
    sts     macl,r0
    OKF     12
    OKF     0
    OKF     4
    OKF     8
    mov     r5,r2
    add     #17,r2
    mov.b   @r2,r2
    tst     r2,r2
    bt      9f
    OKF     20
    OKF     24
    OKF     28
    OKF     32
    mov.l   @(36,r5),r3
    cmp/pl  r3
    bf      9f
    mov     r5,r4
    add     #40,r4                  ! the directions
    mov     r5,r7
    add     #76,r7                  ! the colours
2:  mov.l   @r4+,r2
    OKH
    mov.l   @r7+,r2
    OKH
    mov.l   @r4+,r2
    OKH
    mov.l   @r7+,r2
    OKH
    mov.l   @r4+,r2
    OKH
    mov.l   @r7+,r2
    OKH
    dt      r3
    bf      2b
9:  rts
    or      #1,r0

    .align 2
.Lokb:
    .long   2166136261
.Lokp:
    .long   16777619

! void dc_occ_add(const M_OCC_ADD *b);   batcher.c DC_MeshBatcher_OcclAddRoom
! The room's painting vertices through XMTRX (loaded by the C) to cells and
! 1 / z, with the window's side bits (16: too near); then its triangles that
! face the camera and are not wholly to one side painted (M_OccTri): each
! cell whose centre a triangle covers keeps the larger of its 1 / z and the
! face's, the plane's value at the cell less half a cell's fall, no less than
! the face's farthest corner. The C is built without fmac contraction, so the
! two round alike.
! Block: 0 pos (float[3]) 4 vertices 8 tris (uint16 by threes) 12 triangles
! 16 pts (float[3]) 20 outs (uint8) 24 28 32 36 the window (cells: left top
! right bottom) 40 44 48 52 the clip (cells, ints) 56 kx 60 ky 64 bx 68 by
! 72 the buffer (float[24][32]) 76 the near z.
! Frame (r14): 0 y1.
    .text
    .align 2
    .global _dc_occ_add
_dc_occ_add:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    fmov.s  fr12,@-r15
    fmov.s  fr13,@-r15
    fmov.s  fr14,@-r15
    fmov.s  fr15,@-r15
    add     #-8,r15
    mov     r15,r14
    mov     r4,r8
    ! fr4 near, fr5 kx, fr6 ky, fr7 bx, fr8 by, fr9 left, fr10 top,
    ! fr11 right, fr3 bottom.
    mov     #76,r0
    fmov.s  @(r0,r8),fr4
    mov     #56,r0
    fmov.s  @(r0,r8),fr5
    add     #4,r0
    fmov.s  @(r0,r8),fr6
    add     #4,r0
    fmov.s  @(r0,r8),fr7
    add     #4,r0
    fmov.s  @(r0,r8),fr8
    mov     #24,r0
    fmov.s  @(r0,r8),fr9
    add     #4,r0
    fmov.s  @(r0,r8),fr10
    add     #4,r0
    fmov.s  @(r0,r8),fr11
    mov     #36,r0
    fmov.s  @(r0,r8),fr3
    mov.l   @(0,r8),r1
    mov.l   @(4,r8),r2
    mov.l   @(16,r8),r3
    mov.l   @(20,r8),r5
    cmp/pl  r2
    bf      oa_tris
oa_vert:
    fmov.s  @r1+,fr12
    fmov.s  @r1+,fr13
    fmov.s  @r1+,fr14
    fldi1   fr15
    ftrv    xmtrx,fv12
    fcmp/gt fr14,fr4                ! nearer than the near z
    bf      1f
    mov     #16,r0
    mov.b   r0,@r5
    add     #12,r3
    bra     2f
    add     #1,r5
1:  fldi1   fr0
    fdiv    fr14,fr0                ! w
    fmul    fr0,fr12
    fmul    fr5,fr12
    fmov    fr7,fr1
    fadd    fr12,fr1                ! x = bx + xv * w * kx
    fmul    fr0,fr13
    fmul    fr6,fr13
    fmov    fr8,fr2
    fadd    fr13,fr2                ! y
    fmov.s  fr1,@r3
    add     #4,r3
    fmov.s  fr2,@r3
    add     #4,r3
    fmov.s  fr0,@r3
    add     #4,r3
    fcmp/gt fr1,fr9                 ! x < left
    movt    r6
    fcmp/gt fr11,fr1                ! x > right
    movt    r7
    shll    r7
    or      r7,r6
    fcmp/gt fr2,fr10                ! y < top
    movt    r7
    shll2   r7
    or      r7,r6
    fcmp/gt fr3,fr2                 ! y > bottom
    movt    r7
    shll2   r7
    shll    r7
    or      r7,r6
    mov.b   r6,@r5
    add     #1,r5
2:  dt      r2
    bf      oa_vert
oa_tris:
    mov.l   @(8,r8),r9
    mov.l   @(12,r8),r10
    mov.l   @(16,r8),r11
    mov.l   @(20,r8),r12
    mov     #72,r0
    mov.l   @(r0,r8),r13
oa_tri:
    cmp/pl  r10
    bt      1f
    bra     oa_end
    nop
1:  mov.w   @r9,r0
    extu.w  r0,r0
    mov     r0,r4
    mov.b   @(r0,r12),r1
    mov.w   @(2,r9),r0
    extu.w  r0,r0
    mov     r0,r5
    mov.b   @(r0,r12),r2
    mov.w   @(4,r9),r0
    extu.w  r0,r0
    mov     r0,r6
    mov.b   @(r0,r12),r3
    mov     r1,r0
    or      r2,r0
    or      r3,r0
    tst     #16,r0
    bf      oa_next
    mov     r1,r0
    and     r2,r0
    and     r3,r0
    extu.b  r0,r0
    tst     r0,r0
    bf      oa_next
    ! The corners' points: index * 12.
    mov     r4,r0
    shll2   r4
    shll    r0
    shll2   r0
    add     r0,r4
    add     r11,r4
    mov     r5,r0
    shll2   r5
    shll    r0
    shll2   r0
    add     r0,r5
    add     r11,r5
    mov     r6,r0
    shll2   r6
    shll    r0
    shll2   r0
    add     r0,r6
    add     r11,r6
    ! Facing the camera: (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0) < 0.
    fmov.s  @r4,fr4
    fmov.s  @r5,fr5
    fmov.s  @r6,fr6
    mov     #4,r0
    fmov.s  @(r0,r4),fr1
    fmov.s  @(r0,r5),fr2
    fmov.s  @(r0,r6),fr3
    fmov    fr5,fr7
    fsub    fr4,fr7                 ! ex1
    fmov    fr2,fr8
    fsub    fr1,fr8                 ! ey1
    fmov    fr6,fr9
    fsub    fr4,fr9                 ! ex2
    fmov    fr3,fr10
    fsub    fr1,fr10                ! ey2
    fmov    fr7,fr11
    fmul    fr10,fr11
    fmov    fr9,fr0
    fmul    fr8,fr0
    fsub    fr0,fr11                ! the cross product, the det below
    fldi0   fr0
    fcmp/gt fr11,fr0
    bt      oa_paint
oa_next:
    add     #6,r9
    bra     oa_tri
    add     #-1,r10

    ! M_OccTri. fr1 fr2 fr3: the corners' y; fr4 fr5 fr6: their x;
    ! fr7 ex1, fr8 ey1, fr9 ex2, fr10 ey2, fr11 det (not 0 here).
oa_paint:
    fmov    fr3,fr0                 ! ymin = MIN(y0, MIN(y1, y2))
    fcmp/gt fr2,fr3
    bf      1f
    fmov    fr2,fr0
1:  fcmp/gt fr1,fr0
    bf      2f
    fmov    fr1,fr0
2:  fmov    fr3,fr12                ! ymax = MAX(y0, MAX(y1, y2))
    fcmp/gt fr3,fr2
    bf      3f
    fmov    fr2,fr12
3:  fcmp/gt fr12,fr1
    bf      4f
    fmov    fr1,fr12
4:  ftrc    fr0,fpul                ! y0 = MAX(clip top, ceil(ymin))
    sts     fpul,r1
    float   fpul,fr13
    fcmp/gt fr13,fr0
    movt    r0
    add     r0,r1
    mov.l   @(44,r8),r0
    cmp/gt  r1,r0
    bf      5f
    mov     r0,r1
5:  ftrc    fr12,fpul               ! y1 = MIN(clip bottom, floor(ymax))
    sts     fpul,r7
    float   fpul,fr13
    fcmp/gt fr12,fr13
    movt    r0
    sub     r0,r7
    mov.l   @(52,r8),r0
    cmp/gt  r0,r7
    bf      6f
    mov     r0,r7
6:  cmp/gt  r7,r1
    bt      oa_next
    mov.l   r7,@(0,r14)
    fldi1   fr0
    fdiv    fr11,fr0
    fmov    fr0,fr11                ! 1 / det
    mov     #8,r0
    fmov.s  @(r0,r4),fr12           ! w0
    fmov.s  @(r0,r5),fr13           ! w1
    fmov.s  @(r0,r6),fr14           ! w2
    fmov    fr14,fr15               ! w_far = MIN(w0, MIN(w1, w2))
    fcmp/gt fr13,fr14
    bf      1f
    fmov    fr13,fr15
1:  fcmp/gt fr12,fr15
    bf      2f
    fmov    fr12,fr15
2:  fmov.s  fr15,@-r15
    fsub    fr12,fr13               ! dw1
    fsub    fr12,fr14               ! dw2
    fmov    fr13,fr0
    fmul    fr10,fr0
    fmov    fr14,fr15
    fmul    fr8,fr15
    fsub    fr15,fr0
    fmul    fr11,fr0                ! gx
    fmov    fr14,fr15
    fmul    fr7,fr15
    fmul    fr9,fr13
    fsub    fr13,fr15
    fmul    fr11,fr15               ! gy
    fmov    fr0,fr13
    fabs    fr13
    fmov    fr15,fr14
    fabs    fr14
    fadd    fr14,fr13
    mov.l   .Loa_half,r2
    lds     r2,fpul
    fsts    fpul,fr14
    fmul    fr14,fr13               ! slack
    fmov    fr0,fr9                 ! w_base = w0 - gx * x0 - gy * y0 - slack
    fmul    fr4,fr9
    fsub    fr9,fr12
    fmov    fr15,fr9
    fmul    fr1,fr9
    fsub    fr9,fr12
    fsub    fr13,fr12
    fmov.s  fr0,@-r15
    fmov.s  fr15,@-r15              ! @r15 gy, 4 gx, 8 w_far
    mov     #4,r0                   ! the corners by y: a r4, b r5, c r6
    fmov.s  @(r0,r5),fr1
    fmov.s  @(r0,r4),fr2
    fcmp/gt fr1,fr2
    bf      1f
    mov     r4,r2
    mov     r5,r4
    mov     r2,r5
1:  fmov.s  @(r0,r6),fr1
    fmov.s  @(r0,r5),fr2
    fcmp/gt fr1,fr2
    bf      2f
    mov     r5,r2
    mov     r6,r5
    mov     r2,r6
    fmov.s  @(r0,r5),fr1
    fmov.s  @(r0,r4),fr2
    fcmp/gt fr1,fr2
    bf      2f
    mov     r4,r2
    mov     r5,r4
    mov     r2,r5
2:  fmov.s  @r4,fr4                 ! ax
    fmov.s  @(r0,r4),fr5            ! ay
    fmov.s  @r5,fr6                 ! bx
    fmov.s  @(r0,r5),fr7            ! by
    fmov.s  @r6,fr13                ! cx
    fmov.s  @(r0,r6),fr14           ! cy
    fmov    fr13,fr10
    fsub    fr4,fr10
    fmov    fr14,fr0
    fsub    fr5,fr0
    fdiv    fr0,fr10                ! s_ac
    fldi0   fr8
    fcmp/gt fr5,fr7
    bf      3f
    fmov    fr6,fr8
    fsub    fr4,fr8
    fmov    fr7,fr0
    fsub    fr5,fr0
    fdiv    fr0,fr8                 ! s_ab
3:  fldi0   fr3
    fcmp/gt fr7,fr14
    bf      4f
    fmov    fr13,fr3
    fsub    fr6,fr3
    fmov    fr14,fr0
    fsub    fr7,fr0
    fdiv    fr0,fr3                 ! s_bc
4:  fmov.s  @r15+,fr9               ! gy
    fmov.s  @r15+,fr15              ! gx
    fmov.s  @r15+,fr11              ! w_far
    lds     r1,fpul
    float   fpul,fr14               ! fy
    fmov    fr14,fr13
    fsub    fr5,fr13
    fmul    fr10,fr13
    fmov    fr4,fr0
    fadd    fr0,fr13                ! x_long = ax + (fy - ay) * s_ac
    fmov    fr9,fr0
    fmul    fr14,fr0
    fadd    fr0,fr12                ! w_row = w_base + gy * fy
    mov.l   @(0,r14),r7             ! y1
    mov     r1,r3
    shll2   r3
    shll2   r3
    shll2   r3
    shll    r3
    add     r13,r3                  ! the row
oa_row:
    fcmp/gt fr14,fr7                ! fy < by
    bf      1f
    fmov    fr14,fr1
    fsub    fr5,fr1
    fmul    fr8,fr1
    fmov    fr4,fr2
    bra     2f
    fadd    fr1,fr2
1:  fmov    fr14,fr1
    fsub    fr7,fr1
    fmul    fr3,fr1
    fmov    fr6,fr2
    fadd    fr1,fr2                 ! x_short
2:  fmov    fr2,fr0                 ! lo = MIN(x_long, x_short)
    fcmp/gt fr13,fr2
    bf      3f
    fmov    fr13,fr0
3:  fmov    fr2,fr1                 ! hi = MAX(x_long, x_short)
    fcmp/gt fr2,fr13
    bf      4f
    fmov    fr13,fr1
4:  ftrc    fr0,fpul                ! x0 = MAX(clip left, ceil(lo))
    sts     fpul,r2
    float   fpul,fr2
    fcmp/gt fr2,fr0
    movt    r0
    add     r0,r2
    mov.l   @(40,r8),r6
    cmp/gt  r2,r6
    bf      5f
    mov     r6,r2
5:  ftrc    fr1,fpul                ! x1 = MIN(clip right, floor(hi))
    sts     fpul,r4
    float   fpul,fr2
    fcmp/gt fr1,fr2
    movt    r0
    sub     r0,r4
    mov.l   @(48,r8),r6
    cmp/gt  r6,r4
    bf      6f
    mov     r6,r4
6:  cmp/gt  r4,r2
    bt      oa_rowend
    lds     r2,fpul
    float   fpul,fr0
    fmul    fr15,fr0
    fadd    fr12,fr0                ! cw = w_row + gx * x0
    sub     r2,r4
    add     #1,r4
    mov     r2,r5
    shll2   r5
    add     r3,r5
7:  fmov    fr11,fr1                ! MAX(cw, w_far)
    fcmp/gt fr11,fr0
    bf      8f
    fmov    fr0,fr1
8:  fmov.s  @r5,fr2
    fcmp/gt fr2,fr1
    bf      9f
    fmov.s  fr1,@r5
9:  add     #4,r5
    dt      r4
    bf/s    7b
    fadd    fr15,fr0
oa_rowend:
    fldi1   fr0
    fadd    fr0,fr14
    fadd    fr10,fr13
    fadd    fr9,fr12
    add     #64,r3
    add     #64,r3
    add     #1,r1
    cmp/gt  r7,r1
    bf      oa_row
    bra     oa_next
    nop
oa_end:
    add     #8,r15
    fmov.s  @r15+,fr15
    fmov.s  @r15+,fr14
    fmov.s  @r15+,fr13
    fmov.s  @r15+,fr12
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Loa_half:
    .long   0x3f000000

! void dc_ui_corners(const M_UI_CORNERS *b);   ui.c StageSprite / StageQuad
! The four corners of an interface sprite or quad (top left, top right,
! bottom left, bottom right) to the PowerVR's vertices: the rectangle's
! integer corners times the screen's scale, the depth worked out once, the
! texture's corners (sprites), and the colours packed to ARGB: a sprite's
! floats clamped to 0..1 and times 255 (M_PackF, its colours round the corners
! tl tr br bl), a quad's bytes as they are (M_Pack8).
! Block: 0 out (DC_PVR_VERTEX[4], 28 bytes each) 4 the rectangle (int32 x0
! y0 x1 y1) 8 the colours 12 mode (0 sprite, 1 quad) 16 sx 20 sy 24 z 28 u0
! 32 v0 36 u1 40 v1.
    .macro UIC_PACKF off
    mov     r7,r2
    add     #\off,r2
    mov     #0,r3
    mov     #4,r1                   ! r g b a: shifted in, a last on top
1:  fmov.s  @r2+,fr8
    fldi0   fr9
    fcmp/gt fr8,fr9                 ! below 0
    bf      2f
    bra     3f
    fmov    fr9,fr8
2:  fldi1   fr9
    fcmp/gt fr9,fr8                 ! past 1
    bf      3f
    fmov    fr9,fr8
3:  fmul    fr11,fr8
    ftrc    fr8,fpul
    sts     fpul,r0
    shll8   r3
    dt      r1
    bf/s    1b
    or      r0,r3
    ! r3 = r << 24 | g << 16 | b << 8 | a: to a r g b.
    mov     r3,r0
    shlr8   r0                      ! r g b
    shll16  r3
    shll8   r3                      ! a, on top
    or      r3,r0
    .endm

    .macro UIC_PACK8 off
    mov.l   @(\off,r7),r3           ! a b g r, the bytes r g b a
    mov.l   .Luic_ag,r1
    and     r3,r1                   ! a and g in place
    mov     r3,r0
    shll16  r0
    mov.l   .Luic_r,r2
    and     r2,r0                   ! r, to bits 16-23
    or      r0,r1
    mov     r3,r0
    shlr16  r0
    extu.b  r0,r0                   ! b, to the bottom
    or      r1,r0
    .endm

    .macro UIC_CORNER xr, yr, ur, vr, soff, qoff
    fmov.s  \xr,@r5
    add     #4,r5
    fmov.s  \yr,@r5
    add     #4,r5
    fmov.s  fr10,@r5
    add     #4,r5
    tst     r6,r6
    bf      4f
    fmov.s  \ur,@r5
    add     #4,r5
    fmov.s  \vr,@r5
    add     #4,r5
    UIC_PACKF \soff
    bra     5f
    nop
4:  add     #8,r5
    UIC_PACK8 \qoff
5:  mov.l   r0,@r5
    add     #8,r5
    .endm

    .text
    .align 2
    .global _dc_ui_corners
_dc_ui_corners:
    mov.l   @(0,r4),r5
    mov.l   @(4,r4),r1
    mov.l   @(8,r4),r7
    mov.l   @(12,r4),r6
    mov     r4,r0
    add     #16,r0
    fmov.s  @r0+,fr8                ! sx
    fmov.s  @r0+,fr9                ! sy
    fmov.s  @r0+,fr10               ! z
    fmov.s  @r0+,fr4                ! u0
    fmov.s  @r0+,fr5                ! v0
    fmov.s  @r0+,fr6                ! u1
    fmov.s  @r0+,fr7                ! v1
    mov.l   @r1,r2
    lds     r2,fpul
    float   fpul,fr0
    fmul    fr8,fr0                 ! x0
    mov.l   @(8,r1),r2
    lds     r2,fpul
    float   fpul,fr1
    fmul    fr8,fr1                 ! x1
    mov.l   @(4,r1),r2
    lds     r2,fpul
    float   fpul,fr2
    fmul    fr9,fr2                 ! y0
    mov.l   @(12,r1),r2
    lds     r2,fpul
    float   fpul,fr3
    fmul    fr9,fr3                 ! y1
    mov.l   .Luic_255,r2
    lds     r2,fpul
    fsts    fpul,fr11
    UIC_CORNER fr0, fr2, fr4, fr5, 0, 0
    UIC_CORNER fr1, fr2, fr6, fr5, 16, 4
    UIC_CORNER fr0, fr3, fr4, fr7, 48, 8
    UIC_CORNER fr1, fr3, fr6, fr7, 32, 12
    rts
    nop

    .align 2
.Luic_255:
    .long   0x437f0000
.Luic_ag:
    .long   0xff00ff00
.Luic_r:
    .long   0x00ff0000

! void dc_prep_light(const uint32_t *b);   render/batcher.c
! M_PrepareInstanceLight: the instance light cleared and its flags set (TR3,
! caustics, water scheme, the lighting curve's doubling), the room's lights,
! then the object's or its own light; past TR3 the C finishes.
! b: 0 out  4 g_TRVersion  8 inst->water_effect  12 needs: 1 room lights,
! 2 the object's light, 4 its own  16 the mesh has moving or glowing
! vertices  20 m_WaterDebug  24 the flat lighting curve
! 28 room lights (inst, bind, mv, out)  32 water scheme (inst, bind, mv, out)
! 36 M_ReadInstanceLight (inst, bind, mv, out)  40 past TR3 (same)
! 44 inst  48 bind  52 mv
! M_INSTANCE_LIGHT: 12 adder  16 has_direction  17 tr3  20 tr3_double
! 36 tr3_count  112 num_rgb  1140 has_room_lights  1968 caustics
! 1972 water_scheme
    .macro PL_CALL off
    mov.l   @(44,r8),r4
    mov.l   @(48,r8),r5
    mov.l   @(52,r8),r6
    mov.l   @r8,r7
    mov.l   @(\off,r8),r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_prep_light
_dc_prep_light:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9                  ! out
    mov     #0,r0
    mov.l   r0,@(12,r9)             ! adder 0.0
    mov     r9,r1
    add     #16,r1
    mov.b   r0,@r1                  ! has_direction
    mov     #112,r1
    add     r9,r1
    mov.l   r0,@r1                  ! num_rgb
    mov.w   .Lpl_room,r1
    add     r9,r1
    mov.b   r0,@r1                  ! has_room_lights
    mov.l   @(4,r8),r2              ! the game
    mov     r2,r0
    cmp/eq  #3,r0
    movt    r0
    mov     r9,r1
    add     #17,r1
    mov.b   r0,@r1                  ! tr3
    mov     #0,r3                   ! caustics: water 1, TR1-2, no debug 1
    mov.l   @(8,r8),r0
    cmp/eq  #1,r0
    bf      1f
    mov     #2,r1
    cmp/gt  r1,r2
    bt      1f
    mov.l   @(20,r8),r0
    cmp/eq  #1,r0
    bt      1f
    mov     #1,r3
1:  mov.w   .Lpl_caus,r1
    add     r9,r1
    mov.b   r3,@r1
    mov     #-1,r0
    mov.l   r0,@(4,r1)              ! water_scheme (1972)
    mov     r2,r0                   ! TR3, water 2 on, moving or glowing
    cmp/eq  #3,r0
    bf      2f
    mov.l   @(8,r8),r0
    mov     #2,r1
    cmp/ge  r1,r0
    bf      2f
    mov.l   @(16,r8),r0
    tst     r0,r0
    bt      2f
    PL_CALL 32
2:  mov     #0,r0
    mov.l   r0,@(36,r9)             ! tr3_count
    mov.l   @(24,r8),r0
    tst     r0,r0
    mov.l   .Lpl_two,r1
    bt      3f
    mov.l   .Lpl_one,r1
3:  mov.l   r1,@(20,r9)             ! tr3_double
    mov.l   @(12,r8),r0
    tst     #1,r0
    bt      4f
    PL_CALL 28
4:  mov.l   @(12,r8),r0
    tst     #6,r0
    bt      pl_out
    mov.l   @(4,r8),r0
    mov     #3,r1
    cmp/gt  r1,r0
    bt      5f
    PL_CALL 36
    bra     pl_out
    nop
5:  PL_CALL 40
pl_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lpl_one:
    .long   0x3F800000
.Lpl_two:
    .long   0x40000000
.Lpl_room:
    .short  1140
.Lpl_caus:
    .short  1968
    .align 2

! int32_t dc_room_hidden(const uint32_t *b);   rooms/draw.c M_RoomHidden
! Whether a room lies wholly behind the occlusion buffer: each portal facing
! away from the camera taken to view space (the room's matrix in floats once,
! each sum in the compiler's order: y times the second term, x and z fused
! in, then the translation), wholly behind the camera skipped, partly behind
! shows the room, the rest tested in the buffer. 2 when an entry of the
! matrix does not fit 32 bits, for the C to do.
! b: 0 room->portals  4 the matrix  8 the room  12 left  16 top  20 right
! 24 bottom  28 faces (room, portal)  32 DC_Occl_PortalHidden
! r8 b  r9 the portal  r10 portals left  r11 the matrix in floats yet
! r12 portals tested.  Frame: 0 f[3][4]  48 v[4][3]
    .text
    .align 2
    .global _dc_room_hidden
_dc_room_hidden:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    sts.l   pr,@-r15
    add     #-96,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov     #0,r12
    tst     r9,r9
    bt      rh_done
    mov.w   @r9,r10
    extu.w  r10,r10
    add     #2,r9                   ! the first portal (PORTAL aligns to 2)
    mov     #0,r11
    tst     r10,r10
    bt      rh_done
rh_loop:
    mov.l   @(8,r8),r4
    mov     r9,r5
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      rh_next
    tst     r11,r11
    bf      rh_have
    mov.l   @(4,r8),r1              ! the matrix to floats, 32-bit entries
    mov     r15,r2
    mov     #12,r3
1:  mov.l   @r1,r4                  ! low
    mov.l   @(4,r1),r5              ! high
    mov     r4,r6
    shll    r6
    subc    r6,r6
    cmp/eq  r5,r6
    bf      rh_c
    lds     r4,fpul
    float   fpul,fr0
    fmov.s  fr0,@r2
    add     #8,r1
    dt      r3
    bf/s    1b
    add     #4,r2
    mov     #1,r11
rh_have:
    mov     r9,r2                   ! the four corners to view space
    add     #8,r2
    mov     r15,r7
    add     #48,r7
    fldi0   fr6
    mov     #0,r3                   ! behind
    mov     #4,r6
2:  mov.w   @r2,r1
    lds     r1,fpul
    float   fpul,fr5                ! x
    mov.w   @(2,r2),r0
    lds     r0,fpul
    float   fpul,fr4                ! y
    mov.w   @(4,r2),r0
    lds     r0,fpul
    float   fpul,fr3                ! z
    mov     r15,r1                  ! the row
    mov     #3,r5
3:  mov     r1,r4
    add     #4,r4
    fmov.s  @r4,fr1                 ! f[r][1] * y
    fmul    fr4,fr1
    fmov.s  @r1,fr2
    fmov    fr5,fr0
    fmac    fr0,fr2,fr1             ! + x * f[r][0]
    add     #4,r4
    fmov.s  @r4,fr2
    fmov    fr3,fr0
    fmac    fr0,fr2,fr1             ! + z * f[r][2]
    add     #4,r4
    fmov.s  @r4,fr2
    fadd    fr2,fr1                 ! + f[r][3]
    fmov.s  fr1,@r7
    add     #4,r7
    dt      r5
    bf/s    3b
    add     #16,r1
    fcmp/eq fr1,fr6                 ! z <= 0: behind
    bt      4f
    fcmp/gt fr1,fr6
4:  mov     #0,r1
    addc    r1,r3
    dt      r6
    bf/s    2b
    add     #6,r2
    mov     r3,r0
    cmp/eq  #4,r0
    bt      rh_next                 ! wholly behind
    tst     r3,r3
    bf      rh_shows
    mov.l   @(24,r8),r0
    mov.l   r0,@-r15
    mov     r15,r4
    add     #52,r4                  ! v (48, past the argument)
    mov.l   @(12,r8),r5
    mov.l   @(16,r8),r6
    mov.l   @(20,r8),r7
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    extu.b  r0,r0
    tst     r0,r0
    bt      rh_shows
    add     #1,r12
rh_next:
    dt      r10
    bf/s    rh_loop
    add     #56,r9
rh_done:
    mov     #0,r0
    cmp/pl  r12
    bra     rh_out
    movt    r0
rh_shows:
    bra     rh_out
    mov     #0,r0
rh_c:
    mov     #2,r0
rh_out:
    add     #96,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! int32_t dc_object_hidden(const uint32_t *b);   rooms/draw.c M_ObjectHidden
! Whether the walls hide an object's column from the eye: near ones never
! (within two blocks across, or 2048 units all told, the floats in the
! compiler's order); a static's answer from the sector's cache, else its
! seven points tried from every eye and the answer kept; a moving one's five
! points (the sides across the view) from the camera. Back: bit 0 hidden,
! bit 1 tried (past the distance).
! b: 0 room  4 at (x, y, z)  8 radius  12 y_top  16 y_bottom  20 still
! 24 the view (x, y, z)  28 cached (still): 0, 1 or 2 for none
! 32 keep (hidden)  36 hidden from every eye (room, point)
! 40 hidden from the camera (room, point)
! r8 b  r9 x  r10 z  r11 mid  r12 hidden  r13 the point  r14 points left
! Frame: 0 the test  4 the points (12 bytes each)
    .macro OH_PTS a, b
    mov     r15,r1
    add     #4,r1
    mov.l   r9,@r1
    mov.l   r11,@(4,r1)
    mov.l   r10,@(8,r1)
    mov.l   r9,@(12,r1)
    mov.l   @(12,r8),r0
    mov.l   r0,@(16,r1)
    mov.l   r10,@(20,r1)
    mov.l   r9,@(24,r1)
    mov.l   @(16,r8),r0
    mov.l   r0,@(28,r1)
    mov.l   r10,@(32,r1)
    mov     r9,r0
    add     \a,r0
    mov.l   r0,@(36,r1)
    mov.l   r11,@(40,r1)
    mov     r10,r0
    add     \b,r0
    mov.l   r0,@(44,r1)
    mov     r9,r0
    sub     \a,r0
    mov.l   r0,@(48,r1)
    mov.l   r11,@(52,r1)
    mov     r10,r0
    sub     \b,r0
    mov.l   r0,@(56,r1)
    .endm
    .text
    .align 2
    .global _dc_object_hidden
_dc_object_hidden:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-92,r15
    mov     r4,r8
    mov.l   @(4,r8),r1
    mov.l   @(24,r8),r2
    mov.l   @r1,r9
    mov.l   @(8,r1),r10
    mov.l   @r2,r3
    mov     r9,r0
    sub     r3,r0
    lds     r0,fpul
    float   fpul,fr3                ! dx
    fmov    fr3,fr5
    fmul    fr3,fr5
    fmov    fr5,fr1
    mov.l   @(8,r2),r3
    mov     r10,r0
    sub     r3,r0
    lds     r0,fpul
    float   fpul,fr2                ! dz
    fmov    fr2,fr4
    fmul    fr2,fr4
    fadd    fr4,fr1
    fsqrt   fr1                     ! across
    mova    .Loh_k,r0
    mov     r0,r7
    fmov.s  @r7+,fr6
    fcmp/gt fr1,fr6
    bt      oh_zero
    mov.l   @(12,r8),r1             ! mid
    mov.l   @(16,r8),r3
    add     r3,r1
    mov     r1,r3
    shll    r3
    mov     #0,r3
    addc    r3,r1
    shar    r1
    mov     r1,r11
    mov.l   @(24,r8),r2
    mov.l   @(4,r2),r3
    mov     r11,r0
    sub     r3,r0
    lds     r0,fpul
    float   fpul,fr0                ! dy
    fmac    fr0,fr0,fr5
    fadd    fr5,fr4
    fmov.s  @r7,fr5
    fcmp/gt fr4,fr5
    bt      oh_zero
    mov     #1,r12
    mov.l   @(20,r8),r4
    tst     r4,r4
    bt      oh_moving
    mov.l   @(28,r8),r0             ! a static: the cache
    jsr     @r0
    nop
    mov     r0,r12
    mov     #2,r1
    cmp/eq  r1,r12
    bf      oh_done
    mov     #1,r12
    mov.l   @(8,r8),r2              ! the radius
    mov     #0,r3
    OH_PTS  r2, r3
    mov     r15,r1
    add     #64,r1
    mov     r9,r0
    mov.l   r0,@r1
    mov.l   r11,@(4,r1)
    mov     r10,r0
    add     r2,r0
    mov.l   r0,@(8,r1)
    mov.l   r9,@(12,r1)
    mov.l   r11,@(16,r1)
    mov     r10,r0
    sub     r2,r0
    mov.l   r0,@(20,r1)
    mov.l   @(36,r8),r0
    mov.l   r0,@r15
    bsr     oh_try
    mov     #7,r14
    mov     r12,r4
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    bra     oh_done
    nop
oh_moving:
    mov.l   @(8,r8),r0
    lds     r0,fpul
    float   fpul,fr4                ! the radius
    fdiv    fr1,fr3
    fneg    fr2
    fdiv    fr1,fr2
    fmul    fr4,fr3
    fmul    fr4,fr2
    ftrc    fr2,fpul
    sts     fpul,r4                 ! sx
    ftrc    fr3,fpul
    sts     fpul,r6                 ! sz
    OH_PTS  r4, r6
    mov.l   @(40,r8),r0
    mov.l   r0,@r15
    bsr     oh_try
    mov     #5,r14
oh_done:
    mov     r12,r0
    bra     oh_out
    or      #2,r0
oh_zero:
    mov     #0,r0
oh_out:
    add     #92,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
! The points while each is hidden: r14 of them, the test in the frame's
! first word (four up, past the return).
oh_try:
    sts.l   pr,@-r15
    mov     r15,r13
    add     #8,r13
1:  mov.l   @r8,r4
    mov     r13,r5
    mov.l   @(4,r15),r0
    jsr     @r0
    nop
    extu.b  r0,r12
    tst     r12,r12
    bt      2f
    dt      r14
    bf/s    1b
    add     #12,r13
2:  lds.l   @r15+,pr
    rts
    nop
    .align 2
.Loh_k:
    .long   0x45000000              ! 2048.0
    .long   0x4A800000              ! 4194304.0

! void dc_skybox(const uint32_t *b);   rooms/draw.c M_DrawSkybox
! The sky, within the window the outside rooms span; none drawn: no outside.
! b: 0 Output_IsSkyboxEnabled  4 Output_Sky_Draw  8 12 16 20 the outside
! window (left, top, right, bottom)  24 28 32 36 g_PhdLeft, Top, Right,
! Bottom  40 &m_Outside
    .text
    .align 2
    .global _dc_skybox
_dc_skybox:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      sk_out
    mov     #4,r3
    mov     r8,r1
    add     #8,r1
1:  mov.l   @r1,r2
    mov.l   @r2,r2
    mov.l   @(16,r1),r0
    mov.l   r2,@r0
    dt      r3
    bf/s    1b
    add     #4,r1
    mov.l   @(4,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      sk_out
    mov.l   @(40,r8),r1
    mov     #-1,r0
    mov.l   r0,@r1
sk_out:
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_whole_ranges(int32_t *ranges, int32_t clean, int32_t count,
!     int32_t z_near_bits, int32_t *range_count);   batcher.c M_WholeRanges
! The two ranges of a whole mesh: the faces that keep every texel in run 0,
! the rest in run 1, both at the batcher's nearest z.
    .align 2
    .global _dc_whole_ranges
_dc_whole_ranges:
    mov     #0,r0
    mov.l   r0,@r4                  ! start 0
    mov.l   r5,@(4,r4)              ! count: the clean ones
    mov.l   r0,@(8,r4)              ! run 0
    mov.l   r7,@(12,r4)             ! z_near
    mov.l   r5,@(16,r4)             ! start: past them
    sub     r5,r6
    mov.l   r6,@(20,r4)             ! count: the rest
    mov     #1,r0
    mov.l   r0,@(24,r4)             ! run 1
    mov.l   r7,@(28,r4)
    mov.l   @r15,r1
    mov     #2,r0
    rts
    mov.l   r0,@r1

! void dc_emit_indices(const uint32_t *b);   render/batcher.c M_EmitIndices
! The faces of a run: each one's page (the reflections' own), the trilinear
! pass skipping pages with no mipmaps, the state set when the page changes,
! a run the fast way where it may, else a quad where two faces make one, else
! a triangle.
! b: 0 batcher  4 bind  8 indices (uint16)  12 count  16 blend  20 &page
! 24 1 reflections, 2 the fast way, 8 the trilinear pass  28 bind->page
! 32 DC_PVR_HasMipmaps  36 DC_PVR_SetState (blend, page, depth)
! 40 the fast run (batcher, bind, idx, left, page)  44 the probe word or 0
! 48 &batcher->nat_map  52 the scatter (batcher, idx, n)
! 56 a quad (batcher, bind, a, b)  60 a triangle (batcher, bind, i0, i1, i2)
! 64 the verify's check (batcher, idx, last) or 0  68 &batcher->emit_page
! r8 b  r9 the face  r10 indices left  r11 bind->page  r12 the flags
! r13 the face's page
    .macro EI_FAR off, reg
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endm
    .text
    .align 2
    .global _dc_emit_indices
_dc_emit_indices:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(8,r8),r9
    mov.l   @(12,r8),r10
    mov.l   @(28,r8),r11
    mov.l   @(24,r8),r12
ei_loop:
    mov     #2,r0
    cmp/gt  r0,r10
    bf      ei_end
    EI_FAR  64,r1                   ! the verify's check
    tst     r1,r1
    bt      1f
    mov.l   @r8,r4
    mov     r9,r5
    jsr     @r1
    mov     #0,r6
1:  mov     r12,r0                  ! the page
    tst     #1,r0
    bt      2f
    bra     3f
    mov     #-5,r13                 ! DC_PVR_ENV_MAP
2:  mov.w   @r9,r0
    extu.w  r0,r0
    mov.b   @(r0,r11),r13
3:  mov     r12,r0
    tst     #8,r0
    bt      4f
    mov     r13,r4                  ! trilinear: pages with mipmaps only
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      4f
    add     #6,r9
    bra     ei_loop
    add     #-3,r10
4:  mov.l   @(20,r8),r1
    mov.l   @r1,r0
    cmp/eq  r0,r13
    bt      5f
    mov.l   r13,@r1
    EI_FAR  68,r1
    mov.l   r13,@r1
    mov.l   @(16,r8),r4
    mov     r13,r5
    mov.l   @(36,r8),r0
    jsr     @r0
    mov     #1,r6
5:  mov     r12,r0
    tst     #2,r0
    bt      6f
    mov.l   r13,@-r15               ! the fast way
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    mov     r9,r6
    mov     r10,r7
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    cmp/pl  r0
    bf      6f
    sub     r0,r10
    add     r0,r0
    bra     ei_loop
    add     r0,r9
6:  mov.l   @(44,r8),r1             ! the probe
    tst     r1,r1
    bt      7f
    mov.l   @r1,r0
    add     #1,r0
    mov.l   r0,@r1
7:  mov.l   @(48,r8),r1
    mov.l   @r1,r1
    tst     r1,r1
    bt      8f
    mov.l   @r8,r4                  ! the native batches' scatter
    mov     r9,r5
    mov     r10,r6
    mov     #6,r0
    cmp/gt  r0,r6
    bf      9f
    mov     r0,r6
9:  mov.l   @(52,r8),r0
    jsr     @r0
    nop
8:  mov     #5,r0                   ! a quad
    cmp/gt  r0,r10
    bf      ei_tri
    mov     r12,r0
    tst     #1,r0
    bf      10f
    mov.w   @(6,r9),r0
    extu.w  r0,r0
    mov.b   @(r0,r11),r1
    cmp/eq  r1,r13
    bf      ei_tri
10: mov.l   @r8,r4
    mov.l   @(4,r8),r5
    mov     r9,r6
    mov     r9,r7
    add     #6,r7
    mov.l   @(56,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      ei_tri
    add     #12,r9
    bra     ei_loop
    add     #-6,r10
ei_tri:
    mov.w   @(4,r9),r0
    extu.w  r0,r0
    mov.l   r0,@-r15
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    mov.w   @r9,r6
    extu.w  r6,r6
    mov.w   @(2,r9),r0
    extu.w  r0,r7
    mov.l   @(60,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    add     #6,r9
    bra     ei_loop
    add     #-3,r10
ei_end:
    EI_FAR  64,r1
    tst     r1,r1
    bt      11f
    mov.l   @r8,r4
    mov     r9,r5
    jsr     @r1
    mov     #1,r6
11: lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_emit_chunk(const uint32_t *b);   render/batcher.c M_EmitChunk
! A room chunk's two opaque runs (faded: blended), then the trilinear pass
! over the first, the cel shading kept out of it.
! b: 0 batcher  4 bind  8 the opaque indices  12 &chunk->start[0]
! (count[0] eight on)  16 trilinear on  20 faded  24 DC_PVR_SetTrilinear
! 28 M_EmitIndices  32 &batcher->cel_emit  36 DC_BLEND_ALPHA
! 40 DC_BLEND_OPAQUE  44 DC_BLEND_PUNCH  48 DC_BLEND_TRILINEAR
! r8 b  r9 the chunk  r10 trilinear  r11 the run.  Frame: 0 the page
    .text
    .align 2
    .global _dc_emit_chunk
_dc_emit_chunk:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    add     #-8,r15
    mov     r4,r8
    mov.l   @(12,r8),r9
    mov     #0,r10                  ! trilinear: on, not faded, faces
    mov.l   @(16,r8),r0
    tst     r0,r0
    bt      1f
    mov.l   @(20,r8),r0
    tst     r0,r0
    bf      1f
    mov.l   @(8,r9),r0
    cmp/pl  r0
    movt    r10
1:  mov     r10,r4
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
    mov     #0,r11
ec_run:
    mov     r11,r0
    shll2   r0
    add     r9,r0
    mov.l   @(8,r0),r7              ! count
    tst     r7,r7
    bt      ec_next
    mov.l   @r0,r6                  ! start
    add     r6,r6
    mov.l   @(8,r8),r0
    add     r0,r6
    mov.l   @(36,r8),r1             ! faded: alpha, else opaque or punch
    mov.l   @(20,r8),r0
    tst     r0,r0
    bf      2f
    mov.l   @(40,r8),r1
    tst     r11,r11
    bt      2f
    mov.l   @(44,r8),r1
2:  mov     #1,r0
    rotr    r0                      ! the page: INT32_MIN
    mov.l   r0,@r15
    mov     r15,r2
    mov.l   r2,@-r15
    mov.l   r1,@-r15
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    add     #8,r15
ec_next:
    add     #1,r11
    mov     #2,r0
    cmp/ge  r0,r11
    bf      ec_run
    tst     r10,r10
    bt      ec_out
    mov.l   @(32,r8),r1             ! the second pass, no cel shading
    mov.b   @r1,r0
    mov.l   r0,@(4,r15)
    mov     #0,r0
    mov.b   r0,@r1
    mov     #1,r0
    rotr    r0
    mov.l   r0,@r15
    mov     r15,r2
    mov.l   r2,@-r15
    mov.l   @(48,r8),r0
    mov.l   r0,@-r15
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    mov.l   @r9,r6
    add     r6,r6
    mov.l   @(8,r8),r0
    add     r0,r6
    mov.l   @(8,r9),r7
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    add     #8,r15
    mov.l   @(4,r15),r0             ! cel_emit back
    mov.l   @(32,r8),r1
    mov.b   r0,@r1
    mov     #0,r4
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
ec_out:
    add     #8,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_pvr_set_state(int32_t blend, int32_t page, int32_t depth,
!     const uint32_t *ctx);   render/pvr.c DC_PVR_SetState
! The blend (punch-through as alpha in variant 3), the page (a special one
! kept only when it is there, else a loaded page in range, else none), the
! depth test and the list; the state then to be compiled again.
! ctx: 0 &m_Blend  4 &m_Page  8 &m_DepthTest  12 &m_Current
! 16 &m_StateDirty  20 &m_PtVariant  24 &m_Capture.valid  28 &m_LoadingText
! 32 &m_Picture  36 &m_Video  40 &m_ShadowMap  44 &m_EnvMap
! 48 &m_Pages.count  52 m_Pages.ptr  56 m_Lists  60 sizeof(M_LIST)
! 64 PUNCH  68 PUNCH_SHADE  72 ALPHA  76 OPAQUE (DC_BLEND)
    .macro SS_FAR off, reg
    mov     #\off,r0
    mov.l   @(r0,r7),\reg
    .endm
    .text
    .align 2
    .global _dc_pvr_set_state
_dc_pvr_set_state:
    SS_FAR  64,r1                   ! punch-through in variant 3: alpha
    cmp/eq  r1,r4
    bf      1f
    mov.l   @(20,r7),r1
    mov.l   @r1,r1
    mov     #3,r2
    cmp/eq  r2,r1
    bf      1f
    SS_FAR  72,r4
1:  mov.l   @r7,r1
    mov.l   r4,@r1                  ! m_Blend
    mov     r5,r0                   ! the page
    cmp/eq  #-2,r0
    bf      2f
    mov.l   @(24,r7),r1
    bra     ss_byte
    mov.b   @r1,r1
2:  cmp/eq  #-3,r0
    bf      3f
    bra     ss_word
    mov.l   @(28,r7),r1
3:  cmp/eq  #-6,r0
    bf      4f
    bra     ss_word
    mov.l   @(32,r7),r1
4:  cmp/eq  #-7,r0
    bf      5f
    bra     ss_word
    mov.l   @(36,r7),r1
5:  cmp/eq  #-4,r0
    bf      6f
    bra     ss_word
    mov.l   @(40,r7),r1
6:  cmp/eq  #-5,r0
    bf      7f
    bra     ss_word
    mov.l   @(44,r7),r1
7:  cmp/pz  r5                      ! a page of the level
    bf      ss_none
    mov.l   @(48,r7),r1
    mov.l   @r1,r1
    cmp/ge  r1,r5
    bt      ss_none
    mov.l   @(52,r7),r1
    mov     r5,r0
    shll2   r0
    mov.l   @(r0,r1),r1
    bra     ss_have
    tst     r1,r1
ss_word:
    mov.l   @r1,r1
ss_byte:
    tst     r1,r1
ss_have:
    bf      ss_page
ss_none:
    mov     #-1,r5
ss_page:
    mov.l   @(4,r7),r1
    mov.l   r5,@r1                  ! m_Page
    mov.l   @(8,r7),r1
    mov.b   r6,@r1                  ! m_DepthTest
    SS_FAR  56,r2                   ! the list
    SS_FAR  76,r1
    cmp/eq  r1,r4
    bt      ss_list
    SS_FAR  60,r3
    SS_FAR  64,r1
    cmp/eq  r1,r4
    bt      8f
    SS_FAR  68,r1
    cmp/eq  r1,r4
    bt      8f
    bra     ss_list
    add     r3,r2                   ! the second
8:  add     r3,r2
    add     r3,r2                   ! the third
ss_list:
    mov.l   @(12,r7),r1
    mov.l   r2,@r1                  ! m_Current
    mov.l   @(16,r7),r1
    mov     #1,r0
    rts
    mov.b   r0,@r1                  ! m_StateDirty

! void dc_xf_planes(const uint32_t *c, float *out);
! render/batcher.c M_TransformInstance
! The sides past which faces are dropped: the screen's middle, or within a
! room's window onto it (a margin out); and the sides as planes through the
! eye (per side the factors of x or y, and of z).
! c: 0 half_w  4 half_h  8 proj_x  12 proj_y (floats)  16 a window
! 20 x  24 y  28 width  32 height (ints)  36 wide_x  40 center_x
! 44 center_y (floats)
! out (M_XFORM): 0 left  4 right  8 top  12 bottom  16 planes[4][2]
! fr4 left  fr5 right  fr6 top  fr7 bottom  fr8 the margin  fr9 wide_x
! fr10 center_x  fr11 center_y
    .text
    .align 2
    .global _dc_xf_planes
_dc_xf_planes:
    mov     r4,r1
    fmov.s  @r1+,fr5
    fmov.s  @r1+,fr7
    fmov    fr5,fr4
    fneg    fr4
    fmov    fr7,fr6
    fneg    fr6
    mov.l   @(16,r4),r0
    tst     r0,r0
    bt      xp_planes
    mov     #4,r0
    lds     r0,fpul
    float   fpul,fr8
    mov     r4,r1
    add     #36,r1
    fmov.s  @r1+,fr9
    fmov.s  @r1+,fr10
    fmov.s  @r1,fr11
    mov.l   @(20,r4),r2             ! x
    lds     r2,fpul                 ! left: x * wide - cx - margin, the most
    float   fpul,fr0
    fmul    fr9,fr0
    fsub    fr10,fr0
    fsub    fr8,fr0
    fcmp/gt fr0,fr4
    bt      1f
    fmov    fr0,fr4
1:  mov.l   @(28,r4),r0             ! right: (x + w) * wide - cx + margin
    add     r2,r0
    lds     r0,fpul
    float   fpul,fr0
    fmul    fr9,fr0
    fsub    fr10,fr0
    fadd    fr8,fr0
    fcmp/gt fr5,fr0
    bt      2f
    fmov    fr0,fr5
2:  mov.l   @(24,r4),r2             ! top: y - h - cy - margin
    mov.l   @(32,r4),r0
    mov     r2,r3
    sub     r0,r3
    lds     r3,fpul
    float   fpul,fr0
    fsub    fr11,fr0
    fsub    fr8,fr0
    fcmp/gt fr0,fr6
    bt      3f
    fmov    fr0,fr6
3:  lds     r2,fpul                 ! bottom: y - cy + margin
    float   fpul,fr0
    fsub    fr11,fr0
    fadd    fr8,fr0
    fcmp/gt fr7,fr0
    bt      xp_planes
    fmov    fr0,fr7
xp_planes:
    mov     r4,r1
    add     #8,r1
    fmov.s  @r1+,fr0                ! px
    fmov.s  @r1,fr1                 ! py
    mov     r5,r1
    add     #48,r1
    fmov    fr7,fr2
    fneg    fr2
    fmov.s  fr2,@-r1                ! { py, -bottom }
    fmov.s  fr1,@-r1
    fmov.s  fr6,@-r1                ! { -py, top }
    fmov    fr1,fr2
    fneg    fr2
    fmov.s  fr2,@-r1
    fmov    fr5,fr2                 ! { px, -right }
    fneg    fr2
    fmov.s  fr2,@-r1
    fmov.s  fr0,@-r1
    fmov.s  fr4,@-r1                ! { -px, left }
    fmov    fr0,fr2
    fneg    fr2
    fmov.s  fr2,@-r1
    fmov.s  fr7,@-r1
    fmov.s  fr6,@-r1
    fmov.s  fr5,@-r1
    rts
    fmov.s  fr4,@-r1
