! A face across the near plane, cut to the part before it and put on the
! screen: batcher.c's M_EmitNear for a face of an emit run (no cel copies,
! no face lights, the plain pass, perspective), called from M_RunNear.
!
!   int32_t dc_near_cut(const DC_NEAR_CTX *ctx, const uint16_t idx[3],
!                       pvr_vertex_t *out)
!
! Returns the corners written (3 or 4, as a strip), 0 for none: all past one
! side, turned away, or nothing in front.
!
! ctx (DC_NEAR_CTX, batcher.c, offsets asserted there):
!   0 xverts  4 uv (uint16 pairs)  8 oargb (or null)  12 cull
!   16 near_z  20 1/near_z  24 proj_x  28 proj_y  32 proj_x*proj_y
!   36 center_x  40 center_y  44 screen_scale  48 depth lo  52 depth scale
!   56 depth bias  60 1/65535  64 256.0  68 0.5
!
! A corner on the stack (40 bytes): 0 x 4 y 8 z 12 sx 16 sy 20 inv_z
! 24 u 28 v 32 argb 36 oargb. The frame: 0 the four corners kept (pointers),
! 16 the three loaded, 136 the two cuts.

    .text
    .align 5
    .global _dc_near_cut
_dc_near_cut:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-108,r15
    add     #-108,r15
    mov     r15,r14

    ! The three corners: transformed, their colours, their texture.
    mov     #3,r13
    mov     r14,r8
    add     #16,r8
    mov     #63,r11             ! what all three lie past (M_CLIP_CULL)
.Lload:
    mov.w   @r5+,r7
    extu.w  r7,r7
    mov     r7,r1
    shll2   r1
    shll2   r1
    shll    r1
    mov.l   @r4,r2
    add     r2,r1               ! its M_XVERT
    mov.l   @r1,r2
    mov.l   r2,@r8
    mov.l   @(4,r1),r2
    mov.l   r2,@(4,r8)
    mov.l   @(8,r1),r2
    mov.l   r2,@(8,r8)
    mov.l   @(12,r1),r2
    mov.l   r2,@(12,r8)
    mov.l   @(16,r1),r2
    mov.l   r2,@(16,r8)
    mov.l   @(20,r1),r2
    mov.l   r2,@(20,r8)
    mov.l   @(24,r1),r2
    mov.l   r2,@(32,r8)         ! argb
    mov     #28,r0
    mov.b   @(r0,r1),r0         ! clip
    and     r0,r11
    ! oargb: its own colour when the instance has them, else the fog's
    mov.l   @(8,r4),r2
    tst     r2,r2
    bt      .Lno_oargb
    mov     r7,r3
    shll2   r3
    add     r2,r3
    bra     .Loargb
    mov.l   @r3,r3
.Lno_oargb:
    mov     #0,r3
    tst     #64,r0              ! M_CLIP_FOGGED
    bt      .Loargb
    mov     #-1,r3
    shll16  r3
    shll8   r3                  ! 0xFF000000
.Loargb:
    mov.l   r3,@(36,r8)
    ! u, v
    mov.l   @(4,r4),r2
    mov     r7,r3
    shll2   r3
    add     r2,r3
    mov.w   @r3+,r0
    extu.w  r0,r0
    lds     r0,fpul
    float   fpul,fr0
    mov.w   @r3,r0
    extu.w  r0,r0
    lds     r0,fpul
    float   fpul,fr1
    mov     #60,r0
    fmov.s  @(r0,r4),fr2
    fmul    fr2,fr0
    fmul    fr2,fr1
    mov     r8,r3
    add     #24,r3
    fmov.s  fr0,@r3
    add     #4,r3
    fmov.s  fr1,@r3
    dt      r13
    bf/s    .Lload
    add     #40,r8
    tst     r11,r11
    bf      .Lnone

    ! Turned away: the sign of proj_x * proj_y * a . (b - a) x (c - a).
    mov.l   @(12,r4),r0
    tst     r0,r0
    bt      .Lclip
    mov     r14,r1
    add     #16,r1
    fmov.s  @r1+,fr0
    fmov.s  @r1+,fr1
    fmov.s  @r1,fr2
    add     #32,r1
    fmov.s  @r1+,fr3
    fmov.s  @r1+,fr4
    fmov.s  @r1,fr5
    add     #32,r1
    fmov.s  @r1+,fr6
    fmov.s  @r1+,fr7
    fmov.s  @r1,fr8
    fsub    fr0,fr3
    fsub    fr1,fr4
    fsub    fr2,fr5             ! e1
    fsub    fr0,fr6
    fsub    fr1,fr7
    fsub    fr2,fr8             ! e2
    fmov    fr4,fr9
    fmul    fr8,fr9
    fmov    fr5,fr10
    fmul    fr7,fr10
    fsub    fr10,fr9            ! n0 = e1y e2z - e1z e2y
    fmov    fr5,fr10
    fmul    fr6,fr10
    fmov    fr3,fr11
    fmul    fr8,fr11
    fsub    fr11,fr10           ! n1 = e1z e2x - e1x e2z
    fmov    fr3,fr11
    fmul    fr7,fr11
    fmov    fr4,fr8
    fmul    fr6,fr8
    fsub    fr8,fr11            ! n2 = e1x e2y - e1y e2x
    fmul    fr0,fr9
    fmul    fr1,fr10
    fadd    fr10,fr9
    fmul    fr2,fr11
    fadd    fr11,fr9            ! turn
    mov     #32,r0
    fmov.s  @(r0,r4),fr10
    fmul    fr9,fr10
    fldi0   fr11
    fcmp/gt fr10,fr11           ! shows only when below 0
    bf      .Lnone

    ! Sutherland-Hodgman against the near plane: corners kept are pointed
    ! at, the cuts (two at most) made on the stack.
.Lclip:
    mov     #0,r10              ! corners
    mov     #0,r11              ! cuts
    mov     #3,r13
    mov     r14,r8
    add     #16,r8              ! a
.Ledge:
    mov     r8,r9
    mov     #1,r0
    cmp/eq  r0,r13
    bf/s    .Lb
    add     #40,r9
    mov     r14,r9
    add     #16,r9              ! b: back to the first
.Lb:
    mov     #16,r0
    fmov.s  @(r0,r4),fr0
    mov     #8,r0
    fmov.s  @(r0,r8),fr1
    fmov.s  @(r0,r9),fr2
    fcmp/gt fr1,fr0
    movt    r1                  ! a behind
    fcmp/gt fr2,fr0
    movt    r2                  ! b behind
    tst     r1,r1
    bf      .La_out
    mov     r10,r0
    shll2   r0
    mov.l   r8,@(r0,r14)
    add     #1,r10
.La_out:
    cmp/eq  r1,r2
    bt      .Lnext
    mov     #2,r0
    cmp/ge  r0,r11
    bt      .Lnext
    mov     r14,r12
    add     #68,r12
    add     #68,r12             ! the first cut
    tst     r11,r11
    bt      .Lcut
    add     #40,r12
.Lcut:
    bsr     clip_edge
    nop
    mov     r10,r0
    shll2   r0
    mov.l   r12,@(r0,r14)
    add     #1,r10
    add     #1,r11
.Lnext:
    dt      r13
    bf/s    .Ledge
    add     #40,r8
    mov     #3,r0
    cmp/ge  r0,r10
    bf      .Lnone

    ! Onto the screen: a fan 0-1-2-3 as the strip 1, 0, 2, 3.
    mov     #-32,r2
    shll16  r2
    shll8   r2                  ! PVR_CMD_VERTEX
    mov     #4,r0
    cmp/eq  r0,r10
    bf      .Ltri
    mov.l   @(4,r14),r1
    bsr     project
    nop
    mov.l   @r14,r1
    bsr     project
    nop
    mov.l   @(8,r14),r1
    bsr     project
    nop
    mov.l   @(12,r14),r1
    bra     .Llast
    nop
.Ltri:
    mov.l   @r14,r1
    bsr     project
    nop
    mov.l   @(4,r14),r1
    bsr     project
    nop
    mov.l   @(8,r14),r1
.Llast:
    mov     #-16,r2
    shll16  r2
    shll8   r2                  ! PVR_CMD_VERTEX_EOL
    bsr     project
    nop
    bra     .Ldone
    mov     r10,r0
.Lnone:
    mov     #0,r0
.Ldone:
    add     #108,r15
    add     #108,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! The cut of edge a (r8) - b (r9) at the near plane, into r12 (M_ClipEdge).
! Uses r0-r3, r5, r7, fr0-fr7.
clip_edge:
    sts.l   pr,@-r15
    mov     #16,r0
    fmov.s  @(r0,r4),fr0        ! near
    mov     #8,r0
    fmov.s  @(r0,r8),fr1
    fmov.s  @(r0,r9),fr2
    fmov    fr0,fr3
    fsub    fr1,fr3
    fsub    fr1,fr2
    fdiv    fr2,fr3             ! t = (near - a.z) / (b.z - a.z)
    fmov.s  @r8,fr4
    fmov.s  @r9,fr5
    fsub    fr4,fr5
    fmul    fr3,fr5
    fadd    fr4,fr5             ! x
    fmov.s  fr5,@r12
    mov     #4,r0
    fmov.s  @(r0,r8),fr4
    fmov.s  @(r0,r9),fr6
    fsub    fr4,fr6
    fmul    fr3,fr6
    fadd    fr4,fr6             ! y
    fmov.s  fr6,@(r0,r12)
    mov     #8,r0
    fmov.s  fr0,@(r0,r12)       ! z: the plane
    mov     #20,r0
    fmov.s  @(r0,r4),fr7
    fmov.s  fr7,@(r0,r12)       ! inv_z
    mov     #24,r0
    fmov.s  @(r0,r4),fr4
    fmul    fr5,fr4
    fmul    fr7,fr4
    mov     #12,r0
    fmov.s  fr4,@(r0,r12)       ! sx
    mov     #28,r0
    fmov.s  @(r0,r4),fr4
    fmul    fr6,fr4
    fmul    fr7,fr4
    mov     #16,r0
    fmov.s  fr4,@(r0,r12)       ! sy
    mov     #24,r0
    fmov.s  @(r0,r8),fr4
    fmov.s  @(r0,r9),fr5
    fsub    fr4,fr5
    fmul    fr3,fr5
    fadd    fr4,fr5
    fmov.s  fr5,@(r0,r12)       ! u
    mov     #28,r0
    fmov.s  @(r0,r8),fr4
    fmov.s  @(r0,r9),fr5
    fsub    fr4,fr5
    fmul    fr3,fr5
    fadd    fr4,fr5
    fmov.s  fr5,@(r0,r12)       ! v
    mov     #64,r0
    fmov.s  @(r0,r4),fr4
    fmul    fr3,fr4
    mov     #68,r0
    fmov.s  @(r0,r4),fr5
    fadd    fr5,fr4
    ftrc    fr4,fpul
    sts     fpul,r2             ! t in 256ths
    mov.l   @(32,r8),r0
    bsr     lerp_argb
    mov.l   @(32,r9),r1
    mov.l   r0,@(32,r12)
    mov.l   @(36,r8),r0
    bsr     lerp_argb
    mov.l   @(36,r9),r1
    mov.l   r0,@(36,r12)
    lds.l   @r15+,pr
    rts
    nop

! M_LerpARGB: r0 from, r1 to, r2 the step (0-256) -> r0. Uses r1, r3, r5, r7.
lerp_argb:
    mov.l   .Lmask,r3
    mov     r0,r7
    and     r3,r7               ! lo0
    mov     r1,r5
    and     r3,r5
    sub     r7,r5
    mul.l   r2,r5
    sts     macl,r5
    shll8   r7
    add     r7,r5
    mov.l   .Lhalf,r7
    add     r7,r5
    shlr8   r5
    and     r3,r5               ! lo
    shlr8   r0
    and     r3,r0               ! hi0
    shlr8   r1
    and     r3,r1
    sub     r0,r1
    mul.l   r2,r1
    sts     macl,r1
    shll8   r0
    add     r0,r1
    add     r7,r1
    shlr8   r1
    and     r3,r1
    shll8   r1
    or      r5,r1
    rts
    mov     r1,r0

! M_Project for perspective: the corner at r1 into r6 (moved on 32), flags
! r2. Uses r0, fr0-fr2.
project:
    mov.l   r2,@r6
    mov     #44,r0
    fmov.s  @(r0,r4),fr2        ! screen scale
    mov     #36,r0
    fmov.s  @(r0,r4),fr0
    mov     #12,r0
    fmov.s  @(r0,r1),fr1
    fadd    fr1,fr0
    fmul    fr2,fr0
    mov     #4,r0
    fmov.s  fr0,@(r0,r6)        ! x
    mov     #40,r0
    fmov.s  @(r0,r4),fr0
    mov     #16,r0
    fmov.s  @(r0,r1),fr1
    fadd    fr1,fr0
    fmul    fr2,fr0
    mov     #8,r0
    fmov.s  fr0,@(r0,r6)        ! y
    mov     #16,r0
    fmov.s  @(r0,r4),fr0
    mov     #20,r0
    fmov.s  @(r0,r1),fr1
    fmul    fr1,fr0
    mov     #56,r0
    fmov.s  @(r0,r4),fr1
    fmul    fr1,fr0             ! near * inv_z * bias (M_Depth)
    fldi1   fr1
    fcmp/gt fr1,fr0
    bf      1f
    fmov    fr1,fr0
1:
    mov     #48,r0
    fmov.s  @(r0,r4),fr1
    fcmp/gt fr0,fr1
    bf      2f
    fmov    fr1,fr0
2:
    mov     #52,r0
    fmov.s  @(r0,r4),fr1
    fmul    fr1,fr0
    mov     #12,r0
    fmov.s  fr0,@(r0,r6)        ! z
    mov.l   @(24,r1),r0
    mov.l   r0,@(16,r6)
    mov.l   @(28,r1),r0
    mov.l   r0,@(20,r6)
    mov.l   @(32,r1),r0
    mov.l   r0,@(24,r6)
    mov.l   @(36,r1),r0
    mov.l   r0,@(28,r6)
    rts
    add     #32,r6

    .align 2
.Lmask:
    .long   0x00FF00FF
.Lhalf:
    .long   0x00800080
