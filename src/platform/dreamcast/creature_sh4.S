! Hand-written SH-4 for the creatures' logic (creature/common.c), TR1 and TR2.
! The C stays as the reference: a DC_EMIT_VERIFY build runs both and compares.
!
!   void dc_creature_mood(const DC_MOOD_BLOCK *b);
!
! Creature_Mood: Creature_UpdateMood then Creature_ApplyMood, branch by
! branch for TR1 and TR2, with the same calls in the same order (the control
! generator's draws included): Box_ValidBox, Box_TargetBox, Box_StalkBox,
! Box_EscapeBox, Random_GetControl, Box_CalculateTarget, and the attack's
! target through DC_Creature_MoodAttack.
! b: 0 the item  4 the AI_INFO  8 the CREATURE  12 Lara's item  16 violent
!    20 the object's smartness  24 1: a far creature may skip its next box
!    this tick (not in a demo, on its odd phase)  28 the game (1 to 3)
! CREATURE: 12 alerted
! CREATURE: 16 monkey_ahead  17 jump_ahead  28 mood  32 the LOT_INFO
!    80 target  92 enemy.  LOT_INFO: 20 node  28 search_num  30 zone_count
!    32 target_box  34 required_box.  BOX_NODE (8): 2 search_num  6 box_num.
! ITEM: 28 frame_num  42 hit_points  46 box_num  126 hit_status.
! AI_INFO: 0 zone_num  2 enemy_zone_num  4 distance.
! Registers: r8 item  r9 info  r10 creature  r11 lot  r12 enemy  r13 b
! r14 the mood  @r15 a box drawn at random.

    .text
    .align 2

    .macro CALL fn
    mov.l   \fn,r1
    jsr     @r1
    nop
    .endm

! T: zone_num == enemy_zone_num.
    .macro ZEQ
    mov.w   @r9,r1
    mov.w   @(2,r9),r0
    cmp/eq  r0,r1
    .endm

! Conditional jumps past a bt/bf's reach.
    .macro JT target
    bf      98f
    bra     \target
    nop
98:
    .endm
    .macro JF target
    bt      97f
    bra     \target
    nop
97:
    .endm

    .macro SETMOOD m
    mov     #\m,r0
    mov.l   r0,@(28,r10)
    .endm

! lot->required_box = NO_BOX.
    .macro NOREQ
    mov     #34,r0
    mov     #-1,r1
    mov.w   r1,@(r0,r11)
    .endm

! A box of the zone drawn at random (lot->node[zone_count * Random / 0x7FFF]),
! into r0 and @r15.
    .macro RANDBOX sfx
    CALL    .Lcm_rand\sfx
    mov     r0,r1
    mov     #30,r0
    mov.w   @(r0,r11),r2
    mul.l   r1,r2
    sts     macl,r1                 ! p, not below 0
    mov     r1,r2
    shlr8   r2
    shlr2   r2
    shlr2   r2
    shlr2   r2
    shlr    r2                      ! q = p >> 15
    mov     r2,r3
    shll8   r3
    shll2   r3
    shll2   r3
    shll2   r3
    shll    r3
    mov     r1,r5
    sub     r3,r5
    add     r2,r5                   ! r = p - 32767 q
    mov.l   .Lcm_7fff\sfx,r6
51: cmp/hs  r6,r5
    bf      52f
    add     #1,r2
    bra     51b
    sub     r6,r5
52: mov.l   @(20,r11),r1
    shll2   r2
    shll    r2
    add     r2,r1
    mov.w   @(6,r1),r0
    mov.l   r0,@r15
    .endm

! Box_ValidBox(item, zone_num, box in r0): T clear when not.
    .macro VALID sfx
    mov     r8,r4
    mov.w   @r9,r5
    mov     r0,r6
    CALL    .Lcm_valid\sfx
    tst     r0,r0
    .endm

! Box_StalkBox / Box_EscapeBox(item, enemy, box in r6): T clear when true.
    .macro STALK fn
    mov     r8,r4
    mov     r12,r5
    CALL    \fn
    tst     r0,r0
    .endm

! Box_TargetBox(lot, box in r5).
    .macro TARGET sfx
    mov     r11,r4
    CALL    .Lcm_target\sfx
    .endm

    .global _dc_creature_mood
    .align 2
_dc_creature_mood:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-4,r15
    mov     r4,r13
    mov.l   @r13,r8
    mov.l   @(4,r13),r9
    mov.l   @(8,r13),r10
    mov     r10,r11
    add     #32,r11                 ! the LOT_INFO
    mov     #92,r0
    mov.l   @(r0,r10),r12           ! the enemy

! --- Creature_UpdateMood
    mov     #46,r0
    mov.w   @(r0,r8),r1
    shll2   r1
    shll    r1
    mov.l   @(20,r11),r2
    add     r1,r2
    mov.w   @(2,r2),r0
    extu.w  r0,r1                   ! the node's search_num
    mov     #28,r0
    mov.w   @(r0,r11),r0
    extu.w  r0,r0
    mov.l   .Lcm_8000,r2
    or      r2,r0
    cmp/eq  r0,r1
    bf      1f
    NOREQ
1:  mov.l   @(28,r10),r0
    cmp/eq  #1,r0                   ! MOOD_ATTACK
    bt      2f
    mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    bt      2f
    mov     r8,r4
    mov.w   @r9,r5
    mov     #32,r0
    mov.w   @(r0,r11),r6            ! target_box
    CALL    .Lcm_valid
    tst     r0,r0
    bf      2f
    ZEQ
    bf      3f
    SETMOOD 0
3:  NOREQ
2:  mov.l   @(28,r10),r14           ! the mood before
    tst     r12,r12
    bf      4f
    SETMOOD 0                       ! no enemy: bored
    bra     um_done
    nop
4:  mov     #42,r0
    mov.w   @(r0,r12),r1
    cmp/pl  r1
    bt      5f
    mov.l   @(28,r13),r0            ! TR3: only Lara dead bores it
    cmp/eq  #3,r0
    bf      60f
    mov.l   @(12,r13),r1
    cmp/eq  r1,r12
    bf      5f
60: SETMOOD 0                       ! the enemy is dead
    bra     um_done
    nop
5:  mov.l   @(16,r13),r0
    tst     r0,r0
    bt      um_calm
    mov     r14,r0                  ! violent
    cmp/eq  #1,r0
    bt      v_attack
    cmp/eq  #2,r0
    bt      v_escape
    cmp/eq  #0,r0
    bt      v_bs
    cmp/eq  #3,r0
    JF      um_done
v_bs:
    ZEQ
    bf      6f
    SETMOOD 1
    bra     um_done
    nop
6:  mov     #126,r0
    mov.b   @(r0,r8),r0
    tst     r0,r0
    JT      um_done
    SETMOOD 2
    bra     um_done
    nop
v_attack:
    ZEQ
    JT      um_done
    SETMOOD 0
    bra     um_done
    nop
v_escape:
    ZEQ
    JF      um_done
    SETMOOD 1
    bra     um_done
    nop
um_calm:
    mov     r14,r0
    cmp/eq  #1,r0
    bt      c_attack
    cmp/eq  #2,r0
    bt      c_escape
    cmp/eq  #0,r0
    bt      c_bs
    cmp/eq  #3,r0
    JF      um_done
c_bs:
    mov.l   @(28,r13),r0
    cmp/eq  #3,r0
    bf      61f
    mov.b   @(12,r10),r0            ! TR3: alerted, the enemy in another zone
    tst     r0,r0
    bt      7f
    ZEQ
    bt      7f
    mov.l   @(4,r9),r1
    mov.l   .Lcm_3w,r2
    cmp/gt  r2,r1
    bf      62f
    SETMOOD 3
    bra     um_done
    nop
62: SETMOOD 0
    bra     um_done
    nop
61: mov     #126,r0
    mov.b   @(r0,r8),r0
    tst     r0,r0
    bt      7f                      ! not hit
    CALL    .Lcm_rand
    mov.l   .Lcm_2048,r1
    cmp/ge  r1,r0
    bf      c_bs_esc                ! the draw below 2048
    ZEQ
    bt      7f
c_bs_esc:
    SETMOOD 2
    bra     um_done
    nop
7:  ZEQ
    JF      um_done
    mov.l   @(4,r9),r1              ! distance
    mov.l   .Lcm_attack,r2
    cmp/ge  r2,r1
    bf      8f                      ! nearer than the attack range
    mov.l   @(28,r10),r0
    cmp/eq  #3,r0
    bf      9f
    mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    bf      9f
8:  SETMOOD 1
    bra     um_done
    nop
9:  SETMOOD 3
    bra     um_done
    nop
c_attack:
    mov     #126,r0
    mov.b   @(r0,r8),r0
    tst     r0,r0
    bt      10f
    CALL    .Lcm_rand
    mov.l   .Lcm_2048,r1
    cmp/ge  r1,r0
    bf      c_at_esc
    ZEQ
    bt      10f
c_at_esc:
    mov.l   @(28,r13),r0
    cmp/eq  #3,r0
    bt      63f
    SETMOOD 2
    bra     um_done
    nop
63: SETMOOD 3                       ! TR3: stalks instead
    bra     um_done
    nop
10: ZEQ
    JT      um_done
    mov.l   @(28,r13),r0
    cmp/eq  #3,r0
    bf      64f
    mov.l   @(4,r9),r1              ! TR3: bored only past 6 blocks
    mov.l   .Lcm_6w,r2
    cmp/gt  r2,r1
    JF      um_done
64: SETMOOD 0
    bra     um_done
    nop
c_escape:
    ZEQ
    JF      um_done
    CALL    .Lcm_rand
    mov.l   .Lcm_256,r1
    cmp/ge  r1,r0
    JT      um_done
    SETMOOD 3
um_done:
    mov.l   @(28,r10),r0
    cmp/eq  r14,r0
    bt      am_start
    mov     r14,r0
    cmp/eq  #1,r0
    bf      11f
    mov     #32,r0
    mov.w   @(r0,r11),r5
    TARGET                          ! left the attack: its box again
11: NOREQ
    bra     am_start
    nop

    .align 2
.Lcm_8000:
    .long   0x8000
.Lcm_7fff:
    .long   0x7FFF
.Lcm_2048:
    .long   2048
.Lcm_256:
    .long   256
.Lcm_attack:
    .long   9437184
.Lcm_3w:
    .long   3072
.Lcm_6w:
    .long   6144
.Lcm_think:
    .long   37748736
.Lcm_rand:
    .long   _Random_GetControl
.Lcm_valid:
    .long   _Box_ValidBox
.Lcm_target:
    .long   _Box_TargetBox
.Lcm_stalk:
    .long   _Box_StalkBox
.Lcm_escape:
    .long   _Box_EscapeBox
.Lcm_calc:
    .long   _Box_CalculateTarget
.Lcm_attackfn:
    .long   _DC_Creature_MoodAttack

! --- Creature_ApplyMood
am_start:
    mov     #92,r0
    mov.l   @(r0,r10),r12           ! creature->enemy
    mov.l   @(28,r10),r14
    mov.l   @(24,r13),r0
    tst     r0,r0
    bt      1f
    mov     #32,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    bt      1f
    mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    bt      1f
    mov.l   @(4,r9),r1
    mov.l   .Lcm_think2,r2
    cmp/gt  r2,r1
    bf      1f
    mov     #-1,r14                 ! no new box this tick
1:  mov     r14,r0
    cmp/eq  #0,r0
    bt      a_bored
    cmp/eq  #1,r0
    bt      a_attack
    cmp/eq  #2,r0
    bt      a_escape
    cmp/eq  #3,r0
    bt      a_stalk
    bra     a_end
    nop

a_bored:
    RANDBOX 2
    VALID 2
    JT      a_end
    mov.l   @r15,r6
    STALK   .Lcm_stalk2
    bt      2f
    tst     r12,r12
    bt      2f
    mov     #42,r0
    mov.w   @(r0,r12),r1
    cmp/pl  r1
    bf      2f
    mov.l   @r15,r5
    TARGET 2
    mov.l   @(28,r13),r0            ! TR1 and TR2 stalk it
    cmp/eq  #3,r0
    bt      65f
    SETMOOD 3
65: bra     a_end
    nop
2:  mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    JF      a_end
    mov.l   @r15,r5
    TARGET 2
    bra     a_end
    nop

a_attack:
    mov.l   @(20,r13),r1            ! smartness
    cmp/pz  r1
    bf      3f
    CALL    .Lcm_rand2
    mov.l   @(20,r13),r1
    cmp/gt  r0,r1                   ! the draw below the smartness
    JF      a_end
3:  mov     r8,r4
    mov     r11,r5
    mov     r12,r6
    CALL    .Lcm_attackfn2
    bra     a_end
    nop

a_escape:
    RANDBOX 2
    VALID 2
    JT      a_end
    mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    JF      a_end
    mov.l   @r15,r6
    STALK   .Lcm_escape2
    bt      4f
    mov.l   @r15,r5
    TARGET 2
    bra     a_end
    nop
4:  ZEQ
    JF      a_end
    mov.l   @r15,r6
    STALK   .Lcm_stalk2
    JT      a_end
    mov.l   @(28,r13),r0            ! TR3: not when violent
    cmp/eq  #3,r0
    bf      66f
    mov.l   @(16,r13),r0
    tst     r0,r0
    JF      a_end
66: mov.l   @r15,r5
    TARGET 2
    SETMOOD 3
    bra     a_end
    nop

a_stalk:
    mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    bt      5f
    mov     r0,r6
    STALK   .Lcm_stalk2
    JF      a_end                   ! still stalking its box
5:  RANDBOX 2
    VALID 2
    JT      a_end
    mov.l   @r15,r6
    STALK   .Lcm_stalk2
    bt      6f
    mov.l   @r15,r5
    TARGET 2
    bra     a_end
    nop
6:  mov     #34,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    JF      a_end
    mov.l   @r15,r5
    TARGET 2
    ZEQ
    JT      a_end
    SETMOOD 0

a_end:
    mov     #32,r0
    mov.w   @(r0,r11),r0
    cmp/eq  #-1,r0
    bf      7f
    mov     #46,r0
    mov.w   @(r0,r8),r5
    TARGET 2
7:  mov     r10,r4
    add     #80,r4                  ! creature->target
    mov     r8,r5
    mov     r11,r6
    CALL    .Lcm_calc2
    mov     r10,r1
    add     #16,r1
    mov     #0,r0
    mov.b   r0,@r1                  ! no monkey bars nor jumps before TR4
    mov.b   r0,@(1,r1)
    add     #4,r15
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
.Lcm_think2:
    .long   37748736
.Lcm_7fff2:
    .long   0x7FFF
.Lcm_valid2:
    .long   _Box_ValidBox
.Lcm_target2:
    .long   _Box_TargetBox
.Lcm_rand2:
    .long   _Random_GetControl
.Lcm_stalk2:
    .long   _Box_StalkBox
.Lcm_escape2:
    .long   _Box_EscapeBox
.Lcm_calc2:
    .long   _Box_CalculateTarget
.Lcm_attackfn2:
    .long   _DC_Creature_MoodAttack

! int32_t dc_creature_animate(const DC_ANIM_BLOCK *b);   Creature_Animate
!
! Creature_Animate for TR1 and TR2, step by step as the C: the room first
! (TR2, not a water creature), Item_Animate (a finished item dies), the box
! under the bounds' top and the heights of it and of the next box on the
! route, the step back to the sector it came from where the box does not do,
! the push off the sector's edges where Box_BadFloor says the floor is bad
! (with the turn and tilt when pushed), the overlap with another creature
! (back to where it was), then flying, jumping or walking onto the floor,
! drowning, and the room. Returns 0 when the creature died, else 1.
! The calls that take a structure by value or are static in the C go through
! DC_Cr_* (creature/common.c), with plain numbers.
! b: 0 the item  4 item_num  8 angle  12 tilt  16 the CREATURE  20 the zone
!    24 the boxes  28 the game (1, 2)  32 the object's radius  36 1: a water
!    creature  40 the top of a flyer against the ceiling: 0 its bounds',
!    1 none (0), 2 128  44 1: no overlap (TR3's T-rex)  48 1: a walker's top
!    against the ceiling is 768 (TR3's T-rex, Shiva, claw mutant)
! ITEM: 0 floor  16 object_id  28 frame_num  32 room_num  38 speed
!    46 box_num  100 pos  112 rot (x y z)  123 is_finished.
! CREATURE: 32 the LOT_INFO  84 target.y.  LOT_INFO: 0 step  2 drop  4 fly
!    16 is_jumping  17 is_monkeying  20 node.  BOX_NODE (8): 0 exit_box.
! BOX_INFO (24): 16 height.  SECTOR: 34 box.  BOUNDS_16: 2 min.y.
! Frame at r15: 0 old x  4 old y  8 old z  12 y (the bounds' top)  16 room
! (int16)  20 height  24 next height  28 the bounds  32..48 Box_BadFloor's
! numbers (y, height, next height, room, LOT)  52 shift x  56 shift z
! 60 dy  64 min y.
! Registers: r8 item  r9 b  r10 creature  r11 lot  r12 sector  r13 radius
! r14 scratch kept across calls.

    .macro LDI off, reg
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endm
    .macro STI reg, off
    mov     #\off,r0
    mov.l   \reg,@(r0,r8)
    .endm
    .macro ACALL fn
    mov.l   \fn,r1
    jsr     @r1
    nop
    .endm
    .macro AJT target
    bf      96f
    bra     \target
    nop
96:
    .endm
    .macro AJF target
    bt      95f
    bra     \target
    nop
95:
    .endm

! sector = DC_Cr_Sector(x, y, z, &room) with x and z the item's, y the
! bounds' top.
    .macro SECT_XYZ fn
    LDI     100,r4
    mov.l   @(12,r15),r5
    LDI     108,r6
    mov     r15,r7
    add     #16,r7
    ACALL   \fn
    mov     r0,r12
    .endm

! The box heights at the sector (r12): height, next height.
    .macro BOXH sfx
    mov     #34,r0
    mov.w   @(r0,r12),r0            ! its box
    cmp/eq  #-1,r0
    bf      81f
    mov     r12,r4
    LDI     100,r5
    mov.l   @(12,r15),r6
    LDI     108,r7
    ACALL   .Lan_height\sfx
    mov.l   r0,@(20,r15)
    bra     83f
    mov.l   r0,@(24,r15)            ! no next box
81: mov     r0,r1                   ! the box
    shll2   r1
    shll    r1
    mov     r1,r2
    add     r1,r1
    add     r2,r1                   ! 24 box
    mov.l   @(24,r9),r2
    add     r2,r1
    add     #16,r1
    mov.w   @r1,r2
    mov.l   r2,@(20,r15)            ! height
    shll2   r0
    shll    r0                      ! 8 box
    mov.l   @(20,r11),r1
    add     r0,r1
    mov.w   @r1,r0                  ! exit_box
    cmp/eq  #-1,r0
    bf      82f
    bra     83f
    mov.l   r2,@(24,r15)
82: mov     r0,r1
    shll2   r1
    shll    r1
    mov     r1,r2
    add     r1,r1
    add     r2,r1
    mov.l   @(24,r9),r2
    add     r2,r1
    add     #16,r1
    mov.w   @r1,r2
    mov.l   r2,@(24,r15)            ! next height
83:
    .endm

! Box_BadFloor(x + dx, y, z + dz, ...): T clear when the floor is bad.
    .macro BAD dxs, dzs
    mov     r15,r4
    add     #32,r4
    LDI     100,r5
    .ifc \dxs,+
    add     r13,r5
    .endif
    .ifc \dxs,-
    sub     r13,r5
    .endif
    LDI     108,r6
    .ifc \dzs,+
    add     r13,r6
    .endif
    .ifc \dzs,-
    sub     r13,r6
    .endif
    ACALL   .Lan_bad2
    tst     r0,r0
    .endm

    .global _dc_creature_animate
    .align 2
_dc_creature_animate:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-68,r15
    mov     r4,r9
    mov.l   @r9,r8                  ! the item
    mov.l   @(16,r9),r10            ! the creature
    mov     r10,r11
    add     #32,r11                 ! the LOT_INFO
    mov.l   @(32,r9),r13            ! the radius
    LDI     100,r1
    mov.l   r1,@r15                 ! old
    LDI     104,r1
    mov.l   r1,@(4,r15)
    LDI     108,r1
    mov.l   r1,@(8,r15)

    mov.l   @(28,r9),r0             ! TR2, TR3, not in the water: room first
    mov     #2,r1
    cmp/ge  r1,r0
    bf      1f
    mov.l   @(36,r9),r0
    tst     r0,r0
    bf      1f
    mov     #32,r0
    mov.w   @(r0,r8),r0
    mov.w   r0,@(16,r15)
    LDI     100,r4
    LDI     104,r5
    LDI     108,r6
    mov     r15,r7
    add     #16,r7
    ACALL   .Lan_sector
    mov.l   @(4,r9),r4
    mov.w   @(16,r15),r0
    mov     r0,r5
    ACALL   .Lan_update
1:  mov     r8,r4
    ACALL   .Lan_animate
    mov     #123,r0
    mov.b   @(r0,r8),r0
    tst     r0,r0
    bt      2f
    mov.l   @(4,r9),r4
    ACALL   .Lan_die
    bra     an_ret
    mov     #0,r0
2:  mov     r8,r4
    ACALL   .Lan_bounds
    mov.l   r0,@(28,r15)
    mov.w   @(2,r0),r0              ! min.y
    mov     r0,r1
    LDI     104,r2
    add     r2,r1
    mov.l   r1,@(12,r15)            ! y
    mov     #32,r0
    mov.w   @(r0,r8),r0
    mov.w   r0,@(16,r15)            ! the room
    mov.l   @r15,r4                 ! old x, y, old z
    mov.l   @(12,r15),r5
    mov.l   @(8,r15),r6
    mov     r15,r7
    add     #16,r7
    ACALL   .Lan_sector
    SECT_XYZ .Lan_sector
    BOXH

    ! Back to its sector where the box does not do.
    mov     #34,r0
    mov.w   @(r0,r12),r0
    cmp/eq  #-1,r0
    AJT     an_back
    mov     #16,r0
    mov.b   @(r0,r11),r0            ! is_jumping
    tst     r0,r0
    AJF     an_walls
    mov     #46,r0
    mov.w   @(r0,r8),r1             ! the item's box
    mov     #34,r0
    mov.w   @(r0,r12),r2            ! the sector's
    mov.l   @(28,r9),r0             ! TR3's flyers: no zones to keep to
    cmp/eq  #3,r0
    bf      70f
    mov.w   @(4,r11),r0
    tst     r0,r0
    bf      71f
70: mov.l   @(20,r9),r3             ! the zone
    mov     r1,r0
    add     r0,r0
    mov.w   @(r0,r3),r4
    mov     r2,r0
    add     r0,r0
    mov.w   @(r0,r3),r5
    cmp/eq  r4,r5
    AJF     an_back
71: mov     r1,r0                   ! box_height
    cmp/eq  #-1,r0
    bf      3f
    mov.l   @(20,r15),r4
    bra     4f
    nop
3:  shll2   r0
    shll    r0
    mov     r0,r2
    add     r0,r0
    add     r2,r0
    mov.l   @(24,r9),r2
    add     r2,r0
    add     #16,r0
    mov.w   @r0,r4
4:  mov.l   @(20,r15),r1
    sub     r1,r4                   ! box_height - height
    mov.w   @r11,r1                 ! step
    cmp/gt  r1,r4
    AJT     an_back
    mov.w   @(2,r11),r0             ! drop
    cmp/gt  r4,r0
    AJF     an_walls
an_back:
    LDI     100,r1
    mov     #-10,r0
    shad    r0,r1                   ! pos_x (TR1 and TR2 test z by it too)
    mov.l   @r15,r2
    shad    r0,r2                   ! old x >> 10
    mov.l   @r15,r3
    cmp/gt  r1,r2
    bf      5f
    mov.l   .Lan_mask,r4
    and     r4,r3
    STI     r3,100
    bra     6f
    nop
5:  cmp/gt  r2,r1
    bf      6f
    mov.l   .Lan_1023,r4
    or      r4,r3
    STI     r3,100
6:  mov.l   @(28,r9),r0             ! TR3 tests z by z
    cmp/eq  #3,r0
    bf      72f
    LDI     108,r1
    mov     #-10,r0
    shad    r0,r1
72: mov.l   @(8,r15),r2
    mov     #-10,r0
    shad    r0,r2                   ! old z >> 10
    mov.l   @(8,r15),r3
    cmp/gt  r1,r2
    bf      7f
    mov.l   .Lan_mask,r4
    and     r4,r3
    STI     r3,108
    bra     8f
    nop
7:  cmp/gt  r2,r1
    bf      8f
    mov.l   .Lan_1023,r4
    or      r4,r3
    STI     r3,108
8:  SECT_XYZ .Lan_sector
    BOXH
    bra     an_walls
    nop

    .align 2
.Lan_sector:
    .long   _DC_Cr_Sector
.Lan_height:
    .long   _DC_Cr_Height
.Lan_update:
    .long   _Item_UpdateRoom
.Lan_animate:
    .long   _Item_Animate
.Lan_die:
    .long   _DC_Cr_Die
.Lan_bounds:
    .long   _Item_GetBoundsAccurate
.Lan_mask:
    .long   0xFFFFFC00
.Lan_1023:
    .long   1023
.Lan_bad:
    .long   _DC_Cr_BadFloor

! The push off the sector's edges.
an_walls:
    mov.l   @(12,r15),r1
    mov.l   r1,@(32,r15)
    mov.l   @(20,r15),r1
    mov.l   r1,@(36,r15)
    mov.l   @(24,r15),r1
    mov.l   r1,@(40,r15)
    mov.w   @(16,r15),r0
    mov.l   r0,@(44,r15)
    mov.l   r11,@(48,r15)
    mov     #0,r0
    mov.l   r0,@(52,r15)            ! shift x
    mov.l   r0,@(56,r15)            ! shift z
    LDI     100,r1
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov     r1,r14                  ! pos_x within the sector
    LDI     108,r1
    and     r2,r1                   ! pos_z
    mov.l   .Lan_1024,r3
    sub     r13,r3                  ! WALL_L - radius
    cmp/ge  r13,r1
    AJF     w_zlow
    cmp/gt  r3,r1
    AJT     w_zhigh
    cmp/ge  r13,r14                 ! z in the middle
    bt      1f
    BAD     -,0
    AJT     w_done
    mov     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
1:  mov.l   .Lan_1024b,r3
    sub     r13,r3
    cmp/gt  r3,r14
    AJF     w_done
    BAD     +,0
    AJT     w_done
    mov.l   .Lan_1024b,r1
    sub     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)

w_zlow:
    BAD     0,-
    bt      1f
    LDI     108,r1
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov     r13,r2
    sub     r1,r2
    mov.l   r2,@(56,r15)            ! radius - pos_z
1:  cmp/ge  r13,r14
    AJT     w_zlow_xhigh
    BAD     -,0
    bt      2f
    mov     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
2:  mov.l   @(56,r15),r0
    tst     r0,r0
    AJF     w_done
    BAD     -,-
    AJT     w_done
    mov     #114,r0
    mov.w   @(r0,r8),r1
    mov.l   .Lan_m135,r2
    cmp/gt  r2,r1
    bf      3f
    mov.l   .Lan_45,r2
    cmp/ge  r2,r1
    bt      3f
    LDI     108,r1                  ! shift z
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov     r13,r2
    sub     r1,r2
    bra     w_done
    mov.l   r2,@(56,r15)
3:  mov     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
w_zlow_xhigh:
    mov.l   .Lan_1024b,r3
    sub     r13,r3
    cmp/gt  r3,r14
    AJF     w_done
    BAD     +,0
    bt      4f
    mov.l   .Lan_1024b,r1
    sub     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
4:  mov.l   @(56,r15),r0
    tst     r0,r0
    AJF     w_done
    BAD     +,-
    AJT     w_done
    mov     #114,r0
    mov.w   @(r0,r8),r1
    mov.l   .Lan_m45,r2
    cmp/gt  r2,r1
    bf      5f
    mov.l   .Lan_135,r2
    cmp/ge  r2,r1
    bt      5f
    LDI     108,r1
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov     r13,r2
    sub     r1,r2
    bra     w_done
    mov.l   r2,@(56,r15)
5:  mov.l   .Lan_1024b,r1
    sub     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)

w_zhigh:
    BAD     0,+
    bt      1f
    LDI     108,r1
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov.l   .Lan_1024b,r2
    sub     r13,r2
    sub     r1,r2
    mov.l   r2,@(56,r15)            ! WALL_L - radius - pos_z
1:  cmp/ge  r13,r14
    AJT     w_zhigh_xhigh
    BAD     -,0
    bt      2f
    mov     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
2:  mov.l   @(56,r15),r0
    tst     r0,r0
    AJF     w_done
    BAD     -,+
    AJT     w_done
    mov     #114,r0
    mov.w   @(r0,r8),r1
    mov.l   .Lan_m45,r2
    cmp/gt  r2,r1
    bf      3f
    mov.l   .Lan_135,r2
    cmp/ge  r2,r1
    bt      3f
    mov     r13,r1                  ! shift x
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
3:  LDI     108,r1
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov.l   .Lan_1024b,r2
    sub     r13,r2
    sub     r1,r2
    bra     w_done
    mov.l   r2,@(56,r15)
w_zhigh_xhigh:
    mov.l   .Lan_1024b,r3
    sub     r13,r3
    cmp/gt  r3,r14
    AJF     w_done
    BAD     +,0
    bt      4f
    mov.l   .Lan_1024b,r1
    sub     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
4:  mov.l   @(56,r15),r0
    tst     r0,r0
    AJF     w_done
    BAD     +,+
    AJT     w_done
    mov     #114,r0
    mov.w   @(r0,r8),r1
    mov.l   .Lan_m135,r2
    cmp/gt  r2,r1
    bf      5f
    mov.l   .Lan_45,r2
    cmp/ge  r2,r1
    bt      5f
    mov.l   .Lan_1024b,r1           ! shift x
    sub     r13,r1
    sub     r14,r1
    bra     w_done
    mov.l   r1,@(52,r15)
5:  LDI     108,r1
    mov.l   .Lan_1023b,r2
    and     r2,r1
    mov.l   .Lan_1024b,r2
    sub     r13,r2
    sub     r1,r2
    mov.l   r2,@(56,r15)

w_done:
    mov.l   @(52,r15),r1
    mov.l   @(56,r15),r2
    LDI     100,r3
    add     r1,r3
    STI     r3,100
    LDI     108,r3
    add     r2,r3
    STI     r3,108
    or      r1,r2
    tst     r2,r2
    bt      an_overlap
    SECT_XYZ .Lan_sector2
    mov     #114,r0
    mov.w   @(r0,r8),r1
    mov.l   @(8,r9),r2
    add     r2,r1
    mov.w   r1,@(r0,r8)             ! rot.y += angle
    mov     r8,r4
    mov.l   @(12,r9),r5
    add     r5,r5
    exts.w  r5,r5
    ACALL   .Lan_tilt
    bra     an_overlap
    nop

    .align 2
.Lan_1023b:
    .long   1023
.Lan_bad2:
    .long   _DC_Cr_BadFloor
.Lan_1024b:
    .long   1024
.Lan_1024:
    .long   1024
.Lan_m135:
    .long   -24576
.Lan_45:
    .long   8192
.Lan_m45:
    .long   -8192
.Lan_135:
    .long   24576
.Lan_sector2:
    .long   _DC_Cr_Sector
.Lan_tilt:
    .long   _Creature_Tilt

! Another creature in the way: back to where it was.
an_overlap:
    mov.l   @(44,r9),r0             ! TR3's T-rex: no overlap
    tst     r0,r0
    bf      1f
    mov.l   @(4,r9),r4
    ACALL   .Lan_overlap
    tst     r0,r0
    bt      1f
    mov     r0,r14                  ! the other creature
    mov.l   @(28,r9),r0
    cmp/eq  #3,r0
    bf      73f
    mov     #108,r0                 ! TR3: turned away from it
    mov.l   @(r0,r14),r4
    LDI     108,r1
    sub     r1,r4                   ! dz
    mov     #100,r0
    mov.l   @(r0,r14),r5
    LDI     100,r1
    sub     r1,r5                   ! dx
    ACALL   .Lan_atan0
    mov     r0,r2
    mov     #114,r0
    mov.w   @(r0,r8),r1             ! rot.y
    sub     r1,r2
    exts.w  r2,r2                   ! the angle
    tst     r2,r2
    bt      76f
    mov     r2,r3
    cmp/pz  r3
    bt      74f
    neg     r3,r3
74: mov.l   .Lan_2048,r4
    cmp/ge  r4,r3
    bt      75f
    sub     r2,r1                   ! within 2048: all the way
    bra     77f
    nop
75: cmp/pl  r2
    bf      78f
    sub     r4,r1
    bra     77f
    nop
78: add     r4,r1
77: mov     #114,r0
    mov.w   r1,@(r0,r8)
76: bra     an_ret
    mov     #1,r0
73: mov.l   @r15,r1
    STI     r1,100
    mov.l   @(4,r15),r1
    STI     r1,104
    mov.l   @(8,r15),r1
    STI     r1,108
    bra     an_ret
    mov     #1,r0
1:  mov.w   @(4,r11),r0             ! fly
    tst     r0,r0
    AJT     an_ground

    ! A flyer: up or down towards its target, between floor and ceiling.
    mov     r0,r13                  ! fly (the radius is no longer needed)
    mov     #84,r0
    mov.l   @(r0,r10),r1            ! target.y
    LDI     104,r2
    sub     r2,r1                   ! dy
    cmp/gt  r13,r1
    bf      2f
    mov     r13,r1
2:  neg     r13,r2
    cmp/gt  r1,r2
    bf      3f
    mov     r2,r1
3:  mov.l   r1,@(60,r15)
    mov     r12,r4
    LDI     100,r5
    mov.l   @(12,r15),r6
    LDI     108,r7
    ACALL   .Lan_height3
    mov     r0,r14                  ! height
    LDI     104,r1
    mov.l   @(60,r15),r2
    add     r1,r2
    cmp/gt  r14,r2                  ! y + dy > height
    bf      fl_ceiling
    cmp/gt  r14,r1
    bt      4f
    mov     #0,r2
    mov.l   r2,@(60,r15)
    STI     r14,104
    bra     fl_move
    nop
4:  neg     r13,r2
    mov.l   r2,@(60,r15)
    mov.l   @r15,r1
    STI     r1,100
    mov.l   @(8,r15),r1
    STI     r1,108
    bra     fl_move
    nop
fl_ceiling:
    mov.l   @(28,r9),r0             ! TR3's flyers keep out of the water
    cmp/eq  #3,r0
    bf      79f
    mov.l   @(36,r9),r0
    tst     r0,r0
    bf      79f
    mov     r8,r4
    mov.l   @(12,r15),r5
    ACALL   .Lan_wbelow
    tst     r0,r0
    bt      79f
    neg     r13,r1
    mov.l   r1,@(60,r15)            ! dy = -fly
79: mov     r12,r4
    LDI     100,r5
    mov.l   @(12,r15),r6
    LDI     108,r7
    ACALL   .Lan_ceiling
    mov     r0,r14                  ! ceiling
    mov.l   @(40,r9),r0
    cmp/eq  #1,r0
    bf      5f
    mov     #0,r1
    bra     6f
    nop
5:  cmp/eq  #2,r0
    bf      7f
    mov.l   .Lan_128,r1
    bra     6f
    nop
7:  mov.l   @(28,r15),r1
    add     #2,r1
    mov.w   @r1,r1                  ! min.y
6:  LDI     104,r2
    add     r1,r2                   ! y + min_y
    mov.l   @(60,r15),r3
    add     r2,r3
    cmp/ge  r14,r3
    bt      fl_move
    cmp/ge  r14,r2
    bt      8f
    mov.l   @r15,r1
    STI     r1,100
    mov.l   @(8,r15),r1
    STI     r1,108
    bra     fl_move
    mov.l   r13,@(60,r15)
8:  mov     #0,r1
    mov.l   r1,@(60,r15)
fl_move:
    LDI     104,r1
    mov.l   @(60,r15),r2
    add     r2,r1
    STI     r1,104
    SECT_XYZ .Lan_sector3
    mov     r12,r4
    LDI     100,r5
    mov.l   @(12,r15),r6
    LDI     108,r7
    ACALL   .Lan_height3
    mov.l   r0,@r8                  ! floor
    mov     #38,r0
    mov.w   @(r0,r8),r4             ! speed
    tst     r4,r4
    bt      9f
    mov.l   @(60,r15),r5
    neg     r5,r5
    ACALL   .Lan_atan
    exts.w  r0,r0
    bra     10f
    nop
9:  mov     #0,r0
10: mov.l   @(28,r9),r1             ! TR2: held to 20 degrees
    mov     r1,r2
    mov     #2,r1
    cmp/ge  r1,r2
    bf      11f
    mov.l   .Lan_xrot,r1
    cmp/gt  r1,r0
    bf      12f
    mov     r1,r0
12: neg     r1,r1
    cmp/gt  r0,r1
    bf      11f
    mov     r1,r0
11: mov     r0,r1                   ! item_angle
    mov     #112,r0
    mov.w   @(r0,r8),r2             ! rot.x
    mov.l   .Lan_deg1,r3
    mov     r2,r4
    sub     r3,r4
    cmp/gt  r1,r4                   ! item_angle < rot.x - DEG_1
    bf      13f
    mov.w   r4,@(r0,r8)
    bra     an_drown
    nop
13: mov     r2,r4
    add     r3,r4
    cmp/gt  r4,r1                   ! item_angle > rot.x + DEG_1
    bf      14f
    mov.w   r4,@(r0,r8)
    bra     an_drown
    nop
14: mov.w   r1,@(r0,r8)
    bra     an_drown
    nop

    .align 2
.Lan_overlap:
    .long   _DC_Cr_Overlap
.Lan_wbelow:
    .long   _DC_Cr_WaterBelow
.Lan_atan0:
    .long   _Math_Atan
.Lan_2048:
    .long   2048
.Lan_height3:
    .long   _DC_Cr_Height
.Lan_ceiling:
    .long   _DC_Cr_Ceiling
.Lan_128:
    .long   128
.Lan_sector3:
    .long   _DC_Cr_Sector
.Lan_atan:
    .long   _Math_Atan
.Lan_xrot:
    .long   3640
.Lan_deg1:
    .long   182

! Jumping or walking: onto the floor under its own position.
an_ground:
    LDI     100,r4
    LDI     104,r5
    LDI     108,r6
    mov     r15,r7
    add     #16,r7
    ACALL   .Lan_sector4
    mov     r0,r12
    mov     #16,r0
    mov.b   @(r0,r11),r0            ! TR3, walking: the ceiling first
    tst     r0,r0
    bf      80f
    mov.l   @(28,r9),r0
    cmp/eq  #3,r0
    bf      80f
    mov     r12,r4
    LDI     100,r5
    LDI     104,r6
    LDI     108,r7
    ACALL   .Lan_ceiling4
    mov     r0,r14
    mov.l   @(48,r9),r0
    tst     r0,r0
    bt      81f
    mov.l   .Lan_768,r1             ! the big ones: three steps
    bra     82f
    nop
81: mov.l   @(28,r15),r1
    add     #2,r1
    mov.w   @r1,r1                  ! min.y
82: LDI     104,r2
    add     r1,r2
    cmp/ge  r14,r2
    bt      80f
    mov.l   @r15,r1                 ! under the ceiling: back where it was
    STI     r1,100
    mov.l   @(4,r15),r1
    STI     r1,104
    mov.l   @(8,r15),r1
    STI     r1,108
    LDI     100,r4
    LDI     104,r5
    LDI     108,r6
    mov     r15,r7
    add     #16,r7
    ACALL   .Lan_sector4
    mov     r0,r12
80: mov     r12,r4
    LDI     100,r5
    LDI     104,r6
    LDI     108,r7
    ACALL   .Lan_height4
    mov     r0,r14                  ! the floor
    mov.l   r0,@r8
    mov     #16,r0
    mov.b   @(r0,r11),r0            ! is_jumping
    tst     r0,r0
    bt      g_walk
    mov     #17,r0
    mov.b   @(r0,r11),r0            ! is_monkeying
    tst     r0,r0
    bt      1f
    mov     r12,r4
    LDI     100,r5
    mov.l   @(12,r15),r6
    LDI     108,r7
    ACALL   .Lan_ceiling4
    mov.l   @(28,r15),r1
    add     #2,r1
    mov.w   @r1,r1
    sub     r1,r0
    STI     r0,104
    bra     an_drown
    nop
1:  LDI     104,r1
    cmp/gt  r14,r1
    bf      an_drown
    mov.l   .Lan_256,r2
    add     r14,r2
    cmp/gt  r2,r1
    bf      2f
    mov.l   @r15,r1
    STI     r1,100
    mov.l   @(4,r15),r1
    STI     r1,104
    mov.l   @(8,r15),r1
    STI     r1,108
    bra     an_drown
    nop
2:  STI     r14,104
    bra     an_drown
    nop
g_walk:
    LDI     104,r1
    cmp/gt  r14,r1
    bf      3f
    STI     r14,104                 ! below the floor: onto it
    bra     4f
    nop
3:  mov     r14,r2
    sub     r1,r2
    mov     #64,r3
    cmp/gt  r3,r2
    bf      5f
    add     #64,r1                  ! a quarter step down at a time
    STI     r1,104
    bra     4f
    nop
5:  cmp/gt  r1,r14
    bf      4f
    STI     r14,104
4:  mov     #0,r1
    mov     #112,r0
    mov.w   r1,@(r0,r8)             ! rot.x
an_drown:
    mov.l   @(36,r9),r0
    tst     r0,r0
    bf      1f
    LDI     100,r4
    LDI     104,r5
    mov.l   .Lan_512,r1
    sub     r1,r5
    LDI     108,r6
    mov     r15,r7
    add     #16,r7
    ACALL   .Lan_sector4
    mov     r8,r4
    mov.l   @(28,r15),r5
    mov.w   @(16,r15),r0
    mov     r0,r6
    ACALL   .Lan_drowned
    tst     r0,r0
    bt      1f
    mov     r8,r4
    mov     #0,r5
    ACALL   .Lan_fatal
1:  mov.l   @(4,r9),r4
    mov.w   @(16,r15),r0
    mov     r0,r5
    ACALL   .Lan_update4
    mov     #1,r0
an_ret:
    add     #68,r15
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
.Lan_sector4:
    .long   _DC_Cr_Sector
.Lan_768:
    .long   768
.Lan_height4:
    .long   _DC_Cr_Height
.Lan_ceiling4:
    .long   _DC_Cr_Ceiling
.Lan_256:
    .long   256
.Lan_512:
    .long   512
.Lan_drowned:
    .long   _DC_Cr_Drowned
.Lan_fatal:
    .long   _Item_TakeFatalDamage
.Lan_update4:
    .long   _Item_UpdateRoom

! void dc_target_box(const DC_TBOX *b);   pathing/box.c Box_TargetBox
!
! A target in the box (its number's low 15 bits): half a block in from the
! near corner and a random way across, as the games draw it (TR3: the box's
! size in blocks less one, >> 5, times the draw; TR1, TR2: the draw times the
! box's size less a block, >> 15, TR2 a unit wider), z drawn before x; the
! box is the LOT's required one, and the target's y its floor (a flyer's a
! step and a half up). Nothing for a box past the level's.
! b: 0 the LOT_INFO  4 the box  8 the boxes  12 how many  16 the game
! BOX_INFO (24): 0 left  4 right  8 top  12 bottom  16 height.
! LOT_INFO: 4 fly  34 required_box  36 target (x y z).
    .global _dc_target_box
    .align 2
_dc_target_box:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov.l   @r4,r8                  ! the LOT
    mov.l   @(4,r4),r9
    mov.l   .Ltb_7fff,r0
    and     r0,r9                   ! the box's number
    mov.l   @(8,r4),r10             ! the boxes
    mov.l   @(16,r4),r11            ! the game
    tst     r10,r10
    bt      tb_done
    mov.l   @(12,r4),r0
    cmp/hs  r0,r9
    bt      tb_done
    mov     r9,r0
    shll2   r0
    shll    r0
    mov     r0,r1
    add     r0,r0
    add     r1,r0                   ! 24 box
    add     r0,r10                  ! the box
    mov     r11,r0
    cmp/eq  #3,r0
    bf      tb_old
    ! TR3
    mov.l   @(4,r10),r1
    add     #1,r1
    mov.l   @r10,r0
    sub     r0,r1
    mov     #-10,r0
    shad    r0,r1
    add     #-1,r1
    mov     #-5,r0
    shad    r0,r1                   ! width >> 5
    mov.l   .Ltb_rand,r0
    jsr     @r0
    mov     r1,r11
    mul.l   r0,r11
    sts     macl,r1
    mov.l   @r10,r0
    add     r0,r1
    mov.l   .Ltb_512,r0
    add     r0,r1
    mov     r8,r2
    add     #44,r2
    mov.l   r1,@r2                  ! z
    mov.l   @(12,r10),r1
    add     #1,r1
    mov.l   @(8,r10),r0
    sub     r0,r1
    mov     #-10,r0
    shad    r0,r1
    add     #-1,r1
    mov     #-5,r0
    shad    r0,r1                   ! depth >> 5
    mov.l   .Ltb_rand,r0
    jsr     @r0
    mov     r1,r11
    mul.l   r0,r11
    sts     macl,r1
    mov.l   @(8,r10),r0
    add     r0,r1
    mov.l   .Ltb_512,r0
    add     r0,r1
    mov     r8,r2
    add     #36,r2
    mov.l   r1,@r2                  ! x
    bra     tb_req
    nop
tb_old:
    mov     #0,r1                   ! TR2 a unit wider
    mov     r11,r0
    cmp/eq  #1,r0
    bt      1f
    mov     #1,r1
1:  mov     r1,r11
    mov.l   .Ltb_rand,r0
    jsr     @r0
    nop
    mov.l   @(4,r10),r1
    add     r11,r1
    mov.l   @r10,r2
    sub     r2,r1
    mov.l   .Ltb_1024,r2
    sub     r2,r1                   ! right + shift - left - 1024
    mul.l   r0,r1
    sts     macl,r1
    mov     #-15,r0
    shad    r0,r1
    mov.l   @r10,r0
    add     r0,r1
    mov.l   .Ltb_512,r0
    add     r0,r1
    mov     r8,r2
    add     #44,r2
    mov.l   r1,@r2                  ! z
    mov.l   .Ltb_rand,r0
    jsr     @r0
    nop
    mov.l   @(12,r10),r1
    add     r11,r1
    mov.l   @(8,r10),r2
    sub     r2,r1
    mov.l   .Ltb_1024,r2
    sub     r2,r1
    mul.l   r0,r1
    sts     macl,r1
    mov     #-15,r0
    shad    r0,r1
    mov.l   @(8,r10),r0
    add     r0,r1
    mov.l   .Ltb_512,r0
    add     r0,r1
    mov     r8,r2
    add     #36,r2
    mov.l   r1,@r2                  ! x
tb_req:
    mov     #34,r0
    mov.w   r9,@(r0,r8)             ! required_box
    mov.w   @(16,r10),r0
    mov     r0,r1                   ! height
    mov.w   @(4,r8),r0              ! fly
    tst     r0,r0
    bt      2f
    mov.l   .Ltb_384,r0
    sub     r0,r1
2:  mov     r8,r2
    add     #40,r2
    mov.l   r1,@r2                  ! y
tb_done:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Ltb_7fff:
    .long   0x7FFF
.Ltb_512:
    .long   512
.Ltb_1024:
    .long   1024
.Ltb_384:
    .long   384
.Ltb_rand:
    .long   _Random_GetControl

! int32_t dc_los_axis(const M_LOS_AXIS *b);   collision/los.c M_CheckX/M_CheckZ
! The line from start to target, sector by sector along one axis (A, the
! other level one S): at each sector edge the floor and the ceiling are
! sampled (b->blocked, the C's Room_GetSector/Height/Ceiling) on both sides.
! -1: blocked on the near side, 0: on the far side, 1: clear (target's room
! set), 2: a slope past the 32-bit range, which the C works out.
! Block: 0 start, 4 target (GAME_VECTOR: 0 x 4 y 8 z 12 room_num), 8 A's
! offset, 12 S's offset, 16 blocked(x, y, z, int16_t *room), 20 push(room).
! Frame: 0 x 4 y 8 z (the sample), 12 room (int16), 16 the last room,
! 20 target's A, 28 the step. r8 the block, r9 A, r10 y, r11 S, r12 the
! probe (+1 or -1), r13 S's step, r14 y's step.
    .text
    .align 2
    .global _dc_los_axis
_dc_los_axis:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-32,r15
    mov     r4,r8
    mov.l   @(0,r8),r1              ! start
    mov.l   @(4,r8),r2              ! target
    mov.l   @(8,r8),r0
    mov.l   @(r0,r2),r3
    mov.l   @(r0,r1),r4
    sub     r4,r3                   ! d, along A
    tst     r3,r3
    bf      la_go
    bra     la_ret
    mov     #1,r0
la_go:
    mov     r3,r12
    mov.l   @(4,r2),r5
    mov.l   @(4,r1),r6
    sub     r6,r5                   ! the rise in y
    mov.l   @(12,r8),r0
    mov.l   @(r0,r2),r6
    mov.l   @(r0,r1),r7
    sub     r7,r6                   ! the run along S
    mov.l   .Lla_big,r7
    mov     r5,r0
    cmp/pz  r0
    bt      1f
    neg     r0,r0
1:  cmp/hs  r7,r0
    bt      la_wide
    mov     r6,r0
    cmp/pz  r0
    bt      2f
    neg     r0,r0
2:  cmp/hs  r7,r0
    bt      la_wide
    mov     r6,r13
    mov     r5,r4
    shll8   r4
    shll2   r4
    mov     r12,r5
    mov.l   .Lla_div,r1
    jsr     @r1
    nop
    mov     r0,r14                  ! dy
    mov     r13,r4
    shll8   r4
    shll2   r4
    mov     r12,r5
    mov.l   .Lla_div,r1
    jsr     @r1
    nop
    mov     r0,r13                  ! dz (along S)
    mov.l   @(0,r8),r1
    mov.w   @(12,r1),r0
    mov.w   r0,@(12,r15)            ! room
    mov.l   r0,@(16,r15)            ! the last room
    mov.l   @(8,r8),r0
    mov.l   @(r0,r1),r9             ! start's A
    mov.l   @(4,r8),r2
    mov.l   @(r0,r2),r3
    mov.l   r3,@(20,r15)
    mov     #-4,r3
    shll8   r3                      ! ~(WALL_L - 1)
    mov     r9,r4                   ! start's A, for the slopes
    cmp/pz  r12
    bt      la_up
    and     r3,r9                   ! ROUND_TO_SECTOR
    mov     #-1,r12
    bra     la_slope
    mov.l   r3,@(28,r15)            ! the step, -WALL_L
la_up:
    not     r3,r3
    or      r3,r9                   ! ROUND_TO_SECTOR_END
    add     #1,r3
    mov.l   r3,@(28,r15)            ! the step, WALL_L
    mov     #1,r12
la_slope:
    sub     r9,r4
    neg     r4,r4                   ! cur - start's A
    dmuls.l r14,r4
    sts     mach,r5
    sts     macl,r6
    shlr8   r6
    shlr2   r6
    shll16  r5
    shll2   r5
    shll2   r5
    shll2   r5
    or      r5,r6
    mov.l   @(4,r1),r10
    add     r6,r10                  ! y
    dmuls.l r13,r4
    sts     mach,r5
    sts     macl,r6
    shlr8   r6
    shlr2   r6
    shll16  r5
    shll2   r5
    shll2   r5
    shll2   r5
    or      r5,r6
    mov.l   @(12,r8),r0
    mov.l   @(r0,r1),r11
    add     r6,r11                  ! S
    cmp/pz  r12
    bt      la_loop
    neg     r14,r14
    neg     r13,r13
la_loop:
    mov.l   @(20,r15),r3
    cmp/pz  r12
    bt      1f
    cmp/gt  r3,r9                   ! going down: while cur > target's A
    bf      la_done
    bra     2f
    nop
1:  cmp/gt  r9,r3                   ! going up: while cur < target's A
    bf      la_done
2:  mov.l   @(8,r8),r0
    mov.l   r9,@(r0,r15)
    mov.l   r10,@(4,r15)
    mov.l   @(12,r8),r0
    mov.l   r11,@(r0,r15)
    mov.l   @(0,r15),r4
    mov.l   @(4,r15),r5
    mov.l   @(8,r15),r6
    mov     r15,r7
    add     #12,r7
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      3f
    mov.w   @(12,r15),r0            ! blocked here: its room
    bra     la_hit
    mov     #-1,r3
3:  mov.w   @(12,r15),r0
    mov.l   @(16,r15),r1
    cmp/eq  r0,r1
    bt      4f
    mov.l   r0,@(16,r15)
    mov     r0,r4
    mov.l   @(20,r8),r1
    jsr     @r1
    nop
4:  mov.l   @(8,r8),r0
    mov     r9,r1
    add     r12,r1
    mov.l   r1,@(r0,r15)            ! one unit over the edge
    mov.l   @(0,r15),r4
    mov.l   @(4,r15),r5
    mov.l   @(8,r15),r6
    mov     r15,r7
    add     #12,r7
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      5f
    mov.l   @(8,r8),r0
    mov.l   r9,@(r0,r15)            ! the place before the edge
    mov.l   @(16,r15),r0            ! blocked past it: the last room
    bra     la_hit
    mov     #0,r3
5:  mov.l   @(28,r15),r1
    add     r1,r9
    add     r14,r10
    bra     la_loop
    add     r13,r11
la_hit:
    mov.l   @(4,r8),r2
    mov.w   r0,@(12,r2)
    mov.l   @(0,r15),r1
    mov.l   r1,@(0,r2)
    mov.l   @(4,r15),r1
    mov.l   r1,@(4,r2)
    mov.l   @(8,r15),r1
    mov.l   r1,@(8,r2)
    bra     la_ret
    mov     r3,r0
la_done:
    mov.l   @(4,r8),r2
    mov.w   @(12,r15),r0
    mov.w   r0,@(12,r2)
    bra     la_ret
    mov     #1,r0
la_wide:
    mov     #2,r0
la_ret:
    add     #32,r15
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
.Lla_big:
    .long   0x100000
.Lla_div:
    .long   sdiv32

! The camera's per-frame walks (camera/los_camera.c, box_camera.c). The floor
! data stays in C behind two calls that make the C's own calls in its order:
!   int32_t hc(const int32_t pos[3], int16_t *room, int32_t out[2]):
!       Room_GetSector, then the height and the ceiling into out (TR3's with
!       fix_tilts); returns whether the sector's room is a swamp;
!   void sec(const int32_t pos[3], int16_t *room): Room_GetSector alone.

! bool dc_cam_los(const M_CAM_LOS *b);   los_camera.c M_LOS
! Block: 0 start 4 target (GAME_VECTOR) 8 shift 12 hc 16 sec.
! Frame: 0 x 4 y 8 z, 12 room, 16 the next room, 20 height 24 ceiling.
! r9 r10 r11 the step, r12 i, r13 valid space, r14 clipped.
    .text
    .align 2
    .global _dc_cam_los
_dc_cam_los:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-28,r15
    mov     r4,r8
    mov.l   @(0,r8),r1
    mov.l   @(4,r8),r2
    mov.l   @r2,r9
    mov.l   @r1,r3
    sub     r3,r9
    shar    r9
    shar    r9
    shar    r9
    mov.l   @(4,r2),r10
    mov.l   @(4,r1),r3
    sub     r3,r10
    shar    r10
    shar    r10
    shar    r10
    mov.l   @(8,r2),r11
    mov.l   @(8,r1),r3
    sub     r3,r11
    shar    r11
    shar    r11
    shar    r11
    mov.l   @r1,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r15)
    mov.w   @(12,r1),r0
    mov.w   r0,@(12,r15)
    mov     #0,r12
    mov     #0,r13
    mov     #0,r14
cl_loop:
    mov     #8,r0
    cmp/ge  r0,r12
    bt      cl_done
    mov.w   @(12,r15),r0
    mov.w   r0,@(16,r15)
    mov     r15,r4
    mov     r15,r5
    add     #16,r5
    mov     r15,r6
    add     #20,r6
    mov.l   @(12,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bf      cl_clip                 ! a swamp
    mov.l   @(20,r15),r1            ! height
    mov.l   @(24,r15),r2            ! ceiling
    mov.l   .Lcl_noh,r3
    cmp/eq  r3,r1
    bt      cl_bad
    cmp/eq  r3,r2
    bt      cl_bad
    cmp/ge  r1,r2
    bt      cl_bad
    mov.l   @(4,r15),r4
    mov.l   @(8,r8),r5              ! shift
    cmp/gt  r1,r4                   ! below the floor
    bf      1f
    mov     r4,r6
    sub     r1,r6
    cmp/ge  r5,r6
    bt      cl_clip
    mov     r1,r4
1:  cmp/gt  r4,r2                   ! above the ceiling
    bf      2f
    mov     r2,r6
    sub     r4,r6
    cmp/ge  r5,r6
    bt      cl_clip
    mov     r2,r4
2:  mov.l   r4,@(4,r15)
    mov     #1,r13
    mov.w   @(16,r15),r0
    mov.w   r0,@(12,r15)
cl_step:
    mov.l   @(0,r15),r0
    add     r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r15),r0
    add     r10,r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r15),r0
    add     r11,r0
    mov.l   r0,@(8,r15)
    bra     cl_loop
    add     #1,r12
cl_bad:
    tst     r13,r13
    bt      cl_step                 ! no space found yet: on
cl_clip:
    mov     #1,r14
cl_done:
    tst     r12,r12
    bt      3f
    mov.l   @(0,r15),r0
    sub     r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r15),r0
    sub     r10,r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r15),r0
    sub     r11,r0
    mov.l   r0,@(8,r15)
3:  mov     r15,r4
    mov     r15,r5
    add     #12,r5
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    mov.l   @(4,r8),r2
    mov.l   @(0,r15),r0
    mov.l   r0,@r2
    mov.l   @(4,r15),r0
    mov.l   r0,@(4,r2)
    mov.l   @(8,r15),r0
    mov.l   r0,@(8,r2)
    mov.w   @(12,r15),r0
    mov.w   r0,@(12,r2)
    mov     r14,r0
    xor     #1,r0
    add     #28,r15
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
.Lcl_noh:
    .long   -3251200

! bool dc_cam_collide(const M_CAM_COLLIDE *b);   los_camera.c M_Collide
! Block: 0 ideal (GAME_VECTOR) 4 shift 8 y first 12 hc 16 sec.
! Frame: 0 x 4 y 8 z (pos), 12 room, 16 20 24 the sample, 28 height
! 32 ceiling. r8 the block, r9 the ideal, r10 shift, r11 NO_HEIGHT.

! Samples pos + (dx, 0, dz) from the ideal's room: T set when out of bounds.
    .macro CC_SAMPLE dx, dz
    mov.l   @(0,r15),r0
    add     \dx,r0
    mov.l   r0,@(16,r15)
    mov.l   @(4,r15),r0
    mov.l   r0,@(20,r15)
    mov.l   @(8,r15),r0
    add     \dz,r0
    mov.l   r0,@(24,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    mov     r15,r4
    add     #16,r4
    mov     r15,r5
    add     #12,r5
    mov     r15,r6
    add     #28,r6
    mov.l   @(12,r8),r1
    jsr     @r1
    nop
    bsr     cc_oob
    nop
    .endm

    .text
    .align 2
    .global _dc_cam_collide
_dc_cam_collide:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    sts.l   pr,@-r15
    add     #-36,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(4,r8),r10
    mov.l   .Lcc_noh,r11
    mov     #0,r12
    sub     r10,r12                 ! -shift
    mov.l   @r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov.l   @(8,r8),r0
    tst     r0,r0
    bt      1f
    bsr     cc_clampy
    nop
1:  mov     #0,r7
    CC_SAMPLE r12, r7               ! -X
    bf      2f
    mov.l   @(0,r15),r0
    mov     #-4,r1
    shll8   r1
    and     r1,r0
    add     r10,r0
    mov.l   r0,@(0,r15)
2:  mov     #0,r7
    CC_SAMPLE r7, r12               ! -Z
    bf      3f
    mov.l   @(8,r15),r0
    mov     #-4,r1
    shll8   r1
    and     r1,r0
    add     r10,r0
    mov.l   r0,@(8,r15)
3:  mov     #0,r7
    CC_SAMPLE r10, r7               ! +X
    bf      4f
    mov.l   @(0,r15),r0
    mov     #-4,r1
    shll8   r1
    not     r1,r1
    or      r1,r0
    sub     r10,r0
    mov.l   r0,@(0,r15)
4:  mov     #0,r7
    CC_SAMPLE r7, r10               ! +Z
    bf      5f
    mov.l   @(8,r15),r0
    mov     #-4,r1
    shll8   r1
    not     r1,r1
    or      r1,r0
    sub     r10,r0
    mov.l   r0,@(8,r15)
5:  mov.l   @(8,r8),r0
    tst     r0,r0
    bf      6f
    bsr     cc_clampy
    nop
6:  mov     #0,r7
    CC_SAMPLE r7, r7                ! the place itself
    bf      7f
    bra     cc_ret
    mov     #1,r0
7:  mov     r15,r4
    mov     r9,r5
    add     #12,r5
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    mov.l   @(0,r15),r0
    mov.l   r0,@r9
    mov.l   @(4,r15),r0
    mov.l   r0,@(4,r9)
    mov.l   @(8,r15),r0
    mov.l   r0,@(8,r9)
    mov     #0,r0
cc_ret:
    add     #36,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! T = out of bounds: height < y, either NO_HEIGHT, ceiling >= height, or
! y < ceiling (y the place's). Leaf, r1-r3.
cc_oob:
    mov.l   @(28,r15),r1
    mov.l   @(32,r15),r2
    mov.l   @(4,r15),r3
    cmp/gt  r1,r3
    bt      9f
    cmp/eq  r11,r1
    bt      9f
    cmp/eq  r11,r2
    bt      9f
    cmp/ge  r1,r2
    bt      9f
    cmp/gt  r3,r2
9:  rts
    nop

! M_ClampY on pos, from the ideal's room (a copy). Calls hc: pr saved.
cc_clampy:
    sts.l   pr,@-r15
    mov.w   @(12,r9),r0
    mov.w   r0,@(16,r15)            ! (the frame is 4 lower now)
    mov     r15,r4
    add     #4,r4
    mov     r15,r5
    add     #16,r5
    mov     r15,r6
    add     #32,r6
    mov.l   @(12,r8),r1
    jsr     @r1
    nop
    mov.l   @(32,r15),r1            ! height
    mov.l   @(36,r15),r2            ! ceiling
    cmp/ge  r1,r2
    bt      8f                      ! not ceiling < height
    cmp/eq  r11,r2
    bt      8f
    cmp/eq  r11,r1
    bt      8f
    mov.l   @(8,r15),r3             ! y
    mov.w   .Lcc_255,r4
    mov     r3,r5
    sub     r4,r5                   ! y - 255
    mov     r3,r6
    add     r4,r6                   ! y + 255
    cmp/gt  r5,r2                   ! ceiling > y - 255
    movt    r7
    cmp/gt  r1,r6                   ! height < y + 255
    bf      1f
    tst     r7,r7
    bt      2f
    mov     r2,r3
    add     r1,r3
    bra     3f
    shar    r3                      ! (ceiling + height) >> 1
2:  mov     r1,r3
    bra     3f
    sub     r4,r3                   ! height - 255
1:  tst     r7,r7
    bt      8f
    mov     r2,r3
    add     r4,r3                   ! ceiling + 255
3:  mov.l   r3,@(8,r15)
8:  lds.l   @r15+,pr
    rts
    nop

    .align 2
.Lcc_noh:
    .long   -3251200
.Lcc_255:
    .short  255

! int32_t dc_cam_shift_clamp(const M_CAM_CLAMP *b);   box_camera.c M_ShiftClamp
! The camera's place kept within its box less the clamp where the sector past
! it is no good, and how far it must go up or down to be clamp within the
! floor and the ceiling. The floor data in C, in the C's order:
!   const void *sec(GAME_VECTOR *pos): Room_GetSector(pos, &pos->room_num);
!   const BOX_INFO *box(const void *sector, int32_t x, int32_t z);
!   int32_t good(int32_t x, int32_t y, int32_t z, int32_t room);
!   int32_t height(const void *sector, const int32_t old[3]), ceiling(...).
! Block: 0 pos (GAME_VECTOR) 4 clamp 8 sec 12 box 16 good 20 height
! 24 ceiling. Frame: 0 4 8 the old place.
! r8 the block, r9 pos, r10 clamp, r11 the sector, r12 the box.
    .text
    .align 2
    .global _dc_cam_shift_clamp
_dc_cam_shift_clamp:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-12,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r1
    jsr     @r1
    mov     r9,r4
    mov     r0,r11                  ! the sector
    mov     r11,r4
    mov.l   @r9,r5
    mov.l   @(8,r9),r6
    mov.l   @(12,r8),r1
    jsr     @r1
    nop
    mov     r0,r12                  ! the box
    mov.l   @r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    ! Along z: left and right.
    mov.l   @(0,r12),r13
    add     r10,r13                 ! left
    mov.l   @(8,r9),r0
    cmp/gt  r0,r13                  ! z < left
    bf      1f
    sub     r10,r0
    mov     r0,r6
    bsr     sc_good_xz              ! good(x, y, z - clamp)
    mov.l   @r9,r4
    tst     r0,r0
    bf      1f                      ! good: the C goes on to the else if
    bra     3f
    mov.l   r13,@(8,r9)
1:  mov.l   @(8,r9),r0
    mov.l   @(4,r12),r13
    sub     r10,r13                 ! right
    cmp/gt  r13,r0                  ! z > right
    bf      3f
    add     r10,r0
    mov     r0,r6
    bsr     sc_good_xz
    mov.l   @r9,r4
    tst     r0,r0
    bf      3f
    mov.l   r13,@(8,r9)
3:  ! Along x: top and bottom.
    mov.l   @(8,r12),r13
    add     r10,r13                 ! top
    mov.l   @r9,r0
    cmp/gt  r0,r13                  ! x < top
    bf      4f
    sub     r10,r0
    mov     r0,r4
    bsr     sc_good_xz
    mov.l   @(8,r9),r6
    tst     r0,r0
    bf      4f
    bra     6f
    mov.l   r13,@r9
4:  mov.l   @r9,r0
    mov.l   @(12,r12),r13
    sub     r10,r13                 ! bottom
    cmp/gt  r13,r0                  ! x > bottom
    bf      6f
    add     r10,r0
    mov     r0,r4
    bsr     sc_good_xz
    mov.l   @(8,r9),r6
    tst     r0,r0
    bf      6f
    mov.l   r13,@r9
6:  mov     r11,r4                  ! the old place's floor and ceiling
    mov     r15,r5
    mov.l   @(20,r8),r1
    jsr     @r1
    nop
    mov     r0,r12
    sub     r10,r12                 ! height
    mov     r11,r4
    mov     r15,r5
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov     r0,r13
    add     r10,r13                 ! ceiling
    cmp/gt  r12,r13                 ! height < ceiling: their middle
    bf      7f
    add     r12,r13
    shar    r13
    mov     r13,r12
7:  mov.l   @(4,r15),r1             ! the old y
    cmp/gt  r12,r1
    bf      8f
    mov     r12,r0
    bra     sc_ret
    sub     r1,r0
8:  cmp/gt  r1,r13
    bf      9f
    mov     r13,r0
    bra     sc_ret
    sub     r1,r0
9:  mov     #0,r0
sc_ret:
    add     #12,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! good(r4 x, pos's y, r6 z, pos's room): r4 and r6 set by the caller (r4 in
! the delay slot of its bsr). Saves pr round the call.
sc_good_xz:
    sts.l   pr,@-r15
    mov.l   @(4,r9),r5
    mov.w   @(12,r9),r0
    mov     r0,r7
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    lds.l   @r15+,pr
    rts
    nop

! void dc_cam_move(const M_CAM_MOVE *b);   box_camera.c M_Move
! The camera a speed'th of the way to its target, kept within the floor and
! the ceiling (a step clear of them), then bounced, its shift found, and the
! microphone moved. The floor data and the rest in C, in the C's order:
!   const void *sec(const int32_t pos[3], int16_t *room);
!   int32_t height(const void *sector, const int32_t pos[3]), ceiling(...);
!   void los(GAME_VECTOR *pos); chunky(); bounce(); mic().
! Block: 0 the camera's pos 4 target 8 speed 12 &shift 16 sec 20 height
! 24 ceiling 28 los 32 chunky 36 bounce 40 mic.
! Frame: 0 pos (x y z room), 16 the old pos.
! r8 the block, r9 target, r10 sector, r11 height, r12 ceiling, r13 NO_HEIGHT.
    .macro MV_STEP off
    mov.l   @(\off,r9),r4
    mov.l   @(\off,r15),r0
    sub     r0,r4
    mov.l   @(8,r8),r5
    mov.l   .Lmv_div,r1
    jsr     @r1
    nop
    mov.l   @(\off,r15),r1
    add     r0,r1
    mov.l   r1,@(\off,r15)
    .endm

    .macro MV_SEC from
    mov     r15,r4
    add     #\from,r4
    mov     r15,r5
    add     #12,r5
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    mov     r0,r10
    .endm

    .macro MV_HEIGHT from
    mov     r10,r4
    mov     r15,r5
    add     #\from,r5
    mov.l   @(20,r8),r1
    jsr     @r1
    nop
    mov     r0,r11
    .endm

    .text
    .align 2
    .global _dc_cam_move
_dc_cam_move:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-32,r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    mov.l   .Lmv_noh,r13
    mov.l   @(0,r8),r1
    mov.l   @r1,r0
    mov.l   r0,@(0,r15)
    mov.l   r0,@(16,r15)
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r15)
    mov.l   r0,@(20,r15)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r15)
    mov.l   r0,@(24,r15)
    mov.w   @(12,r1),r0
    mov.w   r0,@(28,r15)
    MV_STEP 0
    MV_STEP 8
    MV_STEP 4
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    mov.l   @(32,r8),r1             ! Camera_SetChunky(false)
    jsr     @r1
    nop
    MV_SEC  0
    MV_HEIGHT 0
    cmp/eq  r13,r11
    bf      mv_have
    mov.w   @(28,r15),r0            ! the old sector's bounds
    mov.w   r0,@(12,r15)
    MV_SEC  16
    MV_HEIGHT 16
    mov     r10,r4
    mov     r15,r5
    add     #16,r5
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov     #1,r1
    shll8   r1                      ! STEP_L
    add     r1,r0                   ! ceiling + STEP_L
    mov     r11,r2
    sub     r1,r2                   ! height - STEP_L
    mov.l   @(4,r15),r3
    cmp/gt  r3,r0                   ! CLAMP(y, lo, hi)
    bf      1f
    bra     2f
    mov     r0,r3
1:  cmp/gt  r2,r3
    bf      2f
    mov     r2,r3
2:  mov.l   r3,@(4,r15)
    MV_SEC  0
    MV_HEIGHT 0
    cmp/eq  r13,r11
    bf      mv_have
    mov.l   @(20,r15),r0            ! back to the last good y
    mov.l   r0,@(4,r15)
    mov.w   @(28,r15),r0
    mov.w   r0,@(12,r15)
    MV_SEC  0
    MV_HEIGHT 0
mv_have:
    mov     #1,r7
    shll8   r7
    cmp/eq  r13,r11
    bt      3f
    sub     r7,r11
3:  mov.l   @(4,r15),r0
    cmp/ge  r11,r0                  ! pos.y >= height
    bf      4f
    mov.l   @(4,r9),r0
    cmp/ge  r11,r0                  ! and target's y too
    bf      4f
    mov.l   @(28,r8),r1
    jsr     @r1
    mov     r15,r4
    MV_SEC  0
    MV_HEIGHT 0
    cmp/eq  r13,r11
    bt      4f
    mov     #1,r7
    shll8   r7
    sub     r7,r11
4:  mov     r10,r4
    mov     r15,r5
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov     r0,r12
    cmp/eq  r13,r12
    bt      5f
    mov     #1,r7
    shll8   r7
    add     r7,r12
5:  cmp/eq  r13,r11
    bt      6f
    cmp/eq  r13,r12
    bt      6f
    cmp/gt  r11,r12                 ! height < ceiling: their middle
    bf      6f
    add     r11,r12
    shar    r12
    mov     r12,r11
6:  mov.l   @(0,r8),r1              ! g_Camera.pos = pos
    mov.l   @(0,r15),r0
    mov.l   r0,@r1
    mov.l   @(4,r15),r0
    mov.l   r0,@(4,r1)
    mov.l   @(8,r15),r0
    mov.l   r0,@(8,r1)
    mov.w   @(12,r15),r0
    mov.w   r0,@(12,r1)
    mov.l   @(36,r8),r1
    jsr     @r1
    nop
    mov.l   @(0,r8),r1
    mov.l   @(4,r1),r2              ! y, bounced
    mov     #0,r0
    cmp/eq  r13,r11
    bt      7f
    cmp/gt  r11,r2
    bf      7f
    mov     r11,r0
    bra     8f
    sub     r2,r0
7:  cmp/eq  r13,r12
    bt      8f
    cmp/gt  r2,r12
    bf      8f
    mov     r12,r0
    sub     r2,r0
8:  mov.l   @(12,r8),r1
    mov.l   r0,@r1                  ! the shift
    mov.l   @(40,r8),r1
    jsr     @r1
    nop
    add     #32,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Lmv_noh:
    .long   -3251200
.Lmv_div:
    .long   sdiv32

! The rest of box_camera.c's walk: M_Shift, M_Clip, the orbit of Chase/Combat/
! Look and M_SmartShift. TRX_DC_ASMOFF3 bit 16777216 turns them off.
!
! Shift block (M_CAM_SH): 0 x* 4 y* 8 h* 12 tx 16 ty 20 th 24 left 28 top
! 32 right 36 bottom 40 target_square 44 min_square 48 shift_scale
! 52 flag (Shift: test_early_lb_shift; Clip: clip_shift_height).

! void dc_cam_shift(const M_CAM_SH *b);   box_camera.c M_Shift
! r8 the block, r9 l², r10 t², r11 t²+r², r12 b²+l², r13 t²+l², r7 target².
    .text
    .align 2
    .global _dc_cam_shift
_dc_cam_shift:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(12,r8),r1             ! tx
    mov.l   @(24,r8),r2
    mov     r1,r0
    sub     r2,r0
    mul.l   r0,r0
    sts     macl,r9                 ! l²
    mov.l   @(32,r8),r2
    mov     r1,r0
    sub     r2,r0
    mul.l   r0,r0
    sts     macl,r11                ! r²
    mov.l   @(16,r8),r1             ! ty
    mov.l   @(28,r8),r2
    mov     r1,r0
    sub     r2,r0
    mul.l   r0,r0
    sts     macl,r10                ! t²
    mov.l   @(36,r8),r2
    mov     r1,r0
    sub     r2,r0
    mul.l   r0,r0
    sts     macl,r12                ! b²
    add     r10,r11                 ! tr
    add     r9,r12                  ! bl
    mov     r10,r13
    add     r9,r13                  ! tl
    mov.l   @(40,r8),r7             ! target²
    cmp/gt  r7,r13                  ! target² < tl
    bf      sh_2
    bsr     sh_left_root            ! T: top >= bottom
    mov     #0,r6
    bra     sh_ret
    nop
sh_2:
    mov.l   @(44,r8),r1
    cmp/gt  r1,r13                  ! tl > min²
    bf      sh_3
    mov.l   @(24,r8),r0
    mov.l   @r8,r1
    mov.l   r0,@r1
    mov.l   @(28,r8),r0
    mov.l   @(4,r8),r1
    bra     sh_ret
    mov.l   r0,@r1
sh_3:
    cmp/gt  r7,r12                  ! target² < bl
    bf      sh_4
    bsr     sh_left_root
    mov     #1,r6                   ! top < bottom
    bra     sh_ret
    nop
sh_4:
    mov.l   @(52,r8),r0
    tst     r0,r0
    bt      sh_5
    mov.l   @(44,r8),r1
    cmp/gt  r1,r12                  ! early and bl > min²
    bf      sh_5
    bra     sh_lb
    nop
sh_5:
    mov.l   @(48,r8),r1
    mul.l   r7,r1
    sts     macl,r6                 ! the scaled target
    cmp/gt  r6,r11                  ! scaled < tr
    bf      sh_6
    mov     r6,r4
    sub     r10,r4
    cmp/pz  r4
    bf      sh_ret
    mov.l   .Lsh_sqrt,r1
    jsr     @r1
    nop
    mov.l   @(24,r8),r1
    mov.l   @(32,r8),r2
    cmp/gt  r1,r2                   ! left < right
    bt      1f
    neg     r0,r0
1:  mov.l   @(12,r8),r1
    add     r1,r0
    mov.l   @r8,r1
    mov.l   r0,@r1
    mov.l   @(28,r8),r0
    mov.l   @(4,r8),r1
    bra     sh_ret
    mov.l   r0,@r1
sh_6:
    mov.l   @(52,r8),r0
    tst     r0,r0
    bf      sh_rt
    cmp/gt  r11,r12                 ! bl > tr
    bt      sh_lb
sh_rt:
    mov.l   @(32,r8),r0
    mov.l   @r8,r1
    mov.l   r0,@r1
    mov.l   @(28,r8),r0
    mov.l   @(4,r8),r1
    bra     sh_ret
    mov.l   r0,@r1
sh_lb:
    mov.l   @(24,r8),r0
    mov.l   @r8,r1
    mov.l   r0,@r1
    mov.l   @(36,r8),r0
    mov.l   @(4,r8),r1
    mov.l   r0,@r1
sh_ret:
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! *x = left; s = target² - l²; if s >= 0, *y = ty ± sqrt(s): + when
! top >= bottom (r6 0) or when top < bottom (r6 1).
sh_left_root:
    sts.l   pr,@-r15
    mov.l   @(24,r8),r0
    mov.l   @r8,r1
    mov.l   r0,@r1
    mov     r7,r4
    sub     r9,r4
    cmp/pz  r4
    bf      2f
    mov.l   r6,@-r15
    mov.l   .Lsh_sqrt,r1
    jsr     @r1
    nop
    mov.l   @r15+,r6
    mov.l   @(28,r8),r1
    mov.l   @(36,r8),r2
    cmp/ge  r2,r1                   ! top >= bottom
    movt    r3
    xor     r6,r3                   ! 1: plus
    tst     r3,r3
    bf      1f
    neg     r0,r0
1:  mov.l   @(16,r8),r1
    add     r1,r0
    mov.l   @(4,r8),r1
    mov.l   r0,@r1
2:  lds.l   @r15+,pr
    rts
    nop

    .align 2
.Lsh_sqrt:
    .long   _dc_sqrt32

! void dc_cam_clip(const M_CAM_SH *b);   box_camera.c M_Clip
! r8 the block, r9 x diff, r10 y diff, r11 h diff, r12 height, r13 the run.
    .align 2
    .global _dc_cam_clip
_dc_cam_clip:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r1
    mov.l   @r1,r9
    mov.l   @(12,r8),r0
    sub     r0,r9                   ! x diff
    mov.l   @(4,r8),r1
    mov.l   @r1,r10
    mov.l   @(16,r8),r0
    sub     r0,r10                  ! y diff
    mov.l   @(8,r8),r1
    mov.l   @r1,r12                 ! height = *h
    mov     r12,r11
    mov.l   @(20,r8),r0
    sub     r0,r11                  ! h diff
    mov.l   @(24,r8),r1             ! left
    mov.l   @(32,r8),r2             ! right
    cmp/gt  r1,r2
    movt    r3                      ! right > left
    mov.l   @(12,r8),r2             ! tx
    cmp/gt  r2,r1
    movt    r0                      ! tx < left
    cmp/eq  r0,r3
    bt      cp_y
    tst     r9,r9
    bt      1f
    mov     r1,r13
    sub     r2,r13                  ! left - tx
    mul.l   r13,r10
    sts     macl,r4
    mov     r9,r5
    mov.l   .Lcp_div,r1
    jsr     @r1
    nop
    mov.l   @(16,r8),r1
    add     r1,r0
    mov.l   @(4,r8),r1
    mov.l   r0,@r1                  ! *y
    mul.l   r13,r11
    sts     macl,r4
    mov     r9,r5
    mov.l   .Lcp_div,r1
    jsr     @r1
    nop
    mov.l   @(20,r8),r1
    add     r1,r0
    mov     r0,r12                  ! height
1:  mov.l   @(24,r8),r0
    mov.l   @r8,r1
    mov.l   r0,@r1                  ! *x = left
cp_y:
    mov.l   @(28,r8),r1             ! top
    mov.l   @(36,r8),r2             ! bottom
    mov.l   @(16,r8),r3             ! ty
    mov.l   @(4,r8),r0
    mov.l   @r0,r4                  ! *y
    cmp/gt  r1,r2                   ! bottom > top
    bf      2f
    cmp/gt  r1,r3                   ! ty > top
    bf      cp_h
    cmp/gt  r4,r1                   ! *y < top
    bt      cp_do
    bra     cp_h
    nop
2:  cmp/gt  r2,r1                   ! bottom < top
    bf      cp_h
    cmp/gt  r3,r1                   ! ty < top
    bf      cp_h
    cmp/gt  r1,r4                   ! *y > top
    bf      cp_h
cp_do:
    tst     r10,r10
    bt      3f
    mov     r1,r13
    sub     r3,r13                  ! top - ty
    mul.l   r13,r9
    sts     macl,r4
    mov     r10,r5
    mov.l   .Lcp_div,r1
    jsr     @r1
    nop
    mov.l   @(12,r8),r1
    add     r1,r0
    mov.l   @r8,r1
    mov.l   r0,@r1                  ! *x
    mul.l   r13,r11
    sts     macl,r4
    mov     r10,r5
    mov.l   .Lcp_div,r1
    jsr     @r1
    nop
    mov.l   @(20,r8),r1
    add     r1,r0
    mov     r0,r12
3:  mov.l   @(28,r8),r0
    mov.l   @(4,r8),r1
    mov.l   r0,@r1                  ! *y = top
cp_h:
    mov.l   @(52,r8),r0
    tst     r0,r0
    bt      4f
    mov.l   @(8,r8),r1
    mov.l   r12,@r1
4:  lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Lcp_div:
    .long   sdiv32

! int32_t dc_cam_orbit(const M_CAM_ORBIT *b);   box_camera.c Chase/Combat/Look
! distance = dist * cos(elev) >> 14; out = centre + RotateYaw((0, 0, -distance),
! angle) with y = dist * sin(elev) >> 14; returns the distance.
! Block: 0 out (GAME_VECTOR) 4 centre (int32[3]) 8 dist 12 elev 16 angle
! 20 room 24 sin. r8 the block, r9 distance, r10 sin(angle), r11 cos(angle).
    .align 2
    .global _dc_cam_orbit
_dc_cam_orbit:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(12,r8),r4
    mov.l   .Lob_90,r1
    add     r1,r4
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov.l   @(8,r8),r1
    mul.l   r1,r0
    sts     macl,r9
    shar    r9                      ! >> 14
    mov     #-13,r1
    shad    r1,r9
    mov.l   @(16,r8),r0
    tst     r0,r0
    bt      ob_zero
    mov     r0,r4
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov     r0,r10
    mov.l   @(16,r8),r4
    mov.l   .Lob_90,r1
    add     r1,r4
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov     r0,r11
    ! x = ((-d) * s) >> 14, z = ((-d) * c) >> 14, in 64 bits.
    mov     r9,r2
    neg     r2,r2
    dmuls.l r2,r10
    sts     macl,r3
    sts     mach,r4
    mov     #-14,r1
    shld    r1,r3
    mov     #18,r1
    shld    r1,r4
    or      r4,r3
    mov     r3,r10                  ! x
    dmuls.l r2,r11
    sts     macl,r3
    sts     mach,r4
    mov     #-14,r1
    shld    r1,r3
    mov     #18,r1
    shld    r1,r4
    or      r4,r3
    bra     ob_y
    mov     r3,r11                  ! z
ob_zero:
    mov     #0,r10
    mov     r9,r11
    neg     r11,r11
ob_y:
    mov.l   @(12,r8),r4
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov.l   @(8,r8),r1
    mul.l   r1,r0
    sts     macl,r0
    shar    r0
    mov     #-13,r1
    shad    r1,r0                   ! y offset
    mov.l   @(4,r8),r1
    mov.l   @(0,r8),r2
    mov.l   @(4,r1),r3
    add     r3,r0
    mov.l   r0,@(4,r2)
    mov.l   @r1,r3
    add     r10,r3
    mov.l   r3,@r2
    mov.l   @(8,r1),r3
    add     r11,r3
    mov.l   r3,@(8,r2)
    mov.l   @(20,r8),r0
    mov.w   r0,@(12,r2)
    mov     r9,r0
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Lob_90:
    .long   16384

! void dc_cam_smart_shift(const M_CAM_SMART *b);   box_camera.c M_SmartShift
! Block: 0 target (GAME_VECTOR) 4 the camera's target 8 the camera's pos
! 12 test_shift_pair 16 the shift (dc_cam_shift / dc_cam_clip) 20 min²
! 24 shift_scale 28 the shift's flag 32 target² 36 los(a, b) 40 cbox(t)
! 44 tsec(t) 48 box(sector, x, z, gen) 52 good(x, y, z, room)
! 56 sec(pos, &room).
! Frame: 0 target_a 16 target_b 32 left 36 right 40 top 44 bottom
! 48 52 56 60 good left/right/top/bottom; 64.. the shift block (r14), its
! 56 60 the two axes.
! r8 the block, r9 target, r10 the camera's target, r11 box, r12 pair,
! r13 prefer_a.
    .macro SS_EDGE_L no
    mov.l   @(8,r9),r0
    mov.l   @(32,r15),r1
    cmp/gt  r0,r1                   ! z < left
    bf      \no
    mov.l   @(48,r15),r0
    tst     r0,r0
    bf      \no
    .endm
    .macro SS_EDGE_R no
    mov.l   @(8,r9),r0
    mov.l   @(36,r15),r1
    cmp/gt  r1,r0                   ! z > right
    bf      \no
    mov.l   @(52,r15),r0
    tst     r0,r0
    bf      \no
    .endm
    .macro SS_EDGE_T no
    mov.l   @r9,r0
    mov.l   @(40,r15),r1
    cmp/gt  r0,r1                   ! x < top
    bf      \no
    mov.l   @(56,r15),r0
    tst     r0,r0
    bf      \no
    .endm
    .macro SS_EDGE_B no
    mov.l   @r9,r0
    mov.l   @(44,r15),r1
    cmp/gt  r1,r0                   ! x > bottom
    bf      \no
    mov.l   @(60,r15),r0
    tst     r0,r0
    bf      \no
    .endm
! T = a < b for the words at a's offset in ra and b's in rb.
    .macro SS_LT ra, oa, rb, ob
    mov.l   @(\oa,\ra),r0
    mov.l   @(\ob,\rb),r1
    cmp/gt  r0,r1
    .endm
! One side's good sector and its box: test in r13 (x or z by \isx), keeps
! the wider bound at \bo (frame) from the box's \fo when \cmp holds.
    .macro SS_SIDE isx, bo, go, fo, wider
    .if \isx
    mov     r13,r4
    mov.l   @(4,r9),r5
    mov.l   @(8,r9),r6
    .else
    mov.l   @r9,r4
    mov.l   @(4,r9),r5
    mov     r13,r6
    .endif
    mov.w   @(12,r9),r0
    mov     r0,r7
    mov.l   @(52,r8),r1
    jsr     @r1
    nop
    mov.l   r0,@(\go,r15)
    tst     r0,r0
    bt      91f
    mov     r0,r4
    .if \isx
    mov     r13,r5
    mov.l   @(8,r9),r6
    .else
    mov.l   @r9,r5
    mov     r13,r6
    .endif
    mov     #0,r7
    mov.l   @(48,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      92f
    mov.l   @(\fo,r0),r1
    mov.l   @(\bo,r15),r2
    .if \wider
    cmp/gt  r2,r1                   ! the box's bound past ours (greater)
    .else
    cmp/gt  r1,r2                   ! (less)
    .endif
    bf      92f
    bra     92f
    mov.l   r1,@(\bo,r15)
91: tst     r12,r12
    bt      92f
    mov.l   r13,@(\bo,r15)
92:
    .endm

    .align 2
    .global _dc_cam_smart_shift
_dc_cam_smart_shift:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-128,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r12
    mov     r15,r14
    add     #64,r14
    mov.l   @(32,r8),r0             ! the shift block's constants
    mov.l   r0,@(40,r14)
    mov.l   @(20,r8),r0
    mov.l   r0,@(44,r14)
    mov.l   @(24,r8),r0
    mov.l   r0,@(48,r14)
    mov.l   @(28,r8),r0
    mov.l   r0,@(52,r14)
    mov     r10,r4                  ! LOS_Check(&camera target, target)
    mov     r9,r5
    mov.l   @(36,r8),r1
    jsr     @r1
    nop
    mov     r10,r4
    mov.l   @(40,r8),r1
    jsr     @r1
    nop
    mov     r0,r11                  ! the camera target's box
    mov     r9,r4
    mov.l   @(44,r8),r1
    jsr     @r1
    nop
    mov     r0,r4                   ! the target's sector
    mov.l   @(8,r9),r0
    mov.l   @r11,r1
    cmp/gt  r0,r1                   ! z < left
    bt      1f
    mov.l   @(4,r11),r1
    cmp/gt  r1,r0                   ! z > right
    bt      1f
    mov.l   @r9,r0
    mov.l   @(8,r11),r1
    cmp/gt  r0,r1                   ! x < top
    bt      1f
    mov.l   @(12,r11),r1
    cmp/gt  r1,r0                   ! x > bottom
    bf      2f
1:  mov.l   @r9,r5
    mov.l   @(8,r9),r6
    mov     #1,r7
    mov.l   @(48,r8),r1
    jsr     @r1
    nop
    mov     r0,r11
2:  mov.l   @r11,r0
    mov.l   r0,@(32,r15)
    mov.l   @(4,r11),r0
    mov.l   r0,@(36,r15)
    mov.l   @(8,r11),r0
    mov.l   r0,@(40,r15)
    mov.l   @(12,r11),r0
    mov.l   r0,@(44,r15)
    mov     #-4,r2
    shll8   r2
    not     r2,r2                   ! 1023
    mov     #4,r3
    shll8   r3                      ! WALL_L
    mov.l   @(8,r9),r13             ! left: ROUND_TO_SECTOR_END(z - WALL_L)
    sub     r3,r13
    or      r2,r13
    SS_SIDE 0, 32, 48, 0, 0
    mov     #-4,r2
    shll8   r2
    not     r2,r2                   ! 1023
    mov     #4,r3
    shll8   r3                      ! WALL_L
    mov.l   @(8,r9),r13             ! right: ROUND_TO_SECTOR(z + WALL_L)
    add     r3,r13
    not     r2,r2
    and     r2,r13
    SS_SIDE 0, 36, 52, 4, 1
    mov     #-4,r2
    shll8   r2
    not     r2,r2                   ! 1023
    mov     #4,r3
    shll8   r3                      ! WALL_L
    mov.l   @r9,r13                 ! top: ROUND_TO_SECTOR_END(x - WALL_L)
    sub     r3,r13
    or      r2,r13
    SS_SIDE 1, 40, 56, 8, 0
    mov     #-4,r2
    shll8   r2
    not     r2,r2                   ! 1023
    mov     #4,r3
    shll8   r3                      ! WALL_L
    mov.l   @r9,r13                 ! bottom: ROUND_TO_SECTOR(x + WALL_L)
    add     r3,r13
    not     r2,r2
    and     r2,r13
    SS_SIDE 1, 44, 60, 12, 1
    mov     #1,r1
    shll8   r1                      ! STEP_L
    mov.l   @(32,r15),r0
    add     r1,r0
    mov.l   r0,@(32,r15)
    mov.l   @(36,r15),r0
    sub     r1,r0
    mov.l   r0,@(36,r15)
    mov.l   @(40,r15),r0
    add     r1,r0
    mov.l   r0,@(40,r15)
    mov.l   @(44,r15),r0
    sub     r1,r0
    mov.l   r0,@(44,r15)
    mov.l   @r9,r0                  ! target_a = target_b = *target
    mov.l   r0,@(0,r15)
    mov.l   r0,@(16,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov.l   r0,@(20,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov.l   r0,@(24,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    mov.w   r0,@(28,r15)
    tst     r12,r12
    bf      ss_pair
    mov     #1,r13                  ! prefer_a = !pair
    SS_EDGE_L 3f
    SS_LT   r9, 0, r10, 0           ! x < the camera target's x
    bt      ss_a1
    bra     ss_a2
    nop
3:  SS_EDGE_R 4f
    SS_LT   r9, 0, r10, 0
    bt      ss_b1
    bra     ss_b2
    nop
4:  SS_EDGE_T 5f
    SS_LT   r9, 8, r10, 8           ! z < the camera target's z
    bt      ss_c1
    bra     ss_c2
    nop
5:  SS_EDGE_B ss_ret
    SS_LT   r9, 8, r10, 8
    bt      ss_d1
    bra     ss_d2
    nop
ss_pair:
    mov.l   @(8,r9),r0              ! |z - tz| > |x - tx|
    mov.l   @(8,r10),r1
    sub     r1,r0
    cmp/pz  r0
    bt      1f
    neg     r0,r0
1:  mov.l   @r9,r2
    mov.l   @r10,r1
    sub     r1,r2
    cmp/pz  r2
    bt      2f
    neg     r2,r2
2:  cmp/gt  r2,r0
    bf      ss_p2
    SS_EDGE_L 3f
    mov.l   @(8,r8),r3
    SS_LT   r3, 0, r10, 0           ! the camera's x < its target's
    bra     ss_a1
    movt    r13
3:  SS_EDGE_R 4f
    mov.l   @(8,r8),r3
    SS_LT   r3, 0, r10, 0
    bra     ss_b1
    movt    r13
4:  SS_EDGE_T 5f
    SS_LT   r9, 8, r10, 8
    bra     ss_c1
    movt    r13
5:  SS_EDGE_B ss_ret
    SS_LT   r9, 8, r10, 8
    bra     ss_d1
    movt    r13
ss_p2:
    SS_EDGE_T 3f
    mov.l   @(8,r8),r3
    SS_LT   r3, 8, r10, 8           ! the camera's z < its target's
    bra     ss_c1
    movt    r13
3:  SS_EDGE_B 4f
    mov.l   @(8,r8),r3
    SS_LT   r3, 8, r10, 8
    bra     ss_d1
    movt    r13
4:  SS_EDGE_L 5f
    SS_LT   r9, 0, r10, 0
    bra     ss_a1
    movt    r13
5:  SS_EDGE_R ss_ret
    SS_LT   r9, 0, r10, 0
    bra     ss_b1
    movt    r13

! The pairs: r4 axis 1, r5 axis 2, r6 l1, r7 l2, r2 r1, r3 r2 (frame words).
ss_a1:                              ! z, x, left, top, right, bottom
    mov     #8,r4
    mov     #0,r5
    mov.l   @(32,r15),r6
    mov.l   @(40,r15),r7
    mov.l   @(36,r15),r2
    bra     ss_do
    mov.l   @(44,r15),r3
ss_a2:                              ! z, x, left, bottom, right, top
    mov     #8,r4
    mov     #0,r5
    mov.l   @(32,r15),r6
    mov.l   @(44,r15),r7
    mov.l   @(36,r15),r2
    bra     ss_do
    mov.l   @(40,r15),r3
ss_b1:                              ! z, x, right, top, left, bottom
    mov     #8,r4
    mov     #0,r5
    mov.l   @(36,r15),r6
    mov.l   @(40,r15),r7
    mov.l   @(32,r15),r2
    bra     ss_do
    mov.l   @(44,r15),r3
ss_b2:                              ! z, x, right, bottom, left, top
    mov     #8,r4
    mov     #0,r5
    mov.l   @(36,r15),r6
    mov.l   @(44,r15),r7
    mov.l   @(32,r15),r2
    bra     ss_do
    mov.l   @(40,r15),r3
ss_c1:                              ! x, z, top, left, bottom, right
    mov     #0,r4
    mov     #8,r5
    mov.l   @(40,r15),r6
    mov.l   @(32,r15),r7
    mov.l   @(44,r15),r2
    bra     ss_do
    mov.l   @(36,r15),r3
ss_c2:                              ! x, z, top, right, bottom, left
    mov     #0,r4
    mov     #8,r5
    mov.l   @(40,r15),r6
    mov.l   @(36,r15),r7
    mov.l   @(44,r15),r2
    bra     ss_do
    mov.l   @(32,r15),r3
ss_d1:                              ! x, z, bottom, left, top, right
    mov     #0,r4
    mov     #8,r5
    mov.l   @(44,r15),r6
    mov.l   @(32,r15),r7
    mov.l   @(40,r15),r2
    bra     ss_do
    mov.l   @(36,r15),r3
ss_d2:                              ! x, z, bottom, right, top, left
    mov     #0,r4
    mov     #8,r5
    mov.l   @(44,r15),r6
    mov.l   @(36,r15),r7
    mov.l   @(40,r15),r2
    bra     ss_do
    mov.l   @(32,r15),r3

ss_do:
    mov.l   r2,@(32,r14)            ! right
    mov.l   r6,@(24,r14)            ! left
    mov.l   r7,@(28,r14)            ! top
    mov.l   r3,@(36,r14)            ! bottom
    mov.l   r4,@(56,r14)
    mov.l   r5,@(60,r14)
    mov     r4,r0
    mov.l   @(r0,r10),r1
    mov.l   r1,@(12,r14)            ! tx
    mov     r5,r0
    mov.l   @(r0,r10),r1
    mov.l   r1,@(16,r14)            ! ty
    mov.l   @(4,r10),r1
    mov.l   r1,@(20,r14)            ! th
    mov     r15,r0                  ! into target_a
    add     r4,r0
    mov.l   r0,@r14
    mov     r15,r0
    add     r5,r0
    mov.l   r0,@(4,r14)
    mov     r15,r0
    add     #4,r0
    mov.l   r0,@(8,r14)
    mov     r14,r4
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    mov.l   @(28,r14),r0            ! target_b: top and bottom swapped
    mov.l   @(36,r14),r1
    mov.l   r1,@(28,r14)
    mov.l   r0,@(36,r14)
    mov     r15,r0
    add     #16,r0
    mov.l   @(56,r14),r1
    add     r0,r1
    mov.l   r1,@r14
    mov.l   @(60,r14),r1
    add     r0,r1
    mov.l   r1,@(4,r14)
    add     #4,r0
    mov.l   r0,@(8,r14)
    mov     r14,r4
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    tst     r12,r12
    bt      2f
    tst     r13,r13
    bt      1f
    mov     r10,r4                  ! prefer_a = LOS_Check(target, a)
    mov     r15,r5
    mov.l   @(36,r8),r1
    jsr     @r1
    nop
    mov     r0,r13                  ! (0 or 1)
    bra     2f
    nop
1:  mov     r10,r4                  ! prefer_a = !LOS_Check(target, b)
    mov     r15,r5
    add     #16,r5
    mov.l   @(36,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    movt    r13
2:  mov     r15,r1
    tst     r13,r13
    bf      3f
    add     #16,r1
3:  mov.l   @r1,r0
    mov.l   r0,@r9
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r9)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r9)
    mov     r9,r4                   ! Room_GetSector(target->pos, &room)
    mov     r9,r5
    add     #12,r5
    mov.l   @(56,r8),r1
    jsr     @r1
    nop
ss_ret:
    add     #127,r15
    add     #1,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! The rest of TR3's camera (camera/los_camera.c): M_Move, M_GetIdeal, the
! target's fix of Chase/Combat and M_Look's walk and close. TRX_DC_ASMOFF3 bit
! 33554432 turns them off. The floor data stays in C, in the C's order:
!   int32_t sw(const int32_t pos[3], int16_t *room, int32_t out[3]):
!       Room_GetSector; out[2] = the room's max_ceiling - STEP_L; returns
!       whether the room is a swamp;
!   int32_t hc(const int32_t pos[3], int16_t *room, int32_t out[3], tilts):
!       the same, with out[0] the height and out[1] the ceiling (fixed tilts
!       or not);
!   void sec(const int32_t pos[3], int16_t *room): Room_GetSector alone;
!   bool los(GAME_VECTOR *a, GAME_VECTOR *b, int32_t shift): M_LOS.

! Copies the 16 bytes of a GAME_VECTOR from \src to \dst (r0 the scratch).
    .macro C3_COPY src, dst
    mov.l   @\src,r0
    mov.l   r0,@\dst
    mov.l   @(4,\src),r0
    mov.l   r0,@(4,\dst)
    mov.l   @(8,\src),r0
    mov.l   r0,@(8,\dst)
    mov.l   @(12,\src),r0
    mov.l   r0,@(12,\dst)
    .endm

! T = the floor data at out (frame 16 20) bad for y in \ry: y < c, y > h,
! c >= h, either NO_HEIGHT (r13).
    .macro C3_BAD ry
    mov.l   @(16,r15),r1
    mov.l   @(20,r15),r2
    cmp/gt  \ry,r2                  ! y < c
    bt      81f
    cmp/gt  r1,\ry                  ! y > h
    bt      81f
    cmp/ge  r1,r2                   ! c >= h
    bt      81f
    cmp/eq  r13,r1
    bt      81f
    cmp/eq  r13,r2
81:
    .endm

! void dc_cam3_move(const M_CAM3_MOVE *b);   los_camera.c M_Move
! Block: 0 the camera's pos 4 ideal 8 speed 12 m_LastIdeal.pos 16 the
! camera's target 20 &m_Snaps 24 state() 28 bounce() 32 sw 36 hc 40 sec
! 44 los. Frame: 0 pos 12 room 16 out 28 sample / start 44 target.
! r8 the block, r9 the camera, r10 ideal, r11 speed, r13 NO_HEIGHT.
    .text
    .align 2
    .global _dc_cam3_move
_dc_cam3_move:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-60,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    mov.l   .Lc3_noh,r13
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov.l   @(12,r8),r12
    tst     r0,r0
    bt      1f
    C3_COPY r10, r12                ! m_LastIdeal.pos = *ideal
    bra     2f
    nop
1:  C3_COPY r12, r10                ! *ideal = m_LastIdeal.pos
2:  mov     #0,r12
3:  mov     r12,r0
    mov.l   @(r0,r10),r4
    mov.l   @(r0,r9),r1
    sub     r1,r4
    mov     r11,r5
    mov.l   .Lc3_div,r1
    jsr     @r1
    nop
    mov     r0,r1
    mov     r12,r0
    mov.l   @(r0,r9),r2
    add     r1,r2
    mov.l   r2,@(r0,r9)
    add     #4,r12
    mov     #12,r0
    cmp/ge  r0,r12
    bf      3b
    mov.w   @(12,r10),r0
    mov.w   r0,@(12,r9)
    mov.l   @(28,r8),r1             ! Camera_ApplyBounce
    jsr     @r1
    nop
    mov.l   @r9,r0                  ! pos and its room
    mov.l   r0,@(0,r15)
    mov.l   r0,@(28,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov     #1,r1
    shll8   r1
    add     r1,r0
    mov.l   r0,@(32,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov.l   r0,@(36,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    mov     r15,r4                  ! the sample, a step down
    add     #28,r4
    mov     r15,r5
    add     #12,r5
    mov     r15,r6
    add     #16,r6
    mov.l   @(32,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      4f
    mov.l   @(24,r15),r0            ! a swamp: up to its ceiling
    mov.l   r0,@(4,r15)
    mov     r15,r4
    mov     r9,r5
    add     #12,r5
    mov.l   @(40,r8),r1
    jsr     @r1
    nop
4:  bsr     c3m_hc
    nop
    mov.l   @(4,r15),r3
    mov.l   @(16,r15),r1
    mov.l   @(20,r15),r2
    cmp/gt  r3,r2                   ! y < ceiling
    bt      5f
    cmp/gt  r1,r3                   ! y > height
    bf      c3m_fix
5:  mov.l   @(16,r8),r4             ! M_LOS(&target, &pos, 0)
    mov     r9,r5
    mov     #0,r6
    mov.l   @(44,r8),r1
    jsr     @r1
    nop
    mov.w   .Lc3_768,r3
    mov     #0,r12
6:  mov     r12,r0
    mov.l   @(r0,r9),r1
    mov.l   @(r0,r10),r2
    sub     r2,r1
    cmp/pz  r1
    bt      7f
    neg     r1,r1
7:  cmp/ge  r3,r1
    bt      c3m_fix
    add     #4,r12
    mov     #12,r0
    cmp/ge  r0,r12
    bf      6b
    mov     r15,r1                  ! start = *ideal, target = the camera
    add     #28,r1
    C3_COPY r10, r1
    mov     r15,r1
    add     #44,r1
    C3_COPY r9, r1
    mov     r15,r4
    add     #28,r4
    mov     r15,r5
    add     #44,r5
    mov     #0,r6
    mov.l   @(44,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bf      c3m_fix
    mov.l   @(20,r8),r1
    mov.l   @r1,r0
    add     #1,r0
    mov     #8,r1
    cmp/ge  r1,r0
    bf      8f
    C3_COPY r10, r9                 ! snap
    mov     #0,r0
8:  mov.l   @(20,r8),r1
    mov.l   r0,@r1
c3m_fix:
    mov.l   @r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    bsr     c3m_hc
    nop
    mov.l   @(16,r15),r1            ! height
    mov.l   @(20,r15),r2            ! ceiling
    mov.l   @(4,r15),r3             ! y
    cmp/eq  r13,r1
    bt      c3m_ideal
    cmp/eq  r13,r2
    bt      c3m_ideal
    cmp/ge  r1,r2
    bt      c3m_ideal               ! ceiling >= height
    mov.w   .Lc3_255,r4
    mov     r3,r5
    sub     r4,r5                   ! y - 255
    mov     r3,r6
    add     r4,r6                   ! y + 255
    cmp/gt  r5,r2                   ! ceiling > y - 255
    movt    r7
    cmp/gt  r1,r6                   ! height < y + 255
    bf      9f
    tst     r7,r7
    bt      10f
    mov     r2,r0
    add     r1,r0
    bra     c3m_y
    shar    r0
10: mov     r1,r0
    bra     c3m_y
    sub     r4,r0
9:  tst     r7,r7
    bt      c3m_sec
    mov     r2,r0
    bra     c3m_y
    add     r4,r0
c3m_ideal:
    C3_COPY r10, r9
    bra     c3m_sec
    nop
c3m_y:
    mov.l   r0,@(4,r9)
c3m_sec:
    mov     r9,r4
    mov     r9,r5
    add     #12,r5
    mov.l   @(40,r8),r1
    jsr     @r1
    nop
    add     #60,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! hc(&pos, &room, out, fixed tilts) on the frame (4 lower here).
c3m_hc:
    sts.l   pr,@-r15
    mov     r15,r4
    add     #4,r4
    mov     r15,r5
    add     #16,r5
    mov     r15,r6
    add     #20,r6
    mov     #1,r7
    mov.l   @(36,r8),r1
    jsr     @r1
    nop
    lds.l   @r15+,pr
    rts
    nop

    .align 2
.Lc3_noh:
    .long   -3251200
.Lc3_div:
    .long   sdiv32
.Lc3_768:
    .short  768
.Lc3_255:
    .short  255

! void dc_cam3_ideal(const M_CAM3_IDEAL *b);   los_camera.c M_GetIdeal
! Block: 0 out 4 the camera's target 8 the camera's pos 12 distance
! 16 elevation 20 target_distance 24 the first angle 28 sin 32 los.
! Frame: 0 ideal 0, 16 the current, 32 the best, 48 temp 0, 64 temp 1 (r14).
! r8 the block, r9 i, r10 farthest, r11 the best, r12 the target, r13 rise.
    .align 2
    .global _dc_cam3_ideal
_dc_cam3_ideal:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-80,r15
    mov     r4,r8
    mov.l   @(4,r8),r12
    mov     r15,r14
    add     #64,r14
    mov.l   @(16,r8),r4             ! rise = sin(elevation) * distance >> 14
    mov.l   @(28,r8),r1
    jsr     @r1
    nop
    mov.l   @(20,r8),r1
    mul.l   r1,r0
    sts     macl,r13
    shar    r13
    mov     #-13,r1
    shad    r1,r13
    mov.l   .Lci_far,r10
    mov     r15,r11
    mov     #0,r9
ci_loop:
    mov     r15,r6                  ! the slot: ideal 0 or the current
    tst     r9,r9
    bt      1f
    add     #16,r6
1:  mov.l   r6,@-r15
    tst     r9,r9
    bf      2f
    bra     3f
    mov.l   @(24,r8),r4             ! the first: target angle + rot y
2:  mov     r9,r4
    add     #-1,r4
    shll8   r4
    shll2   r4
    shll2   r4
    shll2   r4
    exts.w  r4,r4                   ! (i - 1) << 14 as int16
3:  bsr     ci_rot
    nop
    mov.l   @r15+,r6
    mov.l   @r12,r2                 ! x
    add     r2,r0
    mov.l   r0,@r6
    mov.l   @(4,r12),r2             ! y + rise
    add     r13,r2
    mov.l   r2,@(4,r6)
    mov.l   @(8,r12),r2             ! z
    add     r2,r1
    mov.l   r1,@(8,r6)
    mov.w   @(12,r12),r0            ! the room (the rest zero)
    extu.w  r0,r0
    mov.l   r0,@(12,r6)
    mov.l   r6,@-r15
    mov     r12,r4                  ! M_LOS(&target, slot, 200)
    mov     r6,r5
    mov     #100,r6
    add     r6,r6
    mov.l   @(32,r8),r1
    jsr     @r1
    nop
    mov.l   @r15+,r6
    tst     r0,r0
    bt      ci_blocked
    tst     r9,r9
    bt      ci_first                ! the first in sight: it
    mov     r15,r1                  ! temp 0 = slot, temp 1 = the pos
    add     #48,r1
    C3_COPY r6, r1
    mov.l   @(8,r8),r1
    C3_COPY r1, r14
    mov     r15,r4
    add     #48,r4
    mov     r14,r5
    mov     #0,r6
    mov.l   @(32,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      ci_next
    mov     r15,r6
    add     #16,r6
    mov.l   @(8,r8),r1              ! the distance² to the camera
    bsr     ci_dist
    nop
    cmp/gt  r0,r10                  ! < farthest
    bf      ci_next
    mov     r0,r10
    mov     r15,r11
    add     #32,r11
    mov     r15,r1
    add     #16,r1
    C3_COPY r1, r11
    bra     ci_next
    nop
ci_blocked:
    tst     r9,r9
    bf      ci_next
    mov     r15,r6
    mov     r12,r1                  ! the distance² to the target
    bsr     ci_dist
    nop
    mov.l   .Lci_9,r1
    cmp/gt  r1,r0                   ! > 0x90000: it
    bt      ci_first
ci_next:
    add     #1,r9
    mov     #5,r0
    cmp/ge  r0,r9
    bf      ci_loop
    bra     ci_out
    nop
ci_first:
    mov     r15,r11
ci_out:
    mov.l   @(0,r8),r1
    C3_COPY r11, r1
    add     #80,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! (x, z) of (0, 0, -distance) turned by the angle in r4 (int16), in r0 r1.
! Saves pr; r2-r7 clobbered.
ci_rot:
    sts.l   pr,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   @(12,r8),r9
    neg     r9,r9                   ! -distance
    tst     r4,r4
    bf      1f
    mov     #0,r0
    bra     2f
    mov     r9,r1
1:  mov.l   r4,@-r15
    mov.l   @(28,r8),r1
    jsr     @r1
    nop
    mov     r0,r10                  ! sin
    mov.l   @r15+,r4
    mov.l   .Lci_90,r1
    add     r1,r4
    mov.l   @(28,r8),r1
    jsr     @r1
    nop                             ! cos in r0
    dmuls.l r9,r0
    sts     macl,r1
    sts     mach,r2
    mov     #-14,r3
    shld    r3,r1
    mov     #18,r3
    shld    r3,r2
    or      r2,r1                   ! z
    dmuls.l r9,r10
    sts     macl,r0
    sts     mach,r2
    mov     #-14,r3
    shld    r3,r0
    mov     #18,r3
    shld    r3,r2
    or      r2,r0                   ! x
2:  mov.l   @r15+,r10
    mov.l   @r15+,r9
    lds.l   @r15+,pr
    rts
    nop

! (a.x - b.x)² + (a.z - b.z)² for a in r1, b in r6, in r0.
ci_dist:
    mov.l   @r1,r2
    mov.l   @r6,r3
    sub     r3,r2
    mul.l   r2,r2
    sts     macl,r0
    mov.l   @(8,r1),r2
    mov.l   @(8,r6),r3
    sub     r3,r2
    mul.l   r2,r2
    sts     macl,r2
    rts
    add     r2,r0

    .align 2
.Lci_far:
    .long   0x7FFFFFFF
.Lci_9:
    .long   0x90000
.Lci_90:
    .long   16384

! void dc_cam3_target(const M_CAM3_TARGET *b);   los_camera.c Chase/Combat
! The camera's target kept a margin within its floor and ceiling.
! Block: 0 the target 4 &target_elevation (int16) 8 margin 12
! m_LastIdeal.target 16 sw 20 hc 24 sec. Frame: 0 pos 12 room 16 out.
! r8 the block, r9 the target, r10 margin, r13 NO_HEIGHT.
    .align 2
    .global _dc_cam3_target
_dc_cam3_target:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-28,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(8,r8),r10
    mov.l   .Lct_noh,r13
    mov.l   @r9,r0                  ! the sample, a step down
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov     #1,r1
    shll8   r1
    add     r1,r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    mov     r15,r4
    mov     r15,r5
    add     #12,r5
    mov     r15,r6
    add     #16,r6
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      1f
    mov.l   @(24,r15),r0
    mov.l   r0,@(4,r9)
1:  mov.l   @r9,r0                  ! pos
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov     r15,r4                  ! the floor data, the target's room
    mov     r9,r5
    add     #12,r5
    mov     r15,r6
    add     #16,r6
    mov     #1,r7
    mov.l   @(20,r8),r1
    jsr     @r1
    nop
    mov.l   @(16,r15),r1            ! height
    mov.l   @(20,r15),r2            ! ceiling
    mov.l   @(4,r15),r3             ! y
    mov     r1,r4
    sub     r10,r4                  ! height - m
    mov     r2,r5
    add     r10,r5                  ! ceiling + m
    cmp/gt  r4,r5
    bf      2f
    cmp/eq  r13,r1
    bt      2f
    cmp/eq  r13,r2
    bt      2f
    mov     r1,r0
    add     r2,r0
    bra     4f
    shar    r0
2:  cmp/gt  r4,r3                   ! y > height - m
    bf      3f
    cmp/eq  r13,r1
    bt      3f
    bra     4f
    mov     r4,r0
3:  cmp/gt  r3,r5                   ! y < ceiling + m
    bf      5f
    cmp/eq  r13,r2
    bt      5f
    mov     r5,r0
4:  mov.l   r0,@(4,r9)
    mov.l   @(4,r8),r1
    mov     #0,r0
    mov.w   r0,@r1                  ! target_elevation = 0
5:  mov     r9,r4                   ! Room_GetSector(target, &its room)
    mov     r9,r5
    add     #12,r5
    mov.l   @(24,r8),r1
    jsr     @r1
    nop
    mov.l   @r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(12,r15)
    mov     r15,r4
    mov     r15,r5
    add     #12,r5
    mov     r15,r6
    add     #16,r6
    mov     #1,r7
    mov.l   @(20,r8),r1
    jsr     @r1
    nop
    mov.l   @(4,r15),r3
    C3_BAD  r3
    bf      6f
    mov.l   @(12,r8),r1
    C3_COPY r1, r9                  ! back to the last good target
6:  add     #28,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Lct_noh:
    .long   -3251200

! void dc_cam3_look_walk(const M_CAM3_WALK *b);   los_camera.c M_Look
! From Lara's head out along delta in 8 steps while the place is good.
! Block: 0 pos (int32[3]) 4 delta 8 &room (int16) 12 sw 16 hc.
! Frame: 0 the sample 12 the next room 16 out. r8 the block, r9 pos,
! r10 delta, r11 i, r13 NO_HEIGHT.
    .align 2
    .global _dc_cam3_look_walk
_dc_cam3_look_walk:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-28,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(4,r8),r10
    mov.l   .Llw_noh,r13
    mov     #0,r11
lw_loop:
    mov     #8,r0
    cmp/ge  r0,r11
    bt      lw_done
    mov.l   @(8,r8),r1
    mov.w   @r1,r0
    mov.w   r0,@(12,r15)            ! next = room
    mov.l   @r9,r0
    mov.l   r0,@(0,r15)
    mov.l   @(4,r9),r0
    mov     #1,r1
    shll8   r1
    add     r1,r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(8,r15)
    mov     r15,r4
    mov     r15,r5
    add     #12,r5
    mov     r15,r6
    add     #16,r6
    mov.l   @(12,r8),r1
    jsr     @r1
    nop
    tst     r0,r0
    bt      1f
    mov.l   @(24,r15),r0            ! a swamp: at its ceiling, done
    bra     lw_done
    mov.l   r0,@(4,r9)
1:  mov     r9,r4
    mov     r15,r5
    add     #12,r5
    mov     r15,r6
    add     #16,r6
    mov     #0,r7
    mov.l   @(16,r8),r1
    jsr     @r1
    nop
    mov.l   @(4,r9),r3
    C3_BAD  r3
    bt      lw_done
    mov.w   @(12,r15),r0
    mov.l   @(8,r8),r1
    mov.w   r0,@r1                  ! room = next
    mov.l   @r9,r0
    mov.l   @r10,r1
    add     r1,r0
    mov.l   r0,@r9
    mov.l   @(4,r9),r0
    mov.l   @(4,r10),r1
    add     r1,r0
    mov.l   r0,@(4,r9)
    mov.l   @(8,r9),r0
    mov.l   @(8,r10),r1
    add     r1,r0
    mov.l   r0,@(8,r9)
    bra     lw_loop
    add     #1,r11
lw_done:
    tst     r11,r11
    bt      2f
    mov.l   @r9,r0
    mov.l   @r10,r1
    sub     r1,r0
    mov.l   r0,@r9
    mov.l   @(4,r9),r0
    mov.l   @(4,r10),r1
    sub     r1,r0
    mov.l   r0,@(4,r9)
    mov.l   @(8,r9),r0
    mov.l   @(8,r10),r1
    sub     r1,r0
    mov.l   r0,@(8,r9)
2:  add     #28,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

    .align 2
.Llw_noh:
    .long   -3251200

! void dc_cam3_look_close(const M_CAM3_CLOSE *b);   los_camera.c M_Look
! The camera a quarter of the way to its ideal (or there when fixed), kept
! within the floor and the ceiling, back to Lara's head when the place is bad.
! Block: 0 the camera's pos 4 its target 8 ideal 12 pos_3 16 pos_1 20 fixed
! 24 Lara's room 28 same type 32 bounce() 36 hc 40 sec 44 los.
! Frame: 0 pos 12 room 16 out. r8 the block, r9 the camera, r10 its target,
! r13 NO_HEIGHT.
    .align 2
    .global _dc_cam3_look_close
_dc_cam3_look_close:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-28,r15
    mov     r4,r8
    mov.l   @(0,r8),r9
    mov.l   @(4,r8),r10
    mov.l   .Llc_noh,r13
    mov.l   @(8,r8),r11             ! ideal
    mov.l   @(12,r8),r12            ! pos_3
    mov.l   @(20,r8),r0
    tst     r0,r0
    bt      1f
    mov.l   @r11,r0                 ! fixed: there
    mov.l   r0,@r9
    mov.l   @(4,r11),r0
    mov.l   r0,@(4,r9)
    mov.l   @(8,r11),r0
    mov.l   r0,@(8,r9)
    mov.l   @r12,r0
    mov.l   r0,@r10
    mov.l   @(4,r12),r0
    mov.l   r0,@(4,r10)
    mov.l   @(8,r12),r0
    bra     2f
    mov.l   r0,@(8,r10)
1:  mov     #0,r3                   ! a quarter of the way
3:  mov     r3,r0
    mov.l   @(r0,r9),r1
    mov.l   @(r0,r11),r2
    sub     r1,r2
    shar    r2
    shar    r2
    add     r2,r1
    mov.l   r1,@(r0,r9)
    mov.l   @(r0,r10),r1
    mov.l   @(r0,r12),r2
    sub     r1,r2
    shar    r2
    shar    r2
    add     r2,r1
    mov.l   r1,@(r0,r10)
    add     #4,r3
    mov     #12,r0
    cmp/ge  r0,r3
    bf      3b
2:  mov.l   @(24,r8),r0
    mov.w   r0,@(12,r10)            ! the target's room: Lara's
    mov.l   @(28,r8),r0
    tst     r0,r0
    bt      4f
    mov.l   @(32,r8),r1
    jsr     @r1
    nop
4:  bsr     lc_sec_cam
    nop
    bsr     lc_hc
    nop
    mov.l   @(16,r15),r1            ! height
    mov.l   @(20,r15),r2            ! ceiling
    cmp/eq  r13,r2
    bt      lc_2
    cmp/eq  r13,r1
    bt      lc_2
    cmp/gt  r2,r1                   ! height > ceiling
    bf      lc_2
    mov.l   @(4,r15),r3
    mov.w   .Llc_255,r4
    mov     r3,r5
    sub     r4,r5                   ! y - 255
    mov     r3,r6
    add     r4,r6                   ! y + 255
    cmp/gt  r5,r2                   ! ceiling > y - 255
    movt    r7
    cmp/gt  r1,r6                   ! height < y + 255
    bf      5f
    tst     r7,r7
    bt      6f
    mov     r2,r0
    add     r1,r0
    bra     7f
    shar    r0
6:  mov     r1,r0
    bra     7f
    sub     r4,r0
5:  tst     r7,r7
    bt      lc_2
    mov     r2,r0
    add     r4,r0
7:  mov.l   r0,@(4,r9)
lc_2:
    bsr     lc_hc
    nop
    tst     r0,r0
    bt      8f
    mov.l   @(24,r15),r0            ! a swamp: at its ceiling
    bra     lc_3
    mov.l   r0,@(4,r9)
8:  mov.l   @(4,r15),r3
    C3_BAD  r3
    bf      lc_3
    mov     r10,r4                  ! M_LOS(&target, &pos, 0)
    mov     r9,r5
    mov     #0,r6
    mov.l   @(44,r8),r1
    jsr     @r1
    nop
lc_3:
    bsr     lc_hc
    nop
    tst     r0,r0
    bf      9f
    mov.l   @(4,r15),r3
    C3_BAD  r3
    bf      10f
9:  mov.l   @(16,r8),r1             ! back to the head
    mov.l   @r1,r0
    mov.l   r0,@r9
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r9)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r9)
    mov.l   @(24,r8),r0
    mov.w   r0,@(12,r9)
10: bsr     lc_sec_cam
    nop
    add     #28,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! Room_GetSector(the camera's pos, &its room).
lc_sec_cam:
    sts.l   pr,@-r15
    mov     r9,r4
    mov     r9,r5
    add     #12,r5
    mov.l   @(40,r8),r1
    jsr     @r1
    nop
    lds.l   @r15+,pr
    rts
    nop

! pos = the camera's, room = its; hc(&pos, &room, out, plain) on the frame
! (4 lower here); returns the swamp flag.
lc_hc:
    sts.l   pr,@-r15
    mov.l   @r9,r0
    mov.l   r0,@(4,r15)
    mov.l   @(4,r9),r0
    mov.l   r0,@(8,r15)
    mov.l   @(8,r9),r0
    mov.l   r0,@(12,r15)
    mov.w   @(12,r9),r0
    mov.w   r0,@(16,r15)
    mov     r15,r4
    add     #4,r4
    mov     r15,r5
    add     #16,r5
    mov     r15,r6
    add     #20,r6
    mov     #0,r7
    mov.l   @(36,r8),r1
    jsr     @r1
    nop
    lds.l   @r15+,pr
    rts
    nop

    .align 2
.Llc_noh:
    .long   -3251200
.Llc_255:
    .short  255

! int32_t dc_cam_head(const uint32_t *b);   camera/common.c Camera_TurnHead
! The head turned toward g_Camera.item (M_Update of both cameras): the angle
! and tilt to it halved, and when inside the limits the head stepped toward
! them by at most 4 degrees, the torso given the head's turn. 1 when inside.
! b: 0 &item->pos  4 &camera item->pos  8 item->rot.y  12 target_y
! 16 the camera item's bounds (BOUNDS_16)  20 &head_rot  24 &torso_rot
! 28 Math_Sqrt  32 Math_Atan
! r8 b  r9 dx then the angle  r10 dz then the tilt  r11 the distance
    .text
    .align 2
    .global _dc_cam_head
_dc_cam_head:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r1
    mov.l   @(4,r8),r2
    mov.l   @r2,r9
    mov.l   @r1,r3
    sub     r3,r9                   ! dx
    mov.l   @(8,r2),r10
    mov.l   @(8,r1),r3
    sub     r3,r10                  ! dz
    mul.l   r9,r9
    sts     macl,r4
    mul.l   r10,r10
    sts     macl,r0
    add     r0,r4
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    mov     r0,r11                  ! the distance
    mov     r10,r4
    mov     r9,r5
    mov.l   @(32,r8),r0
    jsr     @r0                     ! Math_Atan(dz, dx)
    nop
    mov.l   @(8,r8),r1
    sub     r1,r0
    exts.w  r0,r0
    shar    r0
    mov     r0,r9                   ! the angle, halved
    mov.l   @(16,r8),r1
    mov.w   @(2,r1),r0              ! min.y
    mov     r0,r2
    mov.w   @(8,r1),r0              ! max.y
    add     r0,r2
    mov     r2,r3                   ! / 2, toward zero
    shll    r3
    movt    r3
    add     r3,r2
    shar    r2
    mov.l   @(12,r8),r5
    sub     r2,r5
    mov.l   @(4,r8),r1
    mov.l   @(4,r1),r1
    sub     r1,r5
    mov     r11,r4
    mov.l   @(32,r8),r0
    jsr     @r0                     ! Math_Atan(distance, y)
    nop
    exts.w  r0,r0
    shar    r0
    mov     r0,r10                  ! the tilt, halved
    mov.w   .Lhd_rot,r1
    cmp/gt  r9,r1
    bf      hd_no
    neg     r1,r1
    cmp/gt  r1,r9
    bf      hd_no
    mov.w   .Lhd_tilt,r1
    cmp/gt  r10,r1
    bf      hd_no
    neg     r1,r1
    cmp/gt  r1,r10
    bf      hd_no
    mov.l   @(20,r8),r2             ! the head
    mov.w   .Lhd_turn,r3
    mov     r3,r4
    neg     r4,r4
    mov.w   @(2,r2),r0              ! y toward the angle
    mov     r9,r1
    sub     r0,r1
    exts.w  r1,r1
    cmp/gt  r3,r1
    bf      hd_ya
    bra     hd_ys
    add     r3,r0
hd_ya:
    cmp/gt  r1,r4
    bf      hd_yb
    bra     hd_ys
    sub     r3,r0
hd_yb:
    mov     r9,r0
hd_ys:
    mov.w   r0,@(2,r2)
    mov.w   @r2,r5                  ! x toward the tilt
    mov     r10,r1
    sub     r5,r1
    exts.w  r1,r1
    cmp/gt  r3,r1
    bf      hd_xa
    bra     hd_xs
    add     r3,r5
hd_xa:
    cmp/gt  r1,r4
    bf      hd_xb
    bra     hd_xs
    sub     r3,r5
hd_xb:
    mov     r10,r5
hd_xs:
    mov.w   r5,@r2
    mov.l   @(24,r8),r1             ! the torso as the head
    mov.w   r5,@r1
    mov.w   @(2,r2),r0
    mov.w   r0,@(2,r1)
    bra     hd_out
    mov     #1,r0
hd_no:
    mov     #0,r0
hd_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lhd_rot:
    .short  9100
.Lhd_tilt:
    .short  15470
.Lhd_turn:
    .short  728

! void dc_cam_clamp_result(const uint32_t *b);   box_camera.c M_ClampResult
! The interpolated camera kept in its box: where its sector has no box, the
! camera's own sector's box holds x and z; then y between the ceiling and the
! floor (less the shift), and the room taken again.
! b: 0 &interp.result.pos  4 the shift  8 &interp.room_num  12 &g_Camera.pos
! 16 sector(room, x, z)  20 box(sector), 0 for none  24 floor and ceiling
! (sector, pos, out)  28 the room (pos, &room)
! r8 b  r9 the sector  r10 the position.  Frame: 0 out / the point (12)
    .align 2
    .global _dc_cam_clamp_result
_dc_cam_clamp_result:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    add     #-16,r15
    mov     r4,r8
    mov.l   @r8,r10
    mov.l   @(8,r8),r1
    mov.w   @r1,r4
    mov.l   @r10,r5
    mov.l   @(8,r10),r6
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
    mov     r0,r9
    mov     r0,r4
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    tst     r0,r0
    bf      cr_fin
    mov.l   @(8,r8),r1
    mov.w   @r1,r4
    mov.l   @(12,r8),r1
    mov.l   @r1,r5
    mov.l   @(8,r1),r6
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
    mov     r0,r9
    mov     r0,r4
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    tst     r0,r0
    bt      cr_fin
    mov.l   @r10,r2                 ! x between top and bottom
    mov.l   @(8,r0),r3
    cmp/gt  r2,r3
    bt      cr_xs
    mov.l   @(12,r0),r3
    cmp/gt  r3,r2
    bf      cr_x
cr_xs:
    mov     r3,r2
cr_x:
    mov.l   r2,@r10
    mov.l   @(8,r10),r2             ! z between left and right
    mov.l   @r0,r3
    cmp/gt  r2,r3
    bt      cr_zs
    mov.l   @(4,r0),r3
    cmp/gt  r3,r2
    bf      cr_z
cr_zs:
    mov     r3,r2
cr_z:
    mov.l   r2,@(8,r10)
cr_fin:
    mov     r9,r4
    mov     r10,r5
    mov     r15,r6
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
    mov.l   .Lcr_nh,r3
    mov.l   @r15,r1                 ! the floor
    cmp/eq  r3,r1
    bt      cr_room
    mov.l   @(4,r15),r2             ! the ceiling
    cmp/eq  r3,r2
    bt      cr_room
    mov.l   @(4,r8),r3
    sub     r3,r1
    sub     r3,r2
    mov.l   @(4,r10),r0
    cmp/gt  r0,r2
    bt      cr_ys
    cmp/gt  r1,r0
    bf      cr_y
    mov     r1,r2
cr_ys:
    mov     r2,r0
cr_y:
    mov.l   r0,@(4,r10)
cr_room:
    mov.l   @r10,r0
    mov.l   r0,@r15
    mov.l   @(4,r10),r0
    mov.l   @(4,r8),r1
    add     r1,r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r10),r0
    mov.l   r0,@(8,r15)
    mov     r15,r4
    mov.l   @(8,r8),r5
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    add     #16,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lcr_nh:
    .long   -32512 * 100

! void dc_cam3_clamp_result(const uint32_t *b);   los_camera.c M_ClampResult
! The interpolated camera back at the camera's own place when its floor or
! ceiling is missing or the camera is outside them; the room taken again.
! b: 0 &interp.result.pos  4 &interp.room_num  8 &g_Camera.pos (GAME_VECTOR)
! 12 hc (pos, &room, out, tilts)  16 sec (pos, &room)
! Frame: 0 the point  12 out (3)  24 the room
    .align 2
    .global _dc_cam3_clamp_result
_dc_cam3_clamp_result:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    add     #-28,r15
    mov     r4,r8
    mov.l   @r8,r1
    mov.l   @r1,r0
    mov.l   r0,@r15
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r15)
    mov.l   @(4,r8),r1
    mov.w   @r1,r0
    mov.w   r0,@(24,r15)
    mov     r15,r4
    mov     r15,r5
    add     #24,r5
    mov     r15,r6
    add     #12,r6
    mov     #1,r7
    mov.l   @(12,r8),r0
    jsr     @r0
    nop
    mov.l   .Lc3r_nh,r3
    mov.l   @(12,r15),r1            ! the height
    cmp/eq  r3,r1
    bt      c3r_cam
    mov.l   @(16,r15),r2            ! the ceiling
    cmp/eq  r3,r2
    bt      c3r_cam
    mov.l   @(8,r8),r3
    mov.l   @(4,r3),r3              ! the camera's y
    cmp/gt  r1,r3
    bt      c3r_cam
    cmp/gt  r3,r2
    bf      c3r_sec
c3r_cam:
    mov.l   @(8,r8),r1
    mov.l   @r1,r0
    mov.l   r0,@r15
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r15)
    mov.w   @(12,r1),r0
    mov.w   r0,@(24,r15)
c3r_sec:
    mov     r15,r4
    mov     r15,r5
    add     #24,r5
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
    mov.l   @r8,r1
    mov.l   @r15,r0
    mov.l   r0,@r1
    mov.l   @(4,r15),r0
    mov.l   r0,@(4,r1)
    mov.l   @(8,r15),r0
    mov.l   r0,@(8,r1)
    mov.l   @(4,r8),r1
    mov.w   @(24,r15),r0
    mov.w   r0,@r1
    add     #28,r15
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8
    .align 2
.Lc3r_nh:
    .long   -32512 * 100

! void dc_cam_water(GAME_VECTOR *target, const int32_t *centre, int32_t wh);
! box_camera.c M_Combat under water: a camera put above the surface while
! its target is below it is brought down to the surface along the line.
    .align 2
    .global _dc_cam_water
_dc_cam_water:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov.l   @(4,r5),r1              ! the centre's y
    cmp/gt  r6,r1
    bf      cw_out
    mov.l   @(4,r4),r2
    cmp/gt  r2,r6
    bf      cw_out
    mov     r4,r8
    mov     r5,r9
    mov.l   r6,@(4,r8)              ! y at the surface
    mov     r6,r10
    sub     r1,r10                  ! the surface less the centre's y
    mov.l   @(8,r8),r4              ! z
    mov.l   @(8,r9),r11
    sub     r11,r4
    mul.l   r10,r4
    sts     macl,r4
    mov.l   @(4,r8),r5
    mov.l   @(4,r9),r0
    sub     r0,r5
    mov.l   .Lcw_div,r0
    jsr     @r0
    nop
    add     r11,r0
    mov.l   r0,@(8,r8)
    mov.l   @r8,r4                  ! x
    mov.l   @r9,r11
    sub     r11,r4
    mul.l   r10,r4
    sts     macl,r4
    mov.l   @(4,r8),r5
    mov.l   @(4,r9),r0
    sub     r0,r5
    mov.l   .Lcw_div,r0
    jsr     @r0
    nop
    add     r11,r0
    mov.l   r0,@r8
cw_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lcw_div:
    .long   sdiv32

! int32_t dc_cam3_state(const uint32_t *b);   los_camera.c M_UpdateLaraState
! Whether Lara or the camera changed since last time (then the record taken
! again, and 1). Looking, only the anim states, head and place count, and a
! forced look animation.
! b: 0 the record (M_STATE)  4 &lara_item->current_anim_state (the goal
! after it)  8 &lara_item->pos  12 &lara_item->rot  16 &lara->head_rot
! 20 &lara->torso_rot  24 g_Camera.type  28 the angle  32 the elevation
! 36 a forced look animation
! The record: 0 current  2 goal  4 pos  16 rot  22 head  28 torso
! 36 cam_type  40 angle  42 elevation
    .macro ST_CMP rec, src, n
    mov.l   @r8,r5
    add     #\rec,r5
    mov.l   @(\src,r8),r6
    mov     #\n,r3
    bsr     st_cmp
    nop
    bf      st_upd
    .endm
    .macro ST_CPY rec, src, n
    mov.l   @r8,r6
    add     #\rec,r6
    mov.l   @(\src,r8),r5
    mov     #\n,r3
    bsr     st_cpy
    nop
    .endm
    .align 2
    .global _dc_cam3_state
_dc_cam3_state:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    ST_CMP  0, 4, 2
    ST_CMP  22, 16, 3
    ST_CMP  4, 8, 6
    mov.l   @r8,r1
    mov.l   @(36,r1),r0
    mov.l   @(24,r8),r2
    cmp/eq  r0,r2
    bf      st_upd
    mov     r2,r0
    cmp/eq  #2,r0                   ! CAM_LOOK
    bt      st_look
    ST_CMP  16, 12, 3
    ST_CMP  28, 20, 3
    mov.l   @r8,r1
    add     #40,r1
    mov.w   @r1,r0
    mov.l   @(28,r8),r2
    exts.w  r2,r2
    cmp/eq  r0,r2
    bf      st_upd
    mov.w   @(2,r1),r0
    mov.l   @(32,r8),r2
    exts.w  r2,r2
    cmp/eq  r0,r2
    bf      st_upd
    bra     st_out
    mov     #0,r0
st_look:
    mov.l   @(36,r8),r0
    tst     r0,r0
    bf      st_upd
    bra     st_out
    mov     #0,r0
st_upd:
    ST_CPY  0, 4, 2
    ST_CPY  22, 16, 3
    ST_CPY  4, 8, 6
    mov.l   @(24,r8),r0
    cmp/eq  #2,r0
    bt      st_one
    ST_CPY  16, 12, 3
    ST_CPY  28, 20, 3
    mov.l   @r8,r1
    add     #40,r1
    mov.l   @(28,r8),r0
    mov.w   r0,@r1
    mov.l   @(32,r8),r0
    mov.w   r0,@(2,r1)
st_one:
    mov     #1,r0
st_out:
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8
! r5 vs r6, r3 halfwords: T when the same. Clobbers r0, r2, r3, r5, r6.
st_cmp:
    mov.w   @r5+,r0
    mov.w   @r6+,r2
    cmp/eq  r0,r2
    bf      1f
    dt      r3
    bf      st_cmp
1:  rts
    nop
! r3 halfwords from r5 to r6. Clobbers r0, r3, r5, r6.
st_cpy:
    mov.w   @r5+,r0
    mov.w   r0,@r6
    dt      r3
    bf/s    st_cpy
    add     #2,r6
    rts
    nop

! void dc_lara_mesh(const uint32_t *b);   lara/draw.c M_DrawLaraMesh
! One of Lara's meshes: hidden ones skipped (Lara only), the blend pushed when
! interpolated, the mesh's centre (lowered for the torso, calves, feet and
! head) and the joint taken to the world for the water, the matrix stashed,
! the mesh drawn, the blend popped and the joints drawn.
! b: 0 item  4 mesh  8 clip  12 interpolated  16 is Lara  20 the item's room
! 24 &g_WMatrixPtr  28 Item_IsMeshVisible  32 Lara_Mesh_Get  36 Matrix_Push
! 40 Matrix_Interpolate  44 Matrix_Pop  48 MulVec32 in C (m, in, out)
! 52 observe (mesh, &pos)  56 push (mesh, &pos, radius)
! 60 Lara_Joints_StashMatrix  64 Output_DrawObjectMesh  68 Lara_Joints_Draw
! 72 Output_Water_PopLaraMesh
! r8 b  r9 the mesh  r10 the matrix.  Frame: 0 the centre (GAME_VECTOR)
! 16 the joint (GAME_VECTOR)  32 the centre in  44 0, 0, 0
    .text
    .align 2
    .global _dc_lara_mesh
_dc_lara_mesh:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    add     #-56,r15
    mov     r4,r8
    mov.l   @(16,r8),r0
    tst     r0,r0
    bt      lm_vis
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      lm_out
lm_vis:
    mov.l   @(4,r8),r4
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    mov     r0,r9
    mov.w   @(4,r9),r0              ! the centre, lowered by mesh
    mov.l   r0,@(32,r15)
    mov.w   @(6,r9),r0
    mov     r0,r1
    mov.l   @(4,r8),r2
    mova    .Llm_adj,r0
    mov.b   @(r0,r2),r3
    add     r3,r1
    mov.l   r1,@(36,r15)
    mov.w   @(8,r9),r0
    mov.l   r0,@(40,r15)
    mov     #0,r0
    mov.l   r0,@(44,r15)
    mov.l   r0,@(48,r15)
    mov.l   r0,@(52,r15)
    mov.l   @(12,r8),r0
    tst     r0,r0
    bt      lm_mat
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
lm_mat:
    mov.l   @(24,r8),r10
    mov.l   @r10,r10                ! the matrix the mesh is drawn with
    mov     r10,r4
    mov     r15,r5
    add     #32,r5
    mov     r15,r6
    bsr     lm_mul
    nop
    mov     r10,r4
    mov     r15,r5
    add     #44,r5
    mov     r15,r6
    add     #16,r6
    bsr     lm_mul
    nop
    mov.l   @(20,r8),r0
    mov.w   r0,@(12,r15)
    mov.w   r0,@(28,r15)
    mov.l   @(4,r8),r4              ! the water, from the joint
    mov     r15,r5
    add     #16,r5
    mov.l   @(52,r8),r0
    jsr     @r0
    nop
    mov.l   @(4,r8),r4
    mov     r15,r5
    mov.l   @(12,r9),r6             ! the radius
    mov.l   @(56,r8),r0
    jsr     @r0
    nop
    mov.l   @(16,r8),r0
    tst     r0,r0
    bt      lm_draw
    mov.l   @(4,r8),r4
    mov     #0,r5
    mov.l   @(60,r8),r0
    jsr     @r0
    nop
lm_draw:
    mov     r9,r4
    mov.l   @(8,r8),r5
    mov     #64,r0
    mov.l   @(r0,r8),r0
    jsr     @r0
    nop
    mov.l   @(12,r8),r0
    tst     r0,r0
    bt      lm_joints
    mov.l   @(44,r8),r0
    jsr     @r0
    nop
lm_joints:
    mov.l   @(16,r8),r0
    tst     r0,r0
    bt      lm_pop
    mov.l   @(4,r8),r4
    mov.l   @(8,r8),r5
    mov.l   @(12,r8),r6
    mov     #68,r0
    mov.l   @(r0,r8),r0
    jsr     @r0
    nop
lm_pop:
    mov     #72,r0
    mov.l   @(r0,r8),r0
    jsr     @r0
    nop
lm_out:
    add     #56,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
! r4 the matrix, r5 in, r6 out: dc_mulvec32, or the C where it declines.
lm_mul:
    sts.l   pr,@-r15
    mov.l   r4,@-r15
    mov.l   r5,@-r15
    mov.l   r6,@-r15
    mov.l   .Llm_mv,r0
    jsr     @r0
    nop
    tst     r0,r0
    bf      1f
    mov.l   @r15,r6
    mov.l   @(4,r15),r5
    mov.l   @(8,r15),r4
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
1:  add     #12,r15
    lds.l   @r15+,pr
    rts
    nop
    .align 2
.Llm_mv:
    .long   _dc_mulvec32
! The centre's y by mesh: -24 calves, feet and torso, -8 the head.
.Llm_adj:
    .byte   0, 0, -24, -24, 0, -24, -24, -24, 0, 0, 0, 0, 0, 0, -8, 0
    .align 2

! void dc_coll_info(const uint32_t *b);   collision/common.c
! Collide_GetCollisionInfo: the quadrant, the probes round the item, the
! middle and the five sides (their floor data read in C, in the C's order),
! the static objects, then which way the item is pushed back.
! b: 0 coll  4 &pos  8 room  12 obj_height  16 Math_GetDirection
! 20 mid (coll, sample, pos, &room, y)  24 Math_Sin  28 Math_Cos
! 32 fill (coll, side, pos, probe, height, &room)
! 36 block (side, pos, probe, height, room)
! 40 statics (coll, pos, static room, height, &room, y)
! 44 corners (coll, pos, y, y_top, room)  48 Room_FindGridShift
! 52 g_TRVersion
! COLL_INFO: 0 mid  12 front  24 left  36 right  48 left2  60 right2
! (floor, ceiling, type)  72 radius  76 bad_pos  80 bad_neg  84 bad_ceiling
! 88 shift  100 old_pos  118 facing  120 quadrant  124 coll_type
! r8 b  r9 coll  r10 pos  r11 the height  r12 y  r13 the first room
! r14 reset the room.  Frame: 0 the sample  12 room  14 room2
! 16 front x z  24 left  32 right  40 y_top  44 the radius
    .macro CI_TYPE n
    mov     #\n,r1
    mov     #124,r0
    mov.w   r1,@(r0,r9)
    .endm
    .macro CI_FILL side, probe, room
    mov     r15,r1
    add     #\room,r1
    mov     r15,r7
    add     #\probe,r7
    mov.l   r1,@-r15
    mov.l   r11,@-r15
    mov     r9,r4
    mov     r9,r5
    add     #\side,r5
    mov     r10,r6
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    add     #8,r15
    .endm
    .macro CI_BLOCK side, probe
    mov     r15,r6
    add     #\probe,r6
    mov.l   r13,@-r15
    mov     r9,r4
    add     #\side,r4
    mov     r10,r5
    mov     r11,r7
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    .endm
    .text
    .align 2
    .global _dc_coll_info
_dc_coll_info:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    add     #-48,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r11
    mov     #0,r1
    CI_TYPE 0
    mov     #88,r0
    mov.l   r1,@(r0,r9)
    mov     #92,r0
    mov.l   r1,@(r0,r9)
    mov     #96,r0
    mov.l   r1,@(r0,r9)
    mov     #118,r0
    mov.w   @(r0,r9),r4
    mov.l   @(16,r8),r0
    jsr     @r0                     ! the quadrant
    nop
    mov     r0,r1
    mov     #120,r0
    mov.l   r1,@(r0,r9)
    mov     #0,r14
    cmp/pz  r11
    bt      1f
    neg     r11,r11
    mov     #1,r14
1:  mov.l   @(4,r10),r12
    sub     r11,r12                 ! y
    mov     r12,r1
    mov     #80,r2                  ! M_HEADROOM 160
    add     r2,r2
    sub     r2,r1
    mov.l   r1,@(40,r15)            ! y_top
    mov.l   @r10,r0
    mov.l   r0,@r15
    mov.l   r1,@(4,r15)
    mov.l   @(8,r10),r0
    mov.l   r0,@(8,r15)
    mov.l   @(8,r8),r13
    exts.w  r13,r13
    mov     r13,r0
    mov.w   r0,@(12,r15)
    mov     r9,r4                   ! the middle
    mov     r15,r5
    mov     r10,r6
    mov     r15,r7
    add     #12,r7
    mov.l   r12,@-r15
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    mov     #0,r0                   ! the probes, by quadrant
    mov.l   r0,@(16,r15)
    mov.l   r0,@(20,r15)
    mov.l   r0,@(24,r15)
    mov.l   r0,@(28,r15)
    mov.l   r0,@(32,r15)
    mov.l   r0,@(36,r15)
    mov     #72,r0
    mov.l   @(r0,r9),r1
    mov.l   r1,@(44,r15)
    mov     #120,r0
    mov.l   @(r0,r9),r0
    cmp/eq  #0,r0
    bt      gci_n
    cmp/eq  #1,r0
    bt      gci_e
    cmp/eq  #2,r0
    bt      gci_s
    cmp/eq  #3,r0
    bt      gci_w
    bra     gci_pq
    nop
gci_n:
    bsr     gci_trig
    mov     #24,r0
    mov.l   r0,@(16,r15)
    mov.l   r1,@(20,r15)
    mov.l   r2,@(24,r15)
    mov.l   r1,@(28,r15)
    mov.l   r1,@(32,r15)
    bra     gci_pq
    mov.l   r1,@(36,r15)
gci_e:
    bsr     gci_trig
    mov     #28,r0
    mov.l   r1,@(16,r15)
    mov.l   r0,@(20,r15)
    mov.l   r1,@(24,r15)
    mov.l   r1,@(28,r15)
    mov.l   r1,@(32,r15)
    bra     gci_pq
    mov.l   r2,@(36,r15)
gci_s:
    bsr     gci_trig
    mov     #24,r0
    mov.l   r0,@(16,r15)
    mov.l   r2,@(20,r15)
    mov.l   r1,@(24,r15)
    mov.l   r2,@(28,r15)
    mov.l   r2,@(32,r15)
    bra     gci_pq
    mov.l   r2,@(36,r15)
gci_w:
    bsr     gci_trig
    mov     #28,r0
    mov.l   r2,@(16,r15)
    mov.l   r0,@(20,r15)
    mov.l   r2,@(24,r15)
    mov.l   r2,@(28,r15)
    mov.l   r2,@(32,r15)
    mov.l   r1,@(36,r15)
gci_pq:
    tst     r14,r14
    bt      2f
    mov     r13,r0
    mov.w   r0,@(12,r15)
2:  CI_FILL 12, 16, 12
    mov     r13,r0
    mov.w   r0,@(14,r15)
    CI_FILL 24, 24, 14
    mov     r13,r0
    mov.w   r0,@(14,r15)
    CI_FILL 36, 32, 14
    CI_FILL 48, 24, 12
    CI_FILL 60, 32, 12
    CI_BLOCK 12, 16
    CI_BLOCK 24, 24
    CI_BLOCK 36, 32
    CI_BLOCK 48, 24
    CI_BLOCK 60, 32
    mov     r13,r6                  ! the statics' room: TR3 the first
    mov.l   @(52,r8),r0
    mov     #3,r1
    cmp/ge  r1,r0
    bt      3f
    mov.w   @(12,r15),r0
    mov     r0,r6
3:  mov     r15,r1
    add     #12,r1
    mov.l   r12,@-r15
    mov.l   r1,@-r15
    mov     r9,r4
    mov     r10,r5
    mov     r11,r7
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    add     #8,r15
    mov.l   @r9,r1                  ! no floor in the middle
    mov.l   .Lci_nh,r2
    cmp/eq  r2,r1
    bt      gci_all_front
    mov.l   @(4,r9),r3
    mov     r1,r0
    sub     r3,r0
    cmp/pl  r0
    bf      gci_clamp
    cmp/pz  r3
    bf      4f
    mov     #92,r0
    mov.l   r3,@(r0,r9)
    CI_TYPE 8                       ! COLL_TOP
4:  mov.l   r13,@-r15               ! both front corners blocked (PS1)
    mov     r9,r4
    mov     r10,r5
    mov     r12,r6
    mov.l   @(44,r15),r7
    mov.l   @(44,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    extu.b  r0,r0
    tst     r0,r0
    bf      gci_xz_front
    mov     #76,r0
    mov.l   @(r0,r9),r4             ! bad_pos
    mov     #80,r0
    mov.l   @(r0,r9),r5             ! bad_neg
    mov     #84,r0
    mov.l   @(r0,r9),r6             ! bad_ceiling
    mov.l   @(12,r9),r1
    cmp/gt  r4,r1
    bt      gci_fhit
    cmp/gt  r1,r5
    bt      gci_fhit
    mov.l   @(16,r9),r2
    cmp/gt  r6,r2
    bt      gci_fhit
    cmp/ge  r6,r2
    bt      gci_top_front
    mov.l   @(24,r9),r1
    cmp/gt  r4,r1
    bt      gci_lhit
    cmp/gt  r1,r5
    bt      gci_lhit
    mov.l   @(36,r9),r1
    cmp/gt  r4,r1
    bt      gci_rhit
    cmp/gt  r1,r5
    bt      gci_rhit
    bra     gci_out
    nop
gci_all_front:
    bsr     gci_xz
    nop
    bsr     gci_y
    nop
    CI_TYPE 1
    bra     gci_out
    nop
gci_clamp:
    bsr     gci_xz
    nop
    bsr     gci_y
    nop
    CI_TYPE 32
    bra     gci_out
    nop
gci_top_front:
    bsr     gci_xz
    nop
    bsr     gci_y
    nop
    CI_TYPE 16
    bra     gci_out
    nop
gci_xz_front:
    bsr     gci_xz
    nop
    CI_TYPE 1
    bra     gci_out
    nop
gci_fhit:
    mov.l   @(20,r9),r0
    cmp/eq  #3,r0                   ! HT_DIAGONAL
    bt      gci_xz_front
    cmp/eq  #4,r0                   ! HT_SPLIT_TRI
    bt      gci_xz_front
    mov     #120,r0
    mov.l   @(r0,r9),r0
    cmp/eq  #0,r0
    bt      gci_fns
    cmp/eq  #2,r0
    bt      gci_fns
    cmp/eq  #1,r0
    bt      gci_few
    cmp/eq  #3,r0
    bt      gci_few
    bra     gci_ftype
    nop
gci_fns:
    mov     #100,r0
    mov.l   @(r0,r9),r1
    mov.l   @r10,r2
    sub     r2,r1
    mov     #88,r0
    mov.l   r1,@(r0,r9)
    mov.l   @(8,r10),r5
    mov.l   @(20,r15),r4
    add     r5,r4
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    mov     r0,r1
    mov     #96,r0
    bra     gci_ftype
    mov.l   r1,@(r0,r9)
gci_few:
    mov.l   @r10,r5
    mov.l   @(16,r15),r4
    add     r5,r4
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    mov     r0,r1
    mov     #88,r0
    mov.l   r1,@(r0,r9)
    mov     #108,r0
    mov.l   @(r0,r9),r1
    mov.l   @(8,r10),r2
    sub     r2,r1
    mov     #96,r0
    mov.l   r1,@(r0,r9)
gci_ftype:
    CI_TYPE 1
    bra     gci_out
    nop
gci_lhit:
    mov.l   @(32,r9),r0
    mov     #24,r3                  ! the left probe
    mov     #2,r14                  ! COLL_LEFT
    bra     gci_side
    nop
gci_rhit:
    mov.l   @(44,r9),r0
    mov     #32,r3                  ! the right probe
    mov     #4,r14                  ! COLL_RIGHT
gci_side:
    cmp/eq  #4,r0                   ! HT_SPLIT_TRI
    bf      5f
    bsr     gci_xz
    nop
    bra     gci_stype
    nop
5:  mov     #120,r0
    mov.l   @(r0,r9),r0
    cmp/eq  #0,r0
    bt      gci_sns
    cmp/eq  #2,r0
    bt      gci_sns
    cmp/eq  #1,r0
    bt      gci_sew
    cmp/eq  #3,r0
    bt      gci_sew
    bra     gci_stype
    nop
gci_sns:
    mov.l   @r10,r1                 ! x: the side's probe to the front's
    add     r15,r3
    mov.l   @r3,r4
    add     r1,r4
    mov.l   @(16,r15),r5
    add     r1,r5
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    mov     r0,r1
    mov     #88,r0
    bra     gci_stype
    mov.l   r1,@(r0,r9)
gci_sew:
    mov.l   @(8,r10),r1             ! z
    add     r15,r3
    mov.l   @(4,r3),r4
    add     r1,r4
    mov.l   @(20,r15),r5
    add     r1,r5
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    mov     r0,r1
    mov     #96,r0
    mov.l   r1,@(r0,r9)
gci_stype:
    mov     #124,r0
    mov.w   r14,@(r0,r9)
gci_out:
    add     #48,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
! r0 the offset in b of Math_Sin or Math_Cos: back with r0 = radius * it of
! the facing >> 14, r1 the radius, r2 less it. Its return through the stack.
gci_trig:
    sts.l   pr,@-r15
    mov.l   @(r0,r8),r1
    mov     #118,r0
    mov.w   @(r0,r9),r4
    jsr     @r1
    nop
    mov.l   @(48,r15),r1            ! the radius (44, past the saved pr)
    mul.l   r1,r0
    sts     macl,r0
    mov     #-14,r3
    shad    r3,r0
    mov     r1,r2
    neg     r2,r2
    lds.l   @r15+,pr
    rts
    nop
! shift x and z = old_pos less pos. Clobbers r0-r2.
gci_xz:
    mov     #100,r0
    mov.l   @(r0,r9),r1
    mov.l   @r10,r2
    sub     r2,r1
    mov     #88,r0
    mov.l   r1,@(r0,r9)
    mov     #108,r0
    mov.l   @(r0,r9),r1
    mov.l   @(8,r10),r2
    sub     r2,r1
    mov     #96,r0
    rts
    mov.l   r1,@(r0,r9)
! shift y = old_pos less pos. Clobbers r0-r2.
gci_y:
    mov     #104,r0
    mov.l   @(r0,r9),r1
    mov.l   @(4,r10),r2
    sub     r2,r1
    mov     #92,r0
    rts
    mov.l   r1,@(r0,r9)
    .align 2
.Lci_nh:
    .long   -32512 * 100
    .align 2

! void dc_sound_update(const uint32_t *b);   sound/common.c
! Sound_UpdateEffects' loop over the active sounds: a looped one closed when
! nothing kept its volume up this frame, else its handle synced and the
! volume cleared for the next; a finished one cleared; in TR1 one that follows
! a position updated, then closed or synced.
! b: 0 the sounds (40 bytes each: 4 sample, 8 handle, 12 volume, 36 pos_ptr)
! 4 how many  8 the mode's offset in SAMPLE_INFO  12 g_TRVersion
! 16 close (sound)  20 sync (sound)  24 clear (sound)
! 28 Audio_Sample_IsPlaying (handle)  32 update (sound)
! r8 b  r9 the sound  r10 left
    .text
    .align 2
    .global _dc_sound_update
_dc_sound_update:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    tst     r10,r10
    bt      su_out
su_loop:
    mov.l   @(4,r9),r1              ! the sample
    tst     r1,r1
    bt      su_next
    mov.l   @(8,r8),r0
    mov.l   @(r0,r1),r0             ! its mode
    cmp/eq  #3,r0                   ! SAMPLE_MODE_LOOPED
    bf      su_once
    mov.l   @(12,r9),r0
    cmp/pl  r0
    bf      su_close
    mov     r9,r4
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    mov     #0,r0
    bra     su_next
    mov.l   r0,@(12,r9)
su_once:
    mov.l   @(8,r9),r4
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      su_playing
    mov     r9,r4
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
    bra     su_next
    nop
su_playing:
    mov.l   @(12,r8),r0
    cmp/eq  #1,r0
    bf      su_next
    mov.l   @(36,r9),r0
    tst     r0,r0
    bt      su_next
    mov     r9,r4
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    mov.l   @(12,r9),r0
    cmp/pl  r0
    bf      su_close
    mov     r9,r4
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    bra     su_next
    nop
su_close:
    mov     r9,r4
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
su_next:
    dt      r10
    bf/s    su_loop
    add     #40,r9
su_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_call_each(void *const *list, int32_t count, int32_t offset);
! fx/common.c FX_Control and FX_Draw: each module's function at offset
! called, where it has one.
    .align 2
    .global _dc_call_each
_dc_call_each:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov     r5,r9
    mov     r6,r10
    cmp/pl  r9
    bf      ce_out
ce_loop:
    mov.l   @r8+,r1
    mov     r10,r0
    mov.l   @(r0,r1),r0
    tst     r0,r0
    bt      ce_next
    jsr     @r0
    nop
ce_next:
    dt      r9
    bf      ce_loop
ce_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_flip_effect(int32_t (*get)(void), void (*run)(int32_t, void *));
! items/actions/common.c ItemAction_RunActive: the room's flip effect run.
    .align 2
    .global _dc_flip_effect
_dc_flip_effect:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    jsr     @r4
    mov     r5,r8
    mov     r0,r4
    cmp/eq  #-1,r0
    bt      1f
    jsr     @r8
    mov     #0,r5
1:  lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! int32_t dc_outside_status(const uint32_t *b);   rooms/common.c
! Room_GetOutsideStatus: the outside room a point is in, from the grid of
! 4-block cells: each candidate room of the cell whose box (a block in from
! its walls) holds the point is the answer (its floor and ceiling read in C):
! 1 outside, -3 inside a room open to neither water nor wind, -2 nowhere.
! b: 0 the point (x, y, z)  4 &out_room or 0  8 &out_bbox_room or 0
! 12 the table  16 the cells' offsets  20 cells in x  24 in z
! 28 the first cell x  32 z  36 Room_Get  40 floor and ceiling
! (point, room, out)  44 ROOM's pos  48 its underwater flag  52 its wind flag
! (ROOM: pos, then 12 min_floor, 16 max_ceiling, 20 size z, 22 size x)
! r8 b  r9 the point  r10 the list or 0  r11 the single room
! r12 the room  r13 the candidate.  Frame: 0 floor, ceiling
    .text
    .align 2
    .global _dc_outside_status
_dc_outside_status:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-8,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov     #-1,r0
    mov.l   @(4,r8),r1
    tst     r1,r1
    bt      1f
    mov.w   r0,@r1
1:  mov.l   @(8,r8),r1
    tst     r1,r1
    bt      2f
    mov.w   r0,@r1
2:  mov.l   @(12,r8),r10
    tst     r10,r10
    bt      os_none
    mov.l   @(16,r8),r2
    tst     r2,r2
    bt      os_none
    mov     #-12,r3
    mov.l   @r9,r4                  ! cell x
    shad    r3,r4
    mov.l   @(28,r8),r1
    sub     r1,r4
    mov.l   @(8,r9),r5              ! cell z
    shad    r3,r5
    mov.l   @(32,r8),r1
    sub     r1,r5
    cmp/pz  r4
    bf      os_none
    mov.l   @(20,r8),r1
    cmp/ge  r1,r4
    bt      os_none
    cmp/pz  r5
    bf      os_none
    mov.l   @(24,r8),r1
    cmp/ge  r1,r5
    bt      os_none
    mul.l   r1,r4
    sts     macl,r0
    add     r5,r0
    add     r0,r0
    mov.w   @(r0,r2),r0
    extu.w  r0,r0                   ! the entry
    mov.l   .Los_empty,r1
    cmp/eq  r1,r0
    bt      os_none
    mov.l   .Los_flag,r1
    tst     r1,r0
    bt      3f
    mov.l   .Los_mask,r1            ! a single room
    and     r1,r0
    mov     r0,r11
    bra     os_loop
    mov     #0,r10
3:  add     r0,r0                   ! a list
    add     r0,r10
    mov     #-1,r11
os_loop:
    tst     r10,r10
    bt      4f
    mov.w   @r10+,r13
    mov     #-1,r0
    cmp/eq  r0,r13
    bt      os_none
    bra     5f
    nop
4:  mov     #-1,r0
    cmp/eq  r0,r11
    bt      os_none
    mov     r11,r13
    mov     #-1,r11
5:  mov     r13,r4
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    tst     r0,r0
    bt      os_loop
    mov     r0,r12
    mov.l   @(44,r8),r0
    add     r0,r12                  ! the room's pos and what follows
    mov.l   @(4,r9),r1              ! y between the ceiling and floor
    mov.l   @(16,r12),r2
    cmp/gt  r2,r1
    bf      os_loop
    mov.l   @(12,r12),r2
    cmp/ge  r2,r1
    bt      os_loop
    mov.w   .Los_wall,r3            ! z a block inside the walls
    mov.l   @(8,r9),r1
    mov.l   @(8,r12),r2
    add     r3,r2
    cmp/gt  r2,r1
    bf      os_loop
    mov     r12,r0
    add     #20,r0
    mov.w   @r0,r2                  ! size z
    shll8   r2
    shll2   r2
    mov.l   @(8,r12),r0
    add     r0,r2
    sub     r3,r2
    cmp/ge  r2,r1
    bt      os_loop
    mov.l   @r9,r1                  ! x
    mov.l   @r12,r2
    add     r3,r2
    cmp/gt  r2,r1
    bf      os_loop
    mov     r12,r0
    add     #22,r0
    mov.w   @r0,r2                  ! size x
    shll8   r2
    shll2   r2
    mov.l   @r12,r0
    add     r0,r2
    sub     r3,r2
    cmp/ge  r2,r1
    bt      os_loop
    mov.l   @(8,r8),r1              ! the first box that holds it
    tst     r1,r1
    bt      6f
    mov     r13,r0
    mov.w   r0,@r1
6:  mov     r9,r4
    mov     r13,r5
    mov     r15,r6
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    mov.l   @r15,r1                 ! the floor
    mov.l   .Los_nh,r2
    cmp/eq  r2,r1
    bt      os_none
    mov.l   @(4,r9),r3
    cmp/gt  r1,r3
    bt      os_none
    mov.l   @(4,r15),r1             ! the ceiling
    cmp/gt  r3,r1
    bt      os_none
    mov.l   @(44,r8),r0             ! back to the room's start
    sub     r0,r12
    mov.l   @(48,r8),r0
    mov.b   @(r0,r12),r1
    tst     r1,r1
    bf      7f
    mov.l   @(52,r8),r0
    mov.b   @(r0,r12),r1
    tst     r1,r1
    bf      7f
    bra     os_out
    mov     #-3,r0
7:  mov.l   @(4,r8),r1
    tst     r1,r1
    bt      8f
    mov     r13,r0
    mov.w   r0,@r1
8:  bra     os_out
    mov     #1,r0
os_none:
    mov     #-2,r0
os_out:
    add     #8,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Los_empty:
    .long   0xFFFF
.Los_flag:
    .long   0x8000
.Los_mask:
    .long   0x7FFF
.Los_nh:
    .long   -32512 * 100
.Los_wall:
    .short  1024
    .align 2

! void dc_item_loop(const uint32_t *b);   items/manager.c Item_Control
! Each simulated item's control: its object's function looked up and run
! (none for a destroyed item), a creature past 16 blocks from Lara with no AI
! bits worked every other tick, and a frame due drawn between two items.
! b: 0 the first item  4 the items  8 sizeof(ITEM)  12 next_simulated
! 16 is_destroyed  20 object_id  24 ai_bits  28 pos  32 Object_Get
! 36 OBJECT's control_func  40 its intelligent  44 far ones halved
! 48 the tick  52 &Lara's pos or 0  56 DC_World_Tag  60 DC_World_Yield
! r8 b  r9 the item number  r10 the item  r11 the next  r12 the object
    .text
    .align 2
    .global _dc_item_loop
_dc_item_loop:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    exts.w  r9,r9
il_loop:
    mov     #-1,r0
    cmp/eq  r0,r9
    bt      il_out
    mov.l   @(8,r8),r1
    mul.l   r9,r1
    sts     macl,r10
    mov.l   @(4,r8),r1
    add     r1,r10                  ! the item
    mov.l   @(12,r8),r0
    mov.w   @(r0,r10),r11           ! next
    mov.l   @(20,r8),r0
    mov.l   @(r0,r10),r4            ! its object
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    mov     r0,r12
    mov.l   @(16,r8),r0
    mov.b   @(r0,r10),r1
    tst     r1,r1
    bf      il_yield
    mov.l   @(36,r8),r0
    mov.l   @(r0,r12),r1
    tst     r1,r1
    bt      il_yield
    mov.l   @(20,r8),r0
    mov.l   @(r0,r10),r4
    mov.l   @(56,r8),r0
    jsr     @r0                     ! DC_World_Tag
    nop
    mov.l   @(40,r8),r0
    mov.b   @(r0,r12),r1
    tst     r1,r1
    bt      il_run
    mov.l   @(24,r8),r0
    mov.b   @(r0,r10),r1
    tst     r1,r1
    bf      il_run
    mov.l   @(44,r8),r0
    tst     r0,r0
    bt      il_run
    mov.l   @(48,r8),r0
    add     r9,r0
    tst     #1,r0
    bt      il_run
    mov.l   @(52,r8),r2             ! Lara
    tst     r2,r2
    bt      il_run
    mov.l   @(28,r8),r0
    add     r10,r0                  ! the item's pos
    mov.w   .Lil_far,r3
    mov.l   @r0,r1
    mov.l   @r2,r4
    sub     r4,r1
    cmp/pz  r1
    bt      1f
    neg     r1,r1
1:  cmp/gt  r3,r1
    bt      il_skip
    mov.l   @(8,r0),r1
    mov.l   @(8,r2),r4
    sub     r4,r1
    cmp/pz  r1
    bt      2f
    neg     r1,r1
2:  cmp/gt  r3,r1
    bt      il_skip
il_run:
    mov.l   @(36,r8),r0
    mov.l   @(r0,r12),r0
    jsr     @r0
    mov     r9,r4
il_yield:
    mov.l   @(60,r8),r0
    jsr     @r0
    nop
il_skip:
    bra     il_loop
    mov     r11,r9
il_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lil_far:
    .short  16384
    .align 2

! void dc_spawn_rain(void *drop);  void dc_spawn_snow(void *flake);
! fx/weather.c M_SpawnRainDrop, M_SpawnSnowflake and M_SpawnParticle: a
! particle put at random round Lara's hips (or round a fixed camera), a block
! above, kept only where the outside reaches; then its speed and life.
! _g_DC_SpawnCtx: 0 Lara's pos or 0  4 g_Camera.type  8 &g_Camera.pos
! 12 &g_Camera.target  16 Lara_GetMeshPos (mesh, out)  20 Random_GetDraw
! 24 Math_Sin  28 Math_Cos  32 outside (point): 1 outside
! M_RAINDROP: 0 pos  12 prev_pos  24 prev_yv  28 vel  40 life
! M_SNOWFLAKE: 0 pos  12 prev_pos  24 stopped  28 prev_yv  32 prev_life
! 36 vel  48 life
! r8 the particle  r9 the context
    .text
    .align 2
    .global _dc_spawn_rain
    .global _dc_spawn_snow
_dc_spawn_rain:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   .Lws_ctx,r9
    bsr     ws_particle
    nop
    tst     r0,r0
    bt      ws_out
    bsr     ws_rnd
    nop
    and     #7,r0
    add     #16,r0
    extu.b  r0,r10                  ! vel.y
    mov.l   r10,@(32,r8)
    bsr     ws_rnd
    nop
    and     #7,r0
    add     #-4,r0
    exts.b  r0,r0
    mov.l   r0,@(28,r8)             ! vel.x
    bsr     ws_rnd
    nop
    and     #7,r0
    add     #-4,r0
    exts.b  r0,r0
    mov.l   r0,@(36,r8)             ! vel.z
    mov     r10,r2
    add     r2,r2
    mov     #88,r0
    sub     r2,r0
    mov     r8,r1
    add     #40,r1
    mov.b   r0,@r1                  ! life
    bsr     ws_prev
    nop
    bra     ws_out
    mov.l   r10,@(24,r8)            ! prev_yv
_dc_spawn_snow:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   .Lws_ctx,r9
    bsr     ws_particle
    nop
    tst     r0,r0
    bt      ws_out
    mov     r8,r1
    add     #24,r1
    mov     #0,r0
    mov.b   r0,@r1                  ! stopped
    bsr     ws_rnd
    nop
    and     #7,r0
    add     #-4,r0
    exts.b  r0,r0
    mov.l   r0,@(36,r8)             ! vel.x
    bsr     ws_rnd                  ! ((draw % 24) + 8) * 8, a byte
    nop
    mov     r0,r10
    mov     r0,r4
    mov     #24,r5
    mov.l   .Lws_div,r0
    jsr     @r0
    nop
    mov     #24,r1
    mul.l   r1,r0
    sts     macl,r1
    sub     r1,r10
    add     #8,r10
    shll2   r10
    add     r10,r10
    extu.b  r10,r10                 ! vel.y
    mov.l   r10,@(40,r8)
    bsr     ws_rnd
    nop
    and     #7,r0
    add     #-4,r0
    exts.b  r0,r0
    mov.l   r0,@(44,r8)             ! vel.z
    mov     r10,r2
    add     r2,r2
    mov     #96,r0
    sub     r2,r0
    extu.b  r0,r0
    mov     r8,r1
    add     #48,r1
    mov.b   r0,@r1                  ! life
    mov.l   r0,@(32,r8)             ! prev_life
    bsr     ws_prev
    nop
    mov.l   r10,@(28,r8)            ! prev_yv
ws_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
! prev_pos = pos.
ws_prev:
    mov.l   @r8,r0
    mov.l   r0,@(12,r8)
    mov.l   @(4,r8),r0
    mov.l   r0,@(16,r8)
    mov.l   @(8,r8),r0
    rts
    mov.l   r0,@(20,r8)
! Random_GetDraw. Clobbers r0-r7.
ws_rnd:
    mov.l   @(20,r9),r0
    jmp     @r0
    nop
! M_SpawnParticle into r8's pos: 1 kept, 0 not (pos.x then 0, or untouched
! without Lara).
ws_particle:
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    add     #-16,r15
    mov.l   @r9,r10                 ! Lara's pos
    tst     r10,r10
    bt      wp_no
    mov.l   @(4,r9),r0              ! the base
    cmp/eq  #1,r0                   ! CAM_FIXED
    bt      wp_cam
    cmp/eq  #7,r0                   ! CAM_FLYBY_MODE
    bt      wp_cam
    mov     #0,r4                   ! LM_HIPS, from the joint's origin
    mov.l   r4,@r15
    mov.l   r4,@(4,r15)
    mov.l   r4,@(8,r15)
    mov     r15,r5
    mov.l   @(16,r9),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      1f
    mov.l   @r10,r0
    mov.l   r0,@r15
    mov.l   @(4,r10),r0
    mov.l   r0,@(4,r15)
    mov.l   @(8,r10),r0
    mov.l   r0,@(8,r15)
1:  mov.l   @(4,r15),r0
    mov.w   .Lws_block,r1
    sub     r1,r0
    bra     wp_spot
    mov.l   r0,@(4,r15)
wp_cam:
    mov.l   @(8,r9),r1
    mov.l   @r1,r0
    mov.l   r0,@r15
    mov.l   @(4,r1),r2
    mov.l   r2,@(4,r15)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r15)
    mov.l   @(12,r9),r3
    mov.l   @(4,r3),r3
    cmp/gt  r3,r2                   ! the target above the camera
    bf      wp_spot
    mov.w   .Lws_block,r1
    sub     r1,r2
    mov.l   r2,@(4,r15)
wp_spot:
    bsr     ws_rnd
    nop
    mov.w   .Lws_dist,r1
    and     r1,r0
    mov     r0,r10                  ! dist
    bsr     ws_rnd
    nop
    mov.w   .Lws_angle,r1
    and     r1,r0
    shll2   r0
    add     r0,r0
    exts.w  r0,r11                  ! the yaw
    mov     r11,r4
    mov.l   @(24,r9),r0
    jsr     @r0
    nop
    mul.l   r10,r0
    mov     #-14,r1
    sts     macl,r0
    shad    r1,r0
    mov.l   @r15,r1
    add     r1,r0
    mov.l   r0,@r8                  ! x
    mov     r11,r4
    mov.l   @(28,r9),r0
    jsr     @r0
    nop
    mul.l   r10,r0
    mov     #-14,r1
    sts     macl,r0
    shad    r1,r0
    mov.l   @(8,r15),r1
    add     r1,r0
    mov.l   r0,@(8,r8)              ! z
    bsr     ws_rnd
    nop
    mov.w   .Lws_ymask,r1
    and     r1,r0
    mov.l   @(4,r15),r1
    sub     r0,r1
    mov.l   r1,@(4,r8)              ! y
    mov     r8,r4
    mov.l   @(32,r9),r0
    jsr     @r0
    nop
    cmp/eq  #1,r0
    bt      wp_yes
    mov     #0,r0
    mov.l   r0,@r8
wp_no:
    bra     wp_out
    mov     #0,r0
wp_yes:
    mov     #1,r0
wp_out:
    add     #16,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    rts
    mov.l   @r15+,r10
    .align 2
.Lws_ctx:
    .long   _g_DC_SpawnCtx
.Lws_div:
    .long   sdiv32
.Lws_block:
    .short  1024
.Lws_dist:
    .short  0xFFF
.Lws_angle:
    .short  0x1FFE
.Lws_ymask:
    .short  0x7FF
    .align 2

! int32_t dc_lara_animate(ITEM *item, const ANIM *anim, const uint32_t *c);
! lara/common.c Lara_Animate when the animation has no change to look for,
! no commands and does not end this frame (else 0, nothing touched, and the
! C does it): the next frame, the speeds (walking: from the animation, half
! in a swamp's wading; falling in a swamp: slowed; else gravity), the rope,
! and the step along her move angle.
! c: 0 frame_num  4 prev_frame_num  8 speed  12 fall_speed  16 gravity
! 20 pos (ITEM offsets)  24 a swamp  28 wading  32 on a rope
! 36 Rope_AlignLara  40 &interact_target.is_moving  44 &move_angle
! 48 Math_Sin  52 Math_Cos
! ANIM: 12 velocity  16 acceleration  28 frame_base  30 frame_end
! 36 num_changes  40 num_commands
! r8 item  r9 anim  r10 c  r11 rel_frame  r12 the speed's address
! r13 the fall speed's
    .macro LAN_ADDR off, reg
    mov.l   @(\off,r10),\reg
    add     r8,\reg
    .endm
    .text
    .align 2
    .global _dc_lara_animate
_dc_lara_animate:
    mov     r5,r1
    add     #36,r1
    mov.w   @r1,r0                  ! num_changes
    tst     r0,r0
    bf      lan_c
    mov.w   @(4,r1),r0              ! num_commands
    tst     r0,r0
    bf      lan_c
    mov.l   @r6,r0
    mov.w   @(r0,r4),r1
    add     #1,r1
    mov.w   @(30,r5),r0
    cmp/gt  r0,r1
    bf      lan_go
lan_c:
    rts
    mov     #0,r0
lan_go:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov     r5,r9
    mov     r6,r10
    LAN_ADDR 0,r2                    ! the frame
    mov.w   @r2,r3
    LAN_ADDR 4,r0
    mov.w   r3,@r0                  ! prev_frame_num
    mov.w   r1,@r2
    mov.w   @(28,r9),r0
    sub     r0,r1
    mov     r1,r11                  ! rel_frame
    LAN_ADDR 8,r12
    LAN_ADDR 12,r13
    LAN_ADDR 16,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      lan_falling
    mov.l   @(12,r9),r2             ! walking: the animation's speed
    mov.l   @(16,r9),r3
    mul.l   r11,r3
    sts     macl,r3                 ! acceleration * rel_frame
    mov.l   @(24,r10),r0
    tst     r0,r0
    bt      1f
    mov.l   @(28,r10),r0
    tst     r0,r0
    bt      1f
    mov     r2,r0                   ! wading in a swamp: halves
    shll    r0
    movt    r0
    add     r0,r2
    shar    r2
    mov     r3,r0                   ! + it / 4, toward zero
    cmp/pz  r0
    bt      2f
    add     #3,r0
2:  shar    r0
    shar    r0
    mov     r0,r3
1:  add     r3,r2
    mov     #-16,r0
    shad    r0,r2
    bra     lan_rope
    mov.w   r2,@r12
lan_falling:
    mov.l   @(24,r10),r0
    tst     r0,r0
    bt      lan_gravity
    mov.w   @r12,r1                 ! a swamp: slowed
    mov     r1,r2
    shar    r2
    shar    r2
    shar    r2
    sub     r2,r1
    exts.w  r1,r1
    mov     r1,r2
    cmp/pz  r2
    bt      3f
    neg     r2,r2
3:  mov     #8,r0
    cmp/ge  r0,r2
    bt      4f
    mov     #0,r1
    LAN_ADDR 16,r2
    mov     #0,r0
    mov.b   r0,@r2                  ! no gravity
4:  mov.w   r1,@r12
    mov.w   @r13,r1                 ! the fall
    mov     #127,r0
    add     #1,r0                   ! 128
    cmp/gt  r0,r1
    bf      5f
    shar    r1
5:  mov     r1,r2                   ! less a quarter, toward zero
    cmp/pz  r2
    bt      6f
    add     #3,r2
6:  shar    r2
    shar    r2
    sub     r2,r1
    exts.w  r1,r1
    mov     #4,r0
    cmp/ge  r0,r1
    bt      7f
    mov     #4,r1
7:  bra     lan_rope
    mov.w   r1,@r13
lan_gravity:
    mov.l   @(16,r9),r3             ! acceleration
    mov     r11,r1
    add     #-1,r1
    mul.l   r1,r3
    sts     macl,r2
    mov.l   @(12,r9),r0
    add     r0,r2                   ! velocity + acceleration * (rel - 1)
    mov     r2,r0
    mov     #-16,r1
    shad    r1,r0
    exts.w  r0,r0
    mov.w   @r12,r4
    sub     r0,r4
    add     r3,r2
    mov     r2,r0
    shad    r1,r0
    exts.w  r0,r0
    add     r0,r4
    mov.w   r4,@r12
    mov.w   @r13,r1                 ! the fall: gravity, slower past 128
    mov     #127,r0
    add     #1,r0
    cmp/ge  r0,r1
    mov     #1,r2
    bt      8f
    mov     #6,r2
8:  add     r2,r1
    exts.w  r1,r1
    mov.w   r1,@r13
    LAN_ADDR 20,r2
    mov.l   @(4,r2),r0
    add     r1,r0
    mov.l   r0,@(4,r2)              ! pos.y
lan_rope:
    mov.l   @(32,r10),r0
    tst     r0,r0
    bt      lan_step
    mov.l   @(36,r10),r0
    jsr     @r0
    mov     r8,r4
lan_step:
    mov.l   @(40,r10),r0
    mov.b   @r0,r0
    tst     r0,r0
    bf      lan_out
    mov.l   @(44,r10),r0
    mov.w   @r0,r11                 ! the move angle
    mov     r11,r4
    mov.l   @(48,r10),r0
    jsr     @r0
    nop
    mov.w   @r12,r1
    mul.l   r1,r0
    mov     #-14,r1
    sts     macl,r0
    shad    r1,r0
    LAN_ADDR 20,r2
    mov.l   @r2,r1
    add     r0,r1
    mov.l   r1,@r2                  ! x
    mov     r11,r4
    mov.l   @(52,r10),r0
    jsr     @r0
    nop
    mov.w   @r12,r1
    mul.l   r1,r0
    mov     #-14,r1
    sts     macl,r0
    shad    r1,r0
    LAN_ADDR 20,r2
    mov.l   @(8,r2),r1
    add     r0,r1
    mov.l   r1,@(8,r2)              ! z
lan_out:
    mov     #1,r0
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_undo(int16_t *rot_x, int16_t *rot_z, int16_t *turn_rate,
!     int16_t *rot_y);   lara/control.c M_HandleAboveWater
! Her lean undone a degree a tick (x and z), her turn rate two, and the turn
! taken: each value stepped toward 0, or 0 when within the step.
    .text
    .align 2
    .global _dc_lara_undo
_dc_lara_undo:
    sts     pr,r3
    mov.w   .Llu_lean,r2
    bsr     lu_one
    mov     r4,r1
    bsr     lu_one
    mov     r5,r1
    mov.w   .Llu_turn,r2
    bsr     lu_one
    mov     r6,r1
    lds     r3,pr
    mov.w   @r6,r0                  ! rot.y += turn_rate
    mov.w   @r7,r1
    add     r0,r1
    rts
    mov.w   r1,@r7
! *r1 stepped toward 0 by r2. Clobbers r0.
lu_one:
    mov.w   @r1,r0
    neg     r2,r2
    cmp/gt  r0,r2                   ! below -rate
    neg     r2,r2
    bf      1f
    add     r2,r0
    rts
    mov.w   r0,@r1
1:  cmp/gt  r2,r0                   ! above rate
    bf      2f
    sub     r2,r0
    rts
    mov.w   r0,@r1
2:  mov     #0,r0
    rts
    mov.w   r0,@r1
    .align 2
.Llu_lean:
    .short  182
.Llu_turn:
    .short  364
    .align 2

! void dc_occ_walk(const uint32_t *c);   rooms/draw.c M_FindOccluded
! The walk from the camera's room, nearest first: each room taken off the
! queue is visited (hidden, or painted; its portals back when it shows),
! and each room past a portal not yet queued, drawn and facing the camera,
! queued one deeper (at most 255).
! c: 0 the queue (int16)  4 queued (stamps)  8 depth (bytes)  12 the stamp
! 16 the camera's room  20 visit(room) -> PORTALS or 0
! 24 enter(room, portal) -> 0/1
! r8 c  r9 head  r10 tail  r11 the queue  r12 the portal  r13 left
! r14 the room
    .text
    .align 2
    .global _dc_occ_walk
_dc_occ_walk:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r11
    mov.l   @(16,r8),r1             ! the camera's room first
    mov.w   r1,@r11
    mov     r1,r2
    shll2   r2
    mov.l   @(4,r8),r3
    add     r3,r2
    mov.l   @(12,r8),r3
    mov.l   r3,@r2
    mov.l   @(8,r8),r2
    add     r1,r2
    mov     #0,r3
    mov.b   r3,@r2
    mov     #0,r9
    mov     #1,r10
ow_room:
    cmp/ge  r10,r9
    bt      ow_out
    mov     r9,r0
    add     r0,r0
    mov.w   @(r0,r11),r14
    add     #1,r9
    mov     r14,r4
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    tst     r0,r0
    bt      ow_room
    mov.w   @r0+,r13                ! the count; the first portal
    extu.w  r13,r13
    mov     r0,r12
ow_portal:
    tst     r13,r13
    bt      ow_room
    mov.w   @r12,r1                 ! queued already
    mov     r1,r2
    shll2   r2
    mov.l   @(4,r8),r3
    add     r3,r2
    mov.l   @r2,r3
    mov.l   @(12,r8),r0
    cmp/eq  r0,r3
    bt      ow_next
    mov.w   .Low_max,r0             ! the queue full
    cmp/ge  r0,r10
    bt      ow_next
    mov     r14,r4
    mov     r12,r5
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
    tst     r0,r0
    bt      ow_next
    mov.w   @r12,r1
    mov     r1,r2
    shll2   r2
    mov.l   @(4,r8),r3
    add     r3,r2
    mov.l   @(12,r8),r0
    mov.l   r0,@r2
    mov.l   @(8,r8),r2              ! one deeper
    mov     r14,r0
    mov.b   @(r0,r2),r3
    extu.b  r3,r3
    add     #1,r3
    mov     r3,r0
    shlr8   r0
    tst     r0,r0
    bt      1f
    mov     #-1,r3
1:  mov     r1,r0
    mov.b   r3,@(r0,r2)
    mov     r10,r0
    add     r0,r0
    mov.w   r1,@(r0,r11)
    add     #1,r10
ow_next:
    add     #-1,r13
    bra     ow_portal
    add     #56,r12
ow_out:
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
.Low_max:
    .short  1024
    .align 2

! int32_t dc_sky_draw(const uint32_t *c);   output/sky.c Output_Sky_Draw
! The skybox (0 when not loaded): the water set up above, TR4's layers, the
! box placed at the eye and turned as its first frame, lit by the sky's
! shade, TR4's fog gradient, staged and flushed behind everything.
! c: 0 &skybox->loaded  4 the camera under water  8 SetupAboveWater
! 12 TR4  16 M_StageLayers  20 place(skybox)  24 the skybox
! 28 Output_GetSkyShade  32 Output_CalculateStaticLight  36 mesh_idx
! 40 Object_GetMesh  44 the fog gradient (TR4)  48 fog(mesh)
! 52 StageObjectMesh  56 DC_PVR_SetSkyMode  60 SceneCompositor_Flush
! 64 Matrix_Pop
! r8 c  r9 the mesh
    .text
    .align 2
    .global _dc_sky_draw
_dc_sky_draw:
    mov.l   @r4,r0
    mov.b   @r0,r0
    tst     r0,r0
    bf      sk_go
    rts
    mov     #0,r0
sk_go:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r4
    mov.l   @(8,r8),r0
    jsr     @r0
    nop
    mov.l   @(12,r8),r0
    tst     r0,r0
    bt      1f
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
1:  mov.l   @(24,r8),r4             ! placed at the eye, turned
    mov.l   @(20,r8),r0
    jsr     @r0
    nop
    mov.l   @(28,r8),r0             ! lit by the sky's shade
    jsr     @r0
    nop
    exts.w  r0,r4
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    mov.l   @(36,r8),r4             ! the mesh
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    mov     r0,r9
    mov.l   @(44,r8),r0
    tst     r0,r0
    bt      2f
    mov     r9,r4
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
2:  mov     r9,r4
    mov.l   @(52,r8),r0
    jsr     @r0
    nop
    mov     #1,r4                   ! behind everything
    mov.l   @(56,r8),r0
    jsr     @r0
    nop
    mov.l   @(60,r8),r0
    jsr     @r0
    nop
    mov     #0,r4
    mov.l   @(56,r8),r0
    jsr     @r0
    nop
    mov     #64,r0
    mov.l   @(r0,r8),r0
    jsr     @r0
    nop
    mov     #1,r0
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_aw_coll(const uint32_t *c);   lara/control.c M_HandleAboveWater
! Her collision set up above water: where and in what animation she was,
! her radius, and the flags (no slopes as walls or pits, no lava pit; hit
! and pushed by enemies).
! c: 0 coll  4 &item->pos  8 &current_anim_state  12 &anim_num
! 16 &frame_num  20 the flags' offset in coll  24 the radius
! COLL_INFO: 100 old_pos  112 old_anim_state  114 old_anim_num
! 116 old_frame_num  0 side_mid.. 72 radius
    .text
    .align 2
    .global _dc_aw_coll
_dc_aw_coll:
    mov.l   @r4,r5                  ! coll
    mov.l   @(4,r4),r1              ! old_pos
    mov     r5,r2
    add     #100,r2
    mov.l   @r1,r0
    mov.l   r0,@r2
    mov.l   @(4,r1),r0
    mov.l   r0,@(4,r2)
    mov.l   @(8,r1),r0
    mov.l   r0,@(8,r2)
    add     #12,r2                  ! 112: the animation
    mov.l   @(8,r4),r1
    mov.w   @r1,r0
    mov.w   r0,@r2
    mov.l   @(12,r4),r1
    mov.w   @r1,r0
    mov.w   r0,@(2,r2)
    mov.l   @(16,r4),r1
    mov.w   @r1,r0
    mov.w   r0,@(4,r2)
    mov.l   @(24,r4),r0             ! the radius
    mov     r5,r2
    add     #72,r2
    mov.l   r0,@r2
    mov.l   @(20,r4),r0             ! the flags
    add     r0,r5
    mov.w   @r5,r0
    mov     #-32,r1                 ! ~0x1f
    and     r1,r0
    or      #0x18,r0
    rts
    mov.w   r0,@r5

! void dc_aw_tail(const uint32_t *c);   lara/control.c M_HandleAboveWater
! After the vehicles: no crouch, the state's control, the lean and turn
! undone, the animation, the sector she stands in, the objects and her
! collision (not in an extra animation nor flying; her collision not on a
! vehicle), her room, her guns and the sector's triggers.
! c: 0 item  4 coll  8 &is_crouched  12 Lara_State_Update  16 where(n)
! 20 &rot.x  24 &rot.z  28 &turn_rate  32 &rot.y  36 undo
! 40 Lara_Animate  44 M_GetCurrentSector  48 &extra_anim  52 &water_status
! 56 M_ObjectCollision  60 Lara_Vehicle_IsMounted  64 Lara_Col_Update
! 68 Lara_UpdateRoomToHeight  72 Gun_Control  76 Room_TestSectorTrigger
! 80 the flying state  84 the height
! r8 c  r9 the sector
    .macro AW_CALL off
    mov     #\off,r0
    mov.l   @(r0,r8),r0
    jsr     @r0
    nop
    .endm
    .macro AW_WHERE n
    mov     #\n,r4
    AW_CALL 16
    .endm
    .text
    .align 2
    .global _dc_aw_tail
_dc_aw_tail:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(8,r8),r1
    mov     #0,r0
    mov.b   r0,@r1                  ! is_crouched
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    AW_CALL 12                      ! the state
    AW_WHERE 0
    mov.l   @(20,r8),r4             ! the lean and turn undone
    mov.l   @(24,r8),r5
    mov.l   @(28,r8),r6
    mov.l   @(32,r8),r7
    AW_CALL 36
    mov.l   @r8,r4
    AW_CALL 40                      ! the animation
    AW_WHERE 1
    AW_CALL 44
    mov     r0,r9                   ! the sector
    mov.l   @(48,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      aw_room
    mov.l   @(52,r8),r1
    mov.l   @r1,r1
    mov     #80,r0
    mov.l   @(r0,r8),r0
    cmp/eq  r0,r1
    bt      aw_room
    AW_WHERE 2
    mov.l   @(4,r8),r4
    AW_CALL 56                      ! the objects
    AW_CALL 60
    extu.b  r0,r0
    tst     r0,r0
    bf      aw_room
    mov.l   @(48,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      aw_room
    AW_WHERE 3
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    AW_CALL 64                      ! her collision
aw_room:
    AW_WHERE 4
    mov     #84,r0
    mov.l   @(r0,r8),r4
    AW_CALL 68
    AW_WHERE 5
    AW_CALL 72
    AW_WHERE 6
    mov.l   @r8,r4
    mov     r9,r5
    AW_CALL 76
    AW_WHERE 7
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_walk(const uint32_t *c);   lara/state/land.c M_Walk
! Walking: dead, she stops; being moved to something, nothing; else she
! looks (PS1 demos), turns (slowly) and goes on: wading, walking, running
! (the jump let again with the fix), or stops.
! c: 0 &item->hit_points  4 &goal_anim_state  8 &is_moving  12 the input
! (the game roles' word: 1 forward, 4 left, 8 right, 64 slow)
! 16 &turn_rate  20 &water_status  24 &fix_walk_run_jump
! 28 &m_JumpPermitted  32 look(void)  36 STOP  40 WADE  44 WALK  48 RUN
! 52 LWS_WADE  56 the turn rate  60 the slow turn
! r8 c
    .text
    .align 2
    .global _dc_lara_walk
_dc_lara_walk:
    mov.l   @r4,r1
    mov.w   @r1,r0
    cmp/pl  r0
    bt      wk_alive
    mov.l   @(36,r4),r0             ! dead: she stops
    mov.l   @(4,r4),r1
    rts
    mov.w   r0,@r1
wk_alive:
    mov.l   @(8,r4),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      wk_go
    rts
    nop
wk_go:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(32,r8),r0             ! looks
    jsr     @r0
    nop
    mov.l   @(12,r8),r1
    mov.l   @r1,r2                  ! the input
    mov.l   @(16,r8),r3
    mov.w   @r3,r1                  ! turn_rate
    mov.l   @(56,r8),r5
    mov.l   @(60,r8),r6
    mov     r2,r0
    tst     #4,r0
    bt      1f
    sub     r5,r1                   ! left
    neg     r6,r7
    cmp/gt  r1,r7
    bf      3f
    bra     3f
    mov     r7,r1
1:  tst     #8,r0
    bt      4f
    add     r5,r1                   ! right
    cmp/gt  r6,r1
    bf      3f
    mov     r6,r1
3:  mov.w   r1,@r3
4:  mov     r2,r0
    tst     #1,r0
    bt      wk_stop
    mov.l   @(20,r8),r1             ! forward
    mov.l   @r1,r1
    mov.l   @(52,r8),r3
    cmp/eq  r3,r1
    bf      5f
    bra     wk_set
    mov.l   @(40,r8),r0             ! wading
5:  tst     #64,r0
    bt      6f
    bra     wk_set
    mov.l   @(44,r8),r0             ! walking
6:  mov.l   @(24,r8),r1             ! running
    mov.b   @r1,r0
    tst     r0,r0
    bt      7f
    mov.l   @(28,r8),r1
    mov     #1,r0
    mov.b   r0,@r1
7:  bra     wk_set
    mov.l   @(48,r8),r0
wk_stop:
    mov.l   @(36,r8),r0
wk_set:
    mov.l   @(4,r8),r1
    mov.w   r0,@r1
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_lara_run(const uint32_t *c);   lara/state/land.c M_Run
! Running: dead, she dies; a roll; the sprint asked for (toggled or held)
! and let; a crouch from the run; else she looks (PS1 demos), turns and
! leans, the jump let or locked (TR2 jumping), and jumps, wades, walks,
! runs or stops.
! c: 0 item  8 &g_Input  12 &g_InputDB  16 &enable_toggle_sprint
! 20 &enable_sprint  24 &fix_wade_sprint  28 &enable_responsive_sprint
! 32 &enable_tr2_jumping  36 &jump_lock_mode  40 &enable_toggle_crouch
! 44 &enable_responsive_crawl  48 Lara_Col_WadeSplash  52 Item_SwitchToAnim
! 56 LA(ROLL_START)  60..96 LS(ROLL STOP SPRINT CROUCH_IDLE DEATH RESPONSIVE
! JUMP_FORWARD WADE WALK RUN)  100 look  104 Lara_State_IsResponsive
! 108 LA_RUN  112 Item_TestAnimEqual  116 LA(RUN_START)  120 LA(RUN)
! 124 Item_TestFrameEqual  128 m_JumpLockFrames  132 &m_JumpPermitted
! 136 Gun_IsRifleType  140 LWS_WADE  144 LARA_MAX_SPRINT
! 148 JUMP_LOCK_DISABLED  152 &sprinting  156 &sprint_timer
! 160 &water_status  164 &gun_status  168 &gun_type  172 &crouching
! 176 &turn_rate  180 &rot.z  184 &hit_points  188 &goal_anim_state
! 192 &current_anim_state  196 &gravity  200 LGS_ARMLESS
! The input's game roles: 1 forward 4 left 8 right 64 slow 128 crouch
! 256 jump 4096 roll 8192 sprint.
! r8 c  r13 c + 128  r10 the input  r11 sprint asked, then TR2 jumping
! r12 the lock mode
    .macro RN off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .elseif \off - 128 <= 60
    mov.l   @(\off-128,r13),\reg
    .else
    mov     #\off-128,r0
    mov.l   @(r0,r13),\reg
    .endif
    .endm
    .macro RN_CALL off
    RN      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_run
_dc_lara_run:
    mov.l   r8,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov     r4,r13
    add     #127,r13
    add     #1,r13
    RN      184,r1                  ! dead: she dies
    mov.w   @r1,r0
    cmp/pl  r0
    bt      rn_alive
    RN      76,r2
    bra     rn_goal
    nop
rn_alive:
    RN      8,r1
    mov.l   @r1,r10
    mov     r10,r0
    shlr8   r0
    tst     #0x10,r0
    bt      rn_noroll
    RN      0,r4                    ! a roll
    RN_CALL 48
    RN      60,r2
    RN      192,r1
    mov.w   r2,@r1
    RN      64,r2
    RN      188,r1
    mov.w   r2,@r1
    RN      0,r4
    RN      56,r5
    mov     #2,r6
    RN_CALL 52
    bra     rn_out
    nop
rn_noroll:
    RN      16,r1                   ! the sprint asked for
    mov.b   @r1,r0
    tst     r0,r0
    bt      rn_held
    RN      12,r1                   ! toggled
    mov.l   @r1,r0
    shlr8   r0
    tst     #0x20,r0
    RN      152,r1
    mov.b   @r1,r11
    bt      1f
    tst     r11,r11
    movt    r11
    mov.b   r11,@r1
1:  bra     rn_asked
    extu.b  r11,r11
rn_held:
    RN      152,r1
    mov     #0,r0
    mov.b   r0,@r1
    mov     r10,r0
    mov     #-13,r1
    shld    r1,r0
    and     #1,r0
    mov     r0,r11
rn_asked:
    RN      16,r1                   ! toggled: let go when it cannot
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    RN      156,r1
    mov.w   @r1,r0
    cmp/pl  r0
    bf      3f
    RN      160,r1
    mov.l   @r1,r1
    RN      140,r2
    cmp/eq  r2,r1
    bt      3f
    RN      20,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      2f
3:  RN      152,r1
    mov     #0,r0
    mov.b   r0,@r1
2:  tst     r11,r11                 ! the sprint, when let
    bt      rn_nosprint
    RN      20,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      rn_nosprint
    RN      192,r1
    mov.w   @r1,r3
    RN      96,r2
    cmp/eq  r2,r3
    bf      rn_nosprint
    RN      156,r1
    mov.w   @r1,r3
    cmp/pl  r3
    bf      rn_nosprint
    RN      24,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      4f
    RN      160,r1
    mov.l   @r1,r1
    RN      140,r2
    cmp/eq  r2,r1
    bt      rn_nosprint
4:  RN      28,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      5f
    RN      144,r2
    cmp/eq  r2,r3
    bf      rn_nosprint
5:  RN      68,r2
    bra     rn_goal
    nop
rn_nosprint:
    RN      164,r1                  ! a crouch: no rifle out, and asked for
    mov.l   @r1,r1
    RN      200,r2
    cmp/eq  r2,r1
    bt      6f
    RN      168,r1
    mov.l   @r1,r4
    RN_CALL 136
    extu.b  r0,r0
    tst     r0,r0
    bf      rn_nocrouch
6:  RN      40,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      7f
    RN      12,r1                   ! toggled
    mov.l   @r1,r0
    tst     #0x80,r0
    RN      172,r1
    bt      8f
    mov     #1,r0
    mov.b   r0,@r1
8:  mov.b   @r1,r0
    tst     r0,r0
    bt      rn_nocrouch
    bra     rn_crouch
    nop
7:  RN      172,r1                  ! held
    mov     #0,r0
    mov.b   r0,@r1
    mov     r10,r0
    tst     #0x80,r0
    bt      rn_nocrouch
rn_crouch:
    RN      44,r1
    mov.b   @r1,r0
    tst     r0,r0
    RN      64,r2
    bt      9f
    RN      72,r2
9:  bra     rn_goal
    nop
rn_nocrouch:
    RN_CALL 100                     ! looks: may take the forward input
    RN      8,r1
    mov.l   @r1,r10
    RN      176,r3                  ! turns and leans
    mov.w   @r3,r1
    RN      180,r5
    mov.w   @r5,r2
    mov     r10,r0
    tst     #4,r0
    bt      10f
    mov.w   .Lrn_turn,r6            ! left
    sub     r6,r1
    mov.w   .Lrn_fast,r6
    neg     r6,r6
    cmp/gt  r1,r6
    bf      11f
    mov     r6,r1
11: mov.w   r1,@r3
    mov.w   .Lrn_lean,r6
    sub     r6,r2
    mov.w   .Lrn_leanmax,r6
    neg     r6,r6
    cmp/gt  r2,r6
    bf      12f
    mov     r6,r2
12: bra     14f
    mov.w   r2,@r5
10: tst     #8,r0
    bt      14f
    mov.w   .Lrn_turn,r6            ! right
    add     r6,r1
    mov.w   .Lrn_fast,r6
    cmp/gt  r6,r1
    bf      13f
    mov     r6,r1
13: mov.w   r1,@r3
    mov.w   .Lrn_lean,r6
    add     r6,r2
    mov.w   .Lrn_leanmax,r6
    cmp/gt  r6,r2
    bf      15f
    mov     r6,r2
15: mov.w   r2,@r5
14: mov     #0,r11                  ! TR2 jumping
    RN      32,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      16f
    RN      108,r4
    RN_CALL 104
    extu.b  r0,r11
16: tst     r11,r11
    bt      rn_permit
    RN      36,r1
    mov.l   @r1,r12
    RN      0,r4
    RN      116,r5
    RN_CALL 112
    extu.b  r0,r0
    tst     r0,r0
    bt      17f
    RN      148,r1                  ! starting: locked unless disabled
    cmp/eq  r1,r12
    bra     rn_jp
    movt    r0
17: RN      0,r4
    RN      120,r5
    RN_CALL 112
    extu.b  r0,r0
    tst     r0,r0
    bt      rn_permit
    RN      128,r1                  ! the run: let at its unlock frame
    mov     r12,r0
    add     r0,r0
    mov.w   @(r0,r1),r5
    RN      0,r4
    RN_CALL 124
    extu.b  r0,r0
    tst     r0,r0
    bt      rn_jdone
rn_permit:
    mov     #1,r0
rn_jp:
    RN      132,r1
    mov.b   r0,@r1
rn_jdone:
    mov     r10,r0                  ! jumps
    shlr8   r0
    tst     #1,r0
    bt      rn_nojump
    RN      132,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      rn_nojump
    RN      196,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      rn_nojump
    tst     r11,r11
    RN      84,r2
    bt      rn_goal
    RN      80,r2
    bra     rn_goal
    nop
rn_nojump:
    mov     r10,r0
    tst     #1,r0
    bt      rn_stop
    RN      160,r1
    mov.l   @r1,r1
    RN      140,r2
    cmp/eq  r2,r1
    bf      18f
    RN      88,r2
    bra     rn_goal
    nop
18: mov     r10,r0
    tst     #64,r0
    bt      19f
    RN      92,r2
    bra     rn_goal
    nop
19: RN      96,r2
    bra     rn_goal
    nop
rn_stop:
    RN      64,r2
rn_goal:
    RN      188,r1
    mov.w   r2,@r1
rn_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    rts
    mov.l   @r15+,r8
    .align 2
.Lrn_turn:
    .short  409
.Lrn_fast:
    .short  1456
.Lrn_lean:
    .short  273
.Lrn_leanmax:
    .short  2002
    .align 2

! void dc_lara_stop(const uint32_t *c);   lara/state/land.c M_Stop
! Standing: no sprint; dead, she dies (from the flare throw, at once); being
! moved, nothing; a crouch, a quick turn or a roll; else she stands, looks,
! and steps, turns, jumps, walks, runs or backs off as the input and the
! floor let her, and poses when idle long enough.
! c: (offsets in the C, dc_lara_stop's table)
! r8 c  r13 c + 128  r14 c + 256  r9 the input  r10 the item
! r11 the room in a swamp  r12 rheight
    .macro ST off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .elseif \off - 128 <= 60
    mov.l   @(\off-128,r13),\reg
    .elseif \off < 256
    mov     #\off-128,r0
    mov.l   @(r0,r13),\reg
    .else
    mov.l   @(\off-256,r14),\reg
    .endif
    .endm
    .macro ST_CALL off
    ST      \off,r0
    jsr     @r0
    nop
    .endm
    .macro ST_GOAL off               ! goal_anim_state = c[off]
    ST      \off,r2
    ST      40,r1
    mov.w   r2,@r1
    .endm
    .macro ST_INPUT                  ! the input again
    ST      8,r1
    mov.l   @r1,r9
    .endm
    .text
    .align 2
    .global _dc_lara_stop
_dc_lara_stop:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    mov.l   r14,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov     r4,r13
    add     #127,r13
    add     #1,r13
    mov     r13,r14
    add     #127,r14
    add     #1,r14
    mov.l   @r8,r10
    ST      12,r1                   ! no sprint
    mov     #0,r0
    mov.b   r0,@r1
    ST      16,r1                   ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bt      lst_alive
    mov     r10,r4
    ST      24,r5
    ST_CALL 20
    extu.b  r0,r0
    tst     r0,r0
    bt      1f
    mov     r10,r4                  ! from the flare throw: at once
    ST      32,r5
    mov     #0,r6
    ST_CALL 28
    ST      44,r2
    ST      36,r1
    mov.w   r2,@r1
1:  ST_GOAL 44
    bra     lst_out
    nop
lst_alive:
    ST      48,r1                   ! being moved
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    bra     lst_out
    nop
2:  ST_CALL 52                      ! a crouch
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_noduck
    ST      56,r1
    mov.l   @r1,r1
    ST      60,r2
    cmp/eq  r2,r1
    bt      lst_noduck
    ST      36,r1
    mov.w   @r1,r1
    ST      64,r2
    cmp/eq  r2,r1
    bf      lst_noduck
    ST      68,r1
    mov.l   @r1,r1
    ST      72,r2
    cmp/eq  r2,r1
    bt      3f
    ST      76,r1
    mov.l   @r1,r4
    ST_CALL 80
    extu.b  r0,r0
    tst     r0,r0
    bf      lst_noduck
3:  ST_CALL 84
    extu.b  r0,r0
    tst     r0,r0
    bf      lst_noduck
    ST_GOAL 88
    bra     lst_out
    nop
lst_noduck:
    ST_CALL 92                      ! a quick turn
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_noquick
    mov     r10,r4
    ST      100,r5
    ST_CALL 96
    ST_GOAL 64
    ST      104,r2
    ST      68,r1
    mov.l   r2,@r1
    bra     lst_out
    nop
lst_noquick:
    ST_INPUT                        ! a roll
    mov     r9,r0
    shlr8   r0
    tst     #0x10,r0
    bt      lst_noroll
    ST      56,r1
    mov.l   @r1,r1
    ST      60,r2
    cmp/eq  r2,r1
    bt      lst_noroll
    mov     r9,r0                   ! jump, and the alternative turns
    shlr8   r0
    tst     #1,r0
    bt      lst_roll
    ST      108,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      lst_roll
    mov     r10,r4                  ! from the idle, responsive: neutral
    ST      112,r5
    ST_CALL 20
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_rolled
    ST      120,r4
    ST_CALL 116
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_rolled
    ST      124,r2
    ST      36,r1
    mov.w   r2,@r1
    mov     r10,r4
    ST      128,r5
    mov     #0,r6
    ST_CALL 28
    bra     lst_rolled
    nop
lst_roll:
    mov     r10,r4
    ST_CALL 132
    ST      136,r2
    ST      36,r1
    mov.w   r2,@r1
    mov     r10,r4
    ST      140,r5
    mov     #2,r6
    ST_CALL 28
lst_rolled:
    ST_GOAL 64
    bra     lst_out
    nop
lst_noroll:
    ST      144,r1                  ! she stands
    mov     #0,r0
    mov.b   r0,@r1
    ST_GOAL 64
    mov     r9,r0                   ! looks
    shlr8   r0
    tst     #0x08,r0
    bt      lst_nolook
    ST_CALL 148
    ST      152,r1
    mov.l   @r1,r1
    ST      156,r2
    cmp/eq  r2,r1
    bf      lst_nolook
    ST_CALL 160
    bra     lst_out
    nop
lst_nolook:
    ST_INPUT
    mov     #0,r12                  ! the floor ahead, or behind
    mov     r9,r0
    tst     #1,r0
    bt      4f
    mov     r10,r4
    ST      168,r1
    mov.w   @r1,r5
    mov     #104,r6
    ST_CALL 164
    bra     5f
    nop
4:  tst     #2,r0
    bt      5f
    mov     r10,r4
    ST      168,r1
    mov.w   @r1,r5
    mov     #-128,r0
    shll8   r0                      ! -32768
    add     r0,r5
    exts.w  r5,r5
    mov     #127,r6
    add     #13,r6                  ! 140
    ST_CALL 164
    mov     r0,r12
    bra     6f
    nop
5:
    ST      288,r12                 ! NO_HEIGHT, not read
6:  ST_INPUT
    mov     r10,r4                  ! a swamp
    ST_CALL 172
    extu.b  r0,r11
    mov     #1,r3                   ! sidestepping let
    tst     r11,r11
    bt      7f
    ST      176,r1
    mov.b   @r1,r3
7:  mov     r9,r0
    tst     #16,r0
    bt      8f
    tst     r3,r3
    bt      8f
    mov     r10,r4                  ! step left
    mov     #-64,r5
    shll8   r5                      ! -16384
    ST_CALL 180
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_steps
    ST_GOAL 184
    bra     lst_steps
    nop
8:  mov     r9,r0
    tst     #32,r0
    bt      9f
    tst     r3,r3
    bt      9f
    mov     r10,r4                  ! step right
    mov     #64,r5
    shll8   r5                      ! 16384
    ST_CALL 180
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_steps
    ST_GOAL 188
    bra     lst_steps
    nop
9:  mov     r9,r0
    tst     #4,r0
    bt      10f
    ST_GOAL 192
    bra     lst_steps
    nop
10: tst     #8,r0
    bt      lst_steps
    ST_GOAL 196
lst_steps:
    ST_INPUT
    ST      56,r1                   ! wading
    mov.l   @r1,r1
    ST      60,r2
    cmp/eq  r2,r1
    bf      lst_dry
    mov     r9,r0
    shlr8   r0
    tst     #1,r0
    bt      11f
    tst     r11,r11
    bf      11f
    ST_GOAL 200
11: mov     r9,r0
    tst     #1,r0
    bt      12f
    mov     r10,r4
    ST      208,r5
    ST_CALL 204
    bra     lst_pose
    nop
12: tst     #2,r0
    bt      lst_pose
    mov     r12,r1                  ! |rheight| < 383
    cmp/pz  r1
    bt      13f
    neg     r1,r1
13: ST      276,r2
    cmp/gt  r1,r2
    bf      lst_pose
    mov     r10,r4
    ST      208,r5
    ST_CALL 212
    bra     lst_pose
    nop
lst_dry:
    mov     r9,r0
    shlr8   r0
    tst     #1,r0
    bt      14f
    ST_GOAL 200                     ! jumps
    bra     lst_pose
    nop
14: mov     r9,r0
    tst     #1,r0
    bt      lst_back
    ST      216,r1                  ! forward: the wall glitch fixed
    mov.l   @r1,r1
    ST      220,r2
    cmp/eq  r2,r1
    bf      lst_go
    mov     r10,r4
    ST      168,r1
    mov.w   @r1,r5
    mov     #104,r6
    ST_CALL 164
    mov     r0,r11                  ! h (the swamp read no more)
    mov     r10,r4
    ST      168,r1
    mov.w   @r1,r5
    mov     #104,r6
    ST      280,r7
    ST_CALL 224
    mov     r0,r12                  ! c
    ST_CALL 228
    mov     r0,r3
    ST      232,r2
    cmp/eq  r2,r3
    bf      15f
    cmp/pz  r11
    bf      lst_bad
15: cmp/pl  r12
    bf      lst_go
    ST_INPUT
    mov     r9,r0
    shlr8   r0
    tst     #2,r0                   ! action
    bf      lst_go
lst_bad:
    ST_GOAL 284                     ! LS_STOP itself, as the C
    bra     lst_pose
    nop
lst_go:
    ST_INPUT
    mov     r10,r4
    ST      208,r5
    mov     r9,r0
    tst     #64,r0
    bt      16f
    ST_CALL 236                     ! walks
    bra     lst_pose
    nop
16: ST_CALL 240                     ! runs
    bra     lst_pose
    nop
lst_back:
    tst     #2,r0
    bt      lst_pose
    ST      244,r1                  ! the version
    mov     #3,r2
    mov     r9,r0
    tst     #64,r0
    bt      lst_fast
    cmp/ge  r2,r1                   ! slowly
    bf      17f
    ST      276,r2
    cmp/gt  r12,r2
    bf      lst_pose
    neg     r2,r2
    cmp/gt  r2,r12
    bf      lst_pose
    ST_CALL 228
    mov     r0,r3
    ST      232,r2
    cmp/eq  r2,r3
    bt      lst_pose
17: mov     r10,r4
    ST      208,r5
    ST_CALL 212
    bra     lst_pose
    nop
lst_fast:
    cmp/ge  r2,r1
    bf      18f
    ST      276,r2
    neg     r2,r2
    cmp/gt  r2,r12
    bf      lst_pose
18: ST_GOAL 248
lst_pose:
    ST      40,r1                   ! idle: a pose now and then
    mov.w   @r1,r1
    ST      64,r2
    cmp/eq  r2,r1
    bf      lst_noidle
    ST_CALL 252
    extu.b  r0,r0
    tst     r0,r0
    bt      lst_noidle
    ST      256,r1
    mov.l   @r1,r2
    add     #1,r2
    ST      260,r3
    cmp/gt  r3,r2
    bf      19f
    mov     r3,r2
19: cmp/eq  r3,r2
    bf      20f
    mov     #0,r2
    mov.l   r2,@r1
    ST_CALL 264
    mov     #64,r1
    shll8   r1                      ! 0x4000
    cmp/ge  r1,r0
    bt      21f
    ST_GOAL 268
    bra     lst_out
    nop
21: ST_GOAL 272
    bra     lst_out
    nop
20: bra     lst_out
    mov.l   r2,@r1
lst_noidle:
    ST      256,r1
    mov     #0,r0
    mov.l   r0,@r1
lst_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r14
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_stop(const uint32_t *c);   lara/col/land.c M_Stop
! Standing (and the states that collide as it): on the ground, the usual
! collision; a ceiling, a fall or a slide take her; a step down too deep
! (out of a swamp, with the fix) drops her; else she is shifted out of the
! walls and sinks in a swamp or stands on the floor.
! c: 0 item  4 coll  8 &gravity  12 &fall_speed  16 &move_angle  20 &rot.y
! 24 the flags' offset in coll  28 Lara_Col_GetInfo  32 Lara_Col_TestCeiling
! 36 Lara_Col_Fallen  40 Lara_Col_TestSlide  44 swamp(item)
! 48 &fix_step_glitch  52 LS(JUMP_FORWARD)  56 &current_anim_state
! 60 &goal_anim_state  64 Item_SwitchToAnim  68 LA(FALL_START)
! 72 Lara_Col_Shift  76 &pos.y  80 &item->floor  84 Lara_Col_AlignToFloor
! 88 STEPUP_HEIGHT  92 the swamp's sink rate
! COLL_INFO: 0 side_mid.floor  76 bad_pos  80 bad_neg  84 bad_ceiling
! r8 c  r9 item  r10 coll  r11 in a swamp
    .macro CS off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CS_CALL off
    CS      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CS_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CS_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_stop
_dc_lara_col_stop:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #0,r0                   ! on the ground
    mov.l   @(8,r8),r1
    mov.b   r0,@r1
    mov.l   @(12,r8),r1
    mov.w   r0,@r1
    mov.l   @(20,r8),r1             ! the usual collision
    mov.w   @r1,r0
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    CS      88,r1
    mov     r10,r2
    add     #76,r2
    mov.l   r1,@r2
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(24,r8),r0
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #3,r0                   ! slopes as walls and as pits
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    CS_CALL 28
    CS_TEST 32                      ! a ceiling, a fall, a slide
    bf      cs_out
    CS_TEST 36
    bf      cs_out
    CS_TEST 40
    bf      cs_out
    mov     r9,r4
    CS_CALL 44
    extu.b  r0,r11
    tst     r11,r11
    bf      cs_stay
    mov.l   @(48,r8),r1             ! a step down too deep: she drops
    mov.b   @r1,r0
    tst     r0,r0
    bt      cs_stay
    mov.l   @r10,r1
    mov     #100,r2
    cmp/gt  r2,r1
    bf      cs_stay
    mov.l   @(52,r8),r2
    mov.l   @(56,r8),r1
    mov.w   r2,@r1
    mov.l   @(60,r8),r1
    mov.w   r2,@r1
    mov     r9,r4
    CS      68,r5
    mov     #0,r6
    CS_CALL 64
    mov     #1,r0
    mov.l   @(8,r8),r1
    mov.b   r0,@r1
    mov     #0,r0
    mov.l   @(12,r8),r1
    bra     cs_out
    mov.w   r0,@r1
cs_stay:
    mov     r10,r4                  ! out of the walls
    CS_CALL 72
    tst     r11,r11
    bt      cs_floor
    mov.l   @r10,r1
    cmp/pz  r1
    bf      cs_floor
    CS      76,r1                   ! sinks, to the floor at most
    mov.l   @r1,r2
    CS      92,r3
    add     r3,r2
    CS      80,r3
    mov.l   @r3,r3
    cmp/gt  r3,r2
    bf      1f
    mov     r3,r2
1:  bra     cs_out
    mov.l   r2,@r1
cs_floor:
    mov     r9,r4
    mov     r10,r5
    CS_CALL 84
cs_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_run(const uint32_t *c);   lara/col/land.c M_Run
! Running into the world: on the ground (with the QWOP fix), her collision
! (slopes as walls, any step down); a ceiling or a vault take her; a wall
! ahead stops or deflects her, a wall smashed into in mid stride; a fall;
! a step up (flattened with the step fix, else the step animation); a
! slide; else she keeps to the floor, or comes down 50 at most.
! c: 0 item  4 coll  8 &fix_qwop_glitch  12 &gravity  16 &fall_speed
! 20 &move_angle  24 &rot.y  28 the flags' offset  32 NO_BAD_POS
! 36 STEPUP_HEIGHT  40 Lara_Col_GetInfo  44 Lara_Col_TestCeiling
! 48 Lara_Col_TestVault  52 deflect(item, coll)  56 &rot.z  60 wall(item)
! 64 LS(SPLAT)  68 &current_anim_state  72 Item_TestAnimEqual  76 LA(RUN)
! 80 Item_TestFrameRange  84 Item_SwitchToAnim  88 LA(WALL_SMASH_LEFT)
! 92 LA(WALL_SMASH_RIGHT)  96 collide_stop(item, coll)  100 Lara_Col_Fallen
! 104 &fix_step_glitch  108 qwop(item)  112 the step animations
! 116 LA(RUN_UP_STEP_LEFT)  120 LA(RUN_UP_STEP_RIGHT)  124 Lara_Col_TestSlide
! 128 Lara_Col_AlignToFloor  132 &pos.y
! r8 c  r9 item  r10 coll  r11 a run animation
    .macro CR off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CR_CALL off
    CR      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CR_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CR_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CR_ANIM off               ! Item_SwitchToAnim(item, c[off], 0)
    mov     r9,r4
    CR      \off,r5
    mov     #0,r6
    CR_CALL 84
    .endm
    .macro CR_RANGE lo, hi           ! frames lo..hi -> T when not
    mov     r9,r4
    mov     #\lo,r5
    mov     #\hi,r6
    CR_CALL 80
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_run
_dc_lara_col_run:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r1              ! the QWOP fix: on the ground
    mov.b   @r1,r0
    tst     r0,r0
    bt      1f
    mov     #0,r0
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
1:  mov.l   @(24,r8),r1             ! her collision
    mov.w   @r1,r0
    mov.l   @(20,r8),r1
    mov.w   r0,@r1
    mov.l   @(28,r8),r0
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #1,r0                   ! slopes as walls
    mov.w   r0,@r1
    mov     r10,r2
    add     #76,r2
    mov.l   @(32,r8),r1
    mov.l   r1,@r2
    mov.l   @(36,r8),r1
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    CR_CALL 40
    CR_TEST 44                      ! a ceiling, a vault
    bf      cr_out
    CR_TEST 48
    bf      cr_out
    CR_TEST 52                      ! a wall ahead
    bt      cr_nowall
    mov     #0,r0
    mov.l   @(56,r8),r1
    mov.w   r0,@r1
    mov     r9,r4
    CR_CALL 60
    extu.b  r0,r0
    tst     r0,r0
    bt      cr_stop
    CR      64,r2                   ! smashed into
    CR      68,r1
    mov.w   r2,@r1
    mov     r9,r4
    CR      76,r5
    CR_CALL 72
    extu.b  r0,r11
    tst     r11,r11
    bt      cr_stop
    CR_RANGE 0,9
    bt      2f
    CR_ANIM 88
    bra     cr_out
    nop
2:  CR_RANGE 10,21
    bt      cr_stop
    CR_ANIM 92
    bra     cr_out
    nop
cr_stop:
    mov     r9,r4
    mov     r10,r5
    CR_CALL 96
cr_nowall:
    CR_TEST 100                     ! a fall
    bf      cr_out
    mov.l   @r10,r1                 ! a step up
    mov.l   @(36,r8),r2
    neg     r2,r2
    cmp/ge  r2,r1
    bf      cr_nostep
    mov     #-128,r3
    cmp/ge  r3,r1
    bt      cr_nostep
    CR      104,r1                  ! flattened, with the fix
    mov.b   @r1,r0
    tst     r0,r0
    bt      3f
    mov     r9,r4
    CR_CALL 108
    extu.b  r0,r0
    tst     r0,r0
    bf      3f
    mov.l   @(12,r10),r1            ! side_front.floor
    mov.l   @(36,r8),r2
    neg     r2,r2
    cmp/ge  r2,r1
    bf      4f
    mov     #-128,r3
    cmp/ge  r3,r1
    bf      3f
4:  mov     #0,r0
    bra     cr_nostep
    mov.l   r0,@r10
3:  CR      112,r0                  ! the step animation
    tst     r0,r0
    bt      cr_nostep
    CR_RANGE 3,14
    bt      5f
    CR_ANIM 116
    bra     cr_nostep
    nop
5:  CR_ANIM 120
cr_nostep:
    CR_TEST 124                     ! a slide
    bf      cr_out
    mov.l   @r10,r1                 ! the floor
    mov     #50,r2
    cmp/ge  r2,r1
    bt      6f
    mov     r9,r4
    mov     r10,r5
    CR_CALL 128
    bra     cr_out
    nop
6:  CR      132,r1
    mov.l   @r1,r0
    add     #50,r0
    mov.l   r0,@r1
cr_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_walk(const uint32_t *c);   lara/col/land.c M_Walk
! Walking into the world: on the ground, lava a pit, the usual collision;
! a ceiling or a vault take her; a wall stops her (on the foot she is on);
! a fall; a step down or up (flattened with the step fix, else its
! animation for the foot); a slide; else she keeps to the floor.
! c: 0 item  4 coll  8 &gravity  12 &fall_speed  16 &move_angle  20 &rot.y
! 24 the flags' offset  28 STEPUP_HEIGHT  32 Lara_Col_GetInfo
! 36 Lara_Col_TestCeiling  40 Lara_Col_TestVault  44 deflect(item, coll)
! 48 Item_TestAnimEqual  52 LA(WALK_FORWARD)  56 Item_TestFrameRange
! 60 Item_SwitchToAnim  64 LA(WALK_STOP_RIGHT)  68 LA(WALK_STOP_LEFT)
! 72 collide_stop(item, coll)  76 Lara_Col_Fallen  80 &fix_step_glitch
! 84 NO_HEIGHT  88 the step animations  92 LA(WALK_DOWN_LEFT)
! 96 LA(WALK_DOWN_RIGHT)  100 LA(WALK_UP_STEP_LEFT)
! 104 LA(WALK_UP_STEP_RIGHT)  108 Lara_Col_TestSlide
! 112 Lara_Col_AlignToFloor
! r8 c  r9 item  r10 coll
    .macro CW off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CW_CALL off
    CW      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CW_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CW_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CW_ANIM off               ! Item_SwitchToAnim(item, c[off], 0)
    mov     r9,r4
    CW      \off,r5
    mov     #0,r6
    CW_CALL 60
    .endm
    .macro CW_RANGE lo, hi           ! frames lo..hi -> T when not
    mov     r9,r4
    mov     #\lo,r5
    mov     #\hi,r6
    CW_CALL 56
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CW_WALKING                ! the walk forward -> T when not
    mov     r9,r4
    CW      52,r5
    CW_CALL 48
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_walk
_dc_lara_col_walk:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #0,r0                   ! on the ground
    mov.l   @(8,r8),r1
    mov.b   r0,@r1
    mov.l   @(12,r8),r1
    mov.w   r0,@r1
    mov.l   @(20,r8),r1             ! the usual collision
    mov.w   @r1,r0
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov.l   @(28,r8),r1
    mov     r10,r2
    add     #76,r2
    mov.l   r1,@r2
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(24,r8),r0
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #7,r0                   ! lava a pit, slopes walls and pits
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    CW_CALL 32
    CW_TEST 36                      ! a ceiling, a vault
    bf      lcw_out
    CW_TEST 40
    bf      lcw_out
    CW_TEST 44                      ! a wall
    bt      lcw_nowall
    CW_WALKING
    bt      1f
    CW_RANGE 7,25
    bt      1f
    CW_ANIM 64                      ! on the right foot
    bra     lcw_nowall
    nop
1:  CW_WALKING
    bt      2f
    CW_RANGE 0,6
    bf      3f
    CW_RANGE 26,35
    bt      2f
3:  CW_ANIM 68                      ! on the left
    bra     lcw_nowall
    nop
2:  mov     r9,r4
    mov     r10,r5
    CW_CALL 72
lcw_nowall:
    CW_TEST 76                      ! a fall
    bf      lcw_out
    mov.l   @r10,r1                 ! a step down
    mov     #127,r2
    add     #1,r2                   ! 128
    cmp/gt  r2,r1
    bf      lcw_noddown
    CW      80,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      4f
    mov.l   @(12,r10),r1            ! side_front.floor
    CW      84,r3
    cmp/eq  r3,r1
    bt      5f
    cmp/ge  r2,r1
    bt      4f
5:  mov     #0,r0
    bra     lcw_noddown
    mov.l   r0,@r10
4:  CW      88,r0
    tst     r0,r0
    bt      lcw_noddown
    CW_WALKING
    bt      6f
    CW_RANGE 6,23
    bt      6f
    CW_ANIM 92
    bra     lcw_noddown
    nop
6:  CW_ANIM 96
lcw_noddown:
    mov.l   @r10,r1                 ! a step up
    CW      28,r2
    neg     r2,r2
    cmp/ge  r2,r1
    bf      lcw_noup
    mov     #-128,r3
    cmp/ge  r3,r1
    bt      lcw_noup
    CW      80,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      7f
    mov.l   @(12,r10),r1
    cmp/ge  r2,r1
    bf      8f
    mov     #127,r3
    add     #1,r3
    cmp/ge  r3,r1
    bf      7f
8:  mov     #0,r0
    bra     lcw_noup
    mov.l   r0,@r10
7:  CW      88,r0
    tst     r0,r0
    bt      lcw_noup
    CW_WALKING
    bt      9f
    CW_RANGE 5,22
    bt      9f
    CW      100,r5
    bra     10f
    nop
9:  CW      104,r5
10: mov     r9,r4
    mov     #0,r6
    CW_CALL 60
lcw_noup:
    CW_TEST 108                     ! a slide
    bf      lcw_out
    mov     r9,r4
    mov     r10,r5
    CW_CALL 112
lcw_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_turn(const uint32_t *c);   lara/state/land.c M_Turn
! Turning on the spot: dead or looking, she stops; else she turns faster,
! into the fast turn when it may (guns ready, or past the slow rate, not
! slowed), and walks, wades or runs off, or stops when the turn is let go.
! c: 0 &hit_points  4 &goal_anim_state  8 look_stops()
! 12 &current_anim_state  16 LS(TURN_LEFT)  20 &g_Input  24 &turn_rate
! 28 swamp(item)  32 item  36 the version  40 &water_status  44 LWS_WADE
! 48 &gun_status  52 LGS_READY  56 LS(FAST_TURN)  60 LS(STOP)  64 LS(WADE)
! 68 LS(WALK)  72 LS(RUN)  76 LARA_TURN_RATE  80 LARA_SLOW_TURN
! r8 c  r9 left  r10 fast let  r11 the input
    .macro TN off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro TN_GOAL off
    TN      \off,r2
    mov.l   @(4,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_turn
_dc_lara_turn:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r1                  ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bf      tn_stop
    mov.l   @(8,r8),r0              ! looking
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      tn_stop
    mov.l   @(12,r8),r1             ! which way
    mov.w   @r1,r1
    mov.l   @(16,r8),r2
    cmp/eq  r2,r1
    movt    r9
    mov.l   @(20,r8),r1
    mov.l   @r1,r11
    mov.l   @(24,r8),r3             ! faster
    mov.w   @r3,r1
    TN      76,r2
    tst     r9,r9
    bt      1f
    neg     r2,r2
1:  add     r2,r1
    mov.w   r1,@r3
    mov.l   @(32,r8),r4             ! the fast turn let
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    mov     #0,r10
    tst     r0,r0
    bf      2f
    mov     #1,r10
    mov.l   @(36,r8),r1
    mov     #3,r2
    cmp/ge  r2,r1
    bf      2f
    mov.l   @(40,r8),r1
    mov.l   @r1,r1
    mov.l   @(44,r8),r2
    cmp/eq  r2,r1
    bf      2f
    mov     #0,r10
2:  mov.l   @(48,r8),r1             ! guns ready
    mov.l   @r1,r1
    mov.l   @(52,r8),r2
    cmp/eq  r2,r1
    bf      3f
    tst     r10,r10
    bt      3f
    TN_GOAL 56
    bra     tn_on
    nop
3:  mov.l   @(24,r8),r3             ! past the slow rate
    mov.w   @r3,r1
    TN      80,r2
    tst     r9,r9
    bt      4f
    neg     r2,r2                   ! left: below -slow
    cmp/gt  r1,r2
    bf      tn_on
    bra     5f
    nop
4:  cmp/gt  r2,r1                   ! right: above slow
    bf      tn_on
5:  mov     r11,r0
    tst     #64,r0
    bf      6f
    tst     r10,r10
    bt      6f
    TN_GOAL 56
    bra     tn_on
    nop
6:  mov.w   r2,@r3                  ! held at the slow rate
tn_on:
    mov     r11,r0                  ! forward
    tst     #1,r0
    bt      7f
    mov.l   @(40,r8),r1
    mov.l   @r1,r1
    mov.l   @(44,r8),r2
    cmp/eq  r2,r1
    bf      8f
    TN_GOAL 64
    bra     tn_out
    nop
8:  mov     r11,r0
    tst     #64,r0
    bt      9f
    TN_GOAL 68
    bra     tn_out
    nop
9:  TN_GOAL 72
    bra     tn_out
    nop
7:  tst     r9,r9                   ! the turn let go
    bt      10f
    tst     #4,r0
    bf      tn_out
    bra     tn_stop
    nop
10: tst     #8,r0
    bf      tn_out
tn_stop:
    TN_GOAL 60
tn_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_fast_turn(const uint32_t *c);   lara/state/land.c M_FastTurn
! The fast turn: dead or looking, she stops; else at the fast rate, the way
! she turns, stopping when that way is let go.
! c: 0 &hit_points  4 &goal_anim_state  8 look_stops()  12 &turn_rate
! 16 &g_Input  20 LS(STOP)  24 M_FAST_TURN
    .text
    .align 2
    .global _dc_lara_fast_turn
_dc_lara_fast_turn:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r1                  ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bf      ft_stop
    mov.l   @(8,r8),r0              ! looking
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      ft_stop
    mov.l   @(16,r8),r1
    mov.l   @r1,r2                  ! the input
    mov.l   @(12,r8),r3
    mov.w   @r3,r1
    mov.l   @(24,r8),r0
    cmp/pz  r1
    bt      1f
    neg     r0,r0                   ! left
    mov.w   r0,@r3
    mov     r2,r0
    tst     #4,r0
    bt      ft_stop
    bra     ft_out
    nop
1:  mov.w   r0,@r3                  ! right
    mov     r2,r0
    tst     #8,r0
    bf      ft_out
ft_stop:
    mov.l   @(20,r8),r2
    mov.l   @(4,r8),r1
    mov.w   r2,@r1
ft_out:
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_lara_col_turn(const uint32_t *c);   lara/col/land.c M_Turn
! Turning into the world: on the ground, the usual collision; the floor
! dropped away (out of a swamp): she falls; a slide; else she keeps to the
! floor, or sinks in a swamp.
! c: 0 item  4 coll  8 &gravity  12 &fall_speed  16 &move_angle  20 &rot.y
! 24 the flags' offset  28 STEPUP_HEIGHT  32 Lara_Col_GetInfo  36 swamp(item)
! 40 Item_SwitchToAnim  44 LA(FALL_START)  48 &current_anim_state
! 52 &goal_anim_state  56 LS(JUMP_FORWARD)  60 Lara_Col_TestSlide
! 64 Lara_Col_AlignToFloor  68 &pos.y  72 the sink rate
! r8 c  r9 item  r10 coll  r11 a swamp
    .macro CT off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .text
    .align 2
    .global _dc_lara_col_turn
_dc_lara_col_turn:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #0,r0                   ! on the ground
    mov.l   @(8,r8),r1
    mov.b   r0,@r1
    mov.l   @(12,r8),r1
    mov.w   r0,@r1
    mov.l   @(20,r8),r1             ! the usual collision
    mov.w   @r1,r0
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov.l   @(28,r8),r1
    mov     r10,r2
    add     #76,r2
    mov.l   r1,@r2
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(24,r8),r0
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #3,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    mov     r9,r4                   ! a swamp
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r11
    mov.l   @r10,r1                 ! the floor dropped away
    mov     #100,r2
    cmp/gt  r2,r1
    bf      ct_slide
    tst     r11,r11
    bf      ct_slide
    mov     r9,r4
    mov.l   @(44,r8),r5
    mov     #0,r6
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    mov.l   @(56,r8),r2
    mov.l   @(48,r8),r1
    mov.w   r2,@r1
    mov.l   @(52,r8),r1
    mov.w   r2,@r1
    mov     #1,r0
    mov.l   @(8,r8),r1
    mov.b   r0,@r1
    mov     #0,r0
    mov.l   @(12,r8),r1
    bra     ct_out
    mov.w   r0,@r1
ct_slide:
    mov     r9,r4
    mov     r10,r5
    mov.l   @(60,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      ct_out
    mov.l   @r10,r1                 ! the floor, or sinking
    cmp/pz  r1
    bf      1f
    tst     r11,r11
    bt      1f
    CT      68,r1
    mov.l   @r1,r3
    CT      72,r2
    add     r2,r3
    bra     ct_out
    mov.l   r3,@r1
1:  mov     r9,r4
    mov     r10,r5
    CT      64,r0
    jsr     @r0
    nop
ct_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_step(const uint32_t *c);
! lara/state/land.c M_WalkBack (mode 0) and M_SideStep (mode 1)
! Stepping back or aside: dead, she stops; being moved, nothing; back: on
! while back is held, slowly or wading, else she stops; aside: she stops
! when the step is let go; and she turns slowly.
! c: 0 &hit_points  4 &goal_anim_state  8 &is_moving  12 &g_Input
! 16 &turn_rate  20 the mode  24 LS(STOP)  28 LS(WALK_BACK)
! 32 &water_status  36 LWS_WADE  40 &current_anim_state  44 LS(STEP_LEFT)
! 48 LARA_TURN_RATE  52 LARA_SLOW_TURN
    .text
    .align 2
    .global _dc_lara_step
_dc_lara_step:
    mov.l   @r4,r1                  ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    mov.l   @(24,r4),r2
    mov.l   @(4,r4),r1
    rts
    mov.w   r2,@r1
1:  mov.l   @(8,r4),r1              ! being moved
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    rts
    nop
2:  mov.l   @(12,r4),r1
    mov.l   @r1,r5                  ! the input
    mov.l   @(20,r4),r0
    tst     r0,r0
    bf      sp_aside
    mov.l   @(24,r4),r2             ! back: held, slowly or wading
    mov     r5,r0
    tst     #2,r0
    bt      sp_goal
    tst     #64,r0
    bf      3f
    mov.l   @(32,r4),r1
    mov.l   @r1,r1
    mov.l   @(36,r4),r3
    cmp/eq  r3,r1
    bf      sp_goal
3:  bra     sp_goal
    mov.l   @(28,r4),r2
sp_aside:
    mov.l   @(40,r4),r1             ! aside: the step held
    mov.w   @r1,r1
    mov.l   @(44,r4),r3
    cmp/eq  r3,r1
    mov     r5,r0
    bf      4f
    tst     #16,r0
    bf      sp_turn
    bra     5f
    nop
4:  tst     #32,r0
    bf      sp_turn
5:  mov.l   @(24,r4),r2
sp_goal:
    mov.l   @(4,r4),r1
    mov.w   r2,@r1
sp_turn:
    mov.l   @(16,r4),r3             ! the slow turn
    mov.w   @r3,r1
    mov.l   @(48,r4),r6
    mov.l   @(52,r4),r7
    mov     r5,r0
    tst     #4,r0
    bt      6f
    sub     r6,r1
    neg     r7,r7
    cmp/gt  r1,r7
    bf      7f
    bra     7f
    mov     r7,r1
6:  tst     #8,r0
    bt      8f
    add     r6,r1
    cmp/gt  r7,r1
    bf      7f
    mov     r7,r1
7:  mov.w   r1,@r3
8:  rts
    nop

! void dc_lara_col_walk_back(const uint32_t *c);   lara/col/land.c M_WalkBack
! Stepping back into the world: facing away, on the ground, any step down
! when wading or picking up; a ceiling; a wall stops her; a fall (with the
! fix); a step down (its animation for the foot); a slide; else she sinks
! in a swamp, comes down 50 wading, or keeps to the floor.
! c: 0 item  4 coll  8 &move_angle  12 &rot.y  16 &gravity  20 &fall_speed
! 24 &water_status  28 LWS_WADE  32 Lara_Interact_HasActiveType
! 36 LARA_INTERACT_PICKUP  40 NO_BAD_POS  44 STEPUP_HEIGHT
! 48 the flags' offset  52 Lara_Col_GetInfo  56 Lara_Col_TestCeiling
! 60 deflect(item, coll)  64 collide_stop(item, coll)
! 68 &fix_descending_glitch  72 Lara_Col_Fallen  76 swamp(item)
! 80 the step animations  84 Item_TestFrameRange  88 Item_SwitchToAnim
! 92 LA(WALK_DOWN_BACK_RIGHT)  96 LA(WALK_DOWN_BACK_LEFT)
! 100 Lara_Col_TestSlide  104 &pos.y  108 the sink rate
! 112 Lara_Col_AlignToFloor
! r8 c  r9 item  r10 coll  r11 a swamp  r12 stepping down
    .macro CB off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CB_CALL off
    CB      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CB_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CB_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_walk_back
_dc_lara_col_walk_back:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r1             ! facing away
    mov.w   @r1,r0
    mov.w   .Lcb_180,r1
    add     r1,r0
    mov.l   @(8,r8),r1
    mov.w   r0,@r1
    mov     #0,r0                   ! on the ground
    mov.l   @(16,r8),r1
    mov.b   r0,@r1
    mov.l   @(20,r8),r1
    mov.w   r0,@r1
    mov.l   @(24,r8),r1             ! any step down, wading or picking up
    mov.l   @r1,r1
    mov.l   @(28,r8),r2
    cmp/eq  r2,r1
    bt      1f
    mov.l   @(36,r8),r4
    CB_CALL 32
    extu.b  r0,r0
    tst     r0,r0
    bf      1f
    bra     2f
    mov.l   @(44,r8),r1
1:  mov.l   @(40,r8),r1
2:  mov     r10,r2
    add     #76,r2
    mov.l   r1,@r2                  ! bad_pos
    mov.l   @(44,r8),r1
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(48,r8),r0
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #7,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    CB_CALL 52
    CB_TEST 56                      ! a ceiling
    bf      cb_out
    CB_TEST 60                      ! a wall
    bt      3f
    mov     r9,r4
    mov     r10,r5
    CB_CALL 64
3:  CB      68,r1                   ! a fall, with the fix
    mov.b   @r1,r0
    tst     r0,r0
    bt      4f
    CB_TEST 72
    bf      cb_out
4:  mov     r9,r4                   ! a swamp
    CB_CALL 76
    extu.b  r0,r11
    mov     #0,r12                  ! stepping down
    mov.l   @r10,r1
    mov     #127,r2
    add     #1,r2
    cmp/gt  r2,r1
    bf      5f
    CB      44,r2
    cmp/ge  r2,r1
    bt      5f
    tst     r11,r11
    bf      5f
    mov     #1,r12
    CB      80,r0
    tst     r0,r0
    bt      5f
    mov     r9,r4
    mov     #26,r5
    mov     #55,r6
    CB_CALL 84
    extu.b  r0,r0
    tst     r0,r0
    CB      92,r5
    bf      6f
    CB      96,r5
6:  mov     r9,r4
    mov     #0,r6
    CB_CALL 88
5:  CB_TEST 100                     ! a slide
    bf      cb_out
    mov.l   @r10,r1                 ! sinking, coming down, the floor
    cmp/pz  r1
    bf      7f
    tst     r11,r11
    bt      7f
    CB      104,r1
    mov.l   @r1,r3
    CB      108,r2
    add     r2,r3
    bra     cb_out
    mov.l   r3,@r1
7:  CB      24,r1
    mov.l   @r1,r1
    CB      28,r2
    cmp/eq  r2,r1
    bf      8f
    mov.l   @r10,r1
    mov     #50,r2
    cmp/ge  r2,r1
    bf      8f
    tst     r12,r12
    bf      8f
    CB      104,r1
    mov.l   @r1,r3
    add     #50,r3
    bra     cb_out
    mov.l   r3,@r1
8:  mov     r9,r4
    mov     r10,r5
    CB_CALL 112
cb_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lcb_180:
    .short  -32768
    .align 2

! void dc_lara_fast_back(const uint32_t *c);   lara/state/land.c M_FastBack
! The hop back: then she stops; she turns at the middle rate.
! c: 0 &goal_anim_state  4 LS(STOP)  8 &g_Input  12 &turn_rate
! 16 LARA_TURN_RATE  20 LARA_MED_TURN
    .text
    .align 2
    .global _dc_lara_fast_back
_dc_lara_fast_back:
    mov.l   @(4,r4),r2
    mov.l   @r4,r1
    mov.w   r2,@r1
    mov.l   @(8,r4),r1
    mov.l   @r1,r0
    mov.l   @(12,r4),r3
    mov.w   @r3,r1
    mov.l   @(16,r4),r6
    mov.l   @(20,r4),r7
    tst     #4,r0
    bt      1f
    sub     r6,r1
    neg     r7,r7
    cmp/gt  r1,r7
    bf      2f
    bra     2f
    mov     r7,r1
1:  tst     #8,r0
    bt      3f
    add     r6,r1
    cmp/gt  r7,r1
    bf      2f
    mov     r7,r1
2:  mov.w   r1,@r3
3:  rts
    nop

! void dc_lara_col_side(const uint32_t *c);
! lara/col/land.c M_SideStep (mode 0) and M_FastBack (mode 1)
! Stepping aside: her way a quarter turn off, on the ground, a half step up
! or down (any down wading or picking up); a ceiling; a wall stops her; a
! fall (with the fix, out of a swamp); a slide; else she sinks in a swamp
! or keeps to the floor.
! The hop back: facing away, on the ground, slopes walls unless she may
! stumble on them; a ceiling; a drop: she falls back; a slide (stumbling);
! a wall stops her; she keeps to the floor.
! c: 0 item  4 coll  8 the mode  12 &move_angle  16 &rot.y
! 20 &current_anim_state  24 LS(STEP_RIGHT)  28 &gravity  32 &fall_speed
! 36 &water_status  40 LWS_WADE  44 Lara_Interact_HasActiveType
! 48 LARA_INTERACT_PICKUP  52 NO_BAD_POS  56 the flags' offset
! 60 Lara_Col_GetInfo  64 Lara_Col_TestCeiling  68 deflect(item, coll)
! 72 collide_stop(item, coll)  76 &fix_descending_glitch  80 swamp(item)
! 84 Lara_Col_Fallen  88 Lara_Col_TestSlide  92 &pos.y  96 the sink rate
! 100 Lara_Col_AlignToFloor  104 &enable_back_slope_stumble
! 108 STEPUP_HEIGHT  112 Item_SwitchToAnim  116 LA(FALL_BACK)
! 120 LS(FALL_BACK)  124 &goal_anim_state
! r8 c  r9 item  r10 coll  r11 a swamp  r12 the mode
    .macro SD off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SD_CALL off
    SD      \off,r0
    jsr     @r0
    nop
    .endm
    .macro SD_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    SD_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_side
_dc_lara_col_side:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r12
    mov.l   @(16,r8),r1             ! her way
    mov.w   @r1,r2
    tst     r12,r12
    bt      1f
    mov.w   .Lsd_180,r1             ! back
    bra     2f
    add     r1,r2
1:  mov.l   @(20,r8),r1             ! aside
    mov.w   @r1,r1
    mov.l   @(24,r8),r3
    cmp/eq  r3,r1
    mov.w   .Lsd_90,r1
    bt      3f
    neg     r1,r1
3:  add     r1,r2
2:  mov.l   @(12,r8),r1
    mov.w   r2,@r1
    mov     #0,r0                   ! on the ground
    mov.l   @(28,r8),r1
    mov.b   r0,@r1
    mov.l   @(32,r8),r1
    mov.w   r0,@r1
    mov     r10,r2
    add     #76,r2
    tst     r12,r12
    bf      sd_back
    mov.l   @(36,r8),r1             ! aside: a half step
    mov.l   @r1,r1
    mov.l   @(40,r8),r3
    cmp/eq  r3,r1
    bt      4f
    mov.l   @(48,r8),r4
    SD_CALL 44
    extu.b  r0,r0
    tst     r0,r0
    mov     r10,r2
    add     #76,r2
    bf      4f
    mov     #127,r1
    bra     5f
    add     #1,r1
4:  mov.l   @(52,r8),r1
5:  mov.l   r1,@r2
    mov     #-128,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(56,r8),r0
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #7,r0
    bra     sd_info
    mov.w   r0,@r1
sd_back:
    mov.l   @(56,r8),r0             ! back: slopes walls unless stumbling
    add     r10,r0
    mov     r0,r3
    mov.w   @r3,r0
    mov     #-4,r1
    and     r1,r0
    or      #2,r0
    mov     r0,r4
    SD      104,r1
    mov.b   @r1,r0
    tst     r0,r0
    movt    r0
    or      r4,r0
    mov.w   r0,@r3
    mov     r10,r2
    add     #76,r2
    mov.l   @(52,r8),r1
    mov.l   r1,@r2
    SD      108,r1
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
sd_info:
    mov     r9,r4
    mov     r10,r5
    SD_CALL 60
    SD_TEST 64                      ! a ceiling
    bf      sd_out
    tst     r12,r12
    bf      sd_hop
    SD_TEST 68                      ! aside: a wall
    bt      6f
    mov     r9,r4
    mov     r10,r5
    SD_CALL 72
6:  mov     r9,r4                   ! a swamp
    SD_CALL 80
    extu.b  r0,r11
    SD      76,r1                   ! a fall, with the fix
    mov.b   @r1,r0
    tst     r0,r0
    bt      7f
    tst     r11,r11
    bf      7f
    SD_TEST 84
    bf      sd_out
7:  SD_TEST 88                      ! a slide
    bf      sd_out
    mov.l   @r10,r1
    cmp/pz  r1
    bf      sd_floor
    tst     r11,r11
    bt      sd_floor
    SD      92,r1                   ! sinking
    mov.l   @r1,r3
    SD      96,r2
    add     r2,r3
    bra     sd_out
    mov.l   r3,@r1
sd_hop:
    mov.l   @r10,r1                 ! back: a drop
    mov     #100,r2
    add     r2,r2                   ! 200
    cmp/gt  r2,r1
    bf      8f
    mov     r9,r4
    SD      116,r5
    mov     #0,r6
    SD_CALL 112
    SD      120,r2
    SD      20,r1
    mov.w   r2,@r1
    SD      124,r1
    mov.w   r2,@r1
    mov     #1,r0
    mov.l   @(28,r8),r1
    mov.b   r0,@r1
    mov     #0,r0
    mov.l   @(32,r8),r1
    bra     sd_out
    mov.w   r0,@r1
8:  SD      104,r1                  ! a slide, stumbling
    mov.b   @r1,r0
    tst     r0,r0
    bt      9f
    SD_TEST 88
    bf      sd_out
9:  SD_TEST 68                      ! a wall
    bt      sd_floor
    mov     r9,r4
    mov     r10,r5
    SD_CALL 72
sd_floor:
    mov     r9,r4
    mov     r10,r5
    SD_CALL 100
sd_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lsd_180:
    .short  -32768
.Lsd_90:
    .short  16384
    .align 2

! void dc_lara_wade(const uint32_t *c);   lara/state/land.c M_Wade
! Wading: no sprint; dead, she stops; the camera low; she turns and leans
! (slowly and half as much in a swamp) and wades on, runs out of the water,
! or stops.
! c: 0 item  4 &sprinting  8 &hit_points  12 &goal_anim_state  16 LS(STOP)
! 20 &target_elevation  24 CAM_WADE_ELEVATION  28 swamp(item)  32 &g_Input
! 36 &turn_rate  40 &rot.z  44 LARA_TURN_RATE  48 LARA_LEAN_RATE
! 52 the slow turn  56 half the lean  60 the fast turn  64 the lean
! 68 LS(WADE)  72 &water_status  76 LWS_ABOVE_WATER  80 LS(RUN)
! r8 c  r9 a swamp
    .text
    .align 2
    .global _dc_lara_wade
_dc_lara_wade:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov     #0,r0                   ! no sprint
    mov.l   @(4,r8),r1
    mov.b   r0,@r1
    mov.l   @(8,r8),r1              ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bf      wd_stop
    mov.l   @(24,r8),r2             ! the camera low
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    mov.l   @r8,r4                  ! a swamp
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r9
    mov.l   @(52,r8),r6             ! the limits
    mov.l   @(56,r8),r7
    tst     r9,r9
    bf      1f
    mov.l   @(60,r8),r6
    mov     #64,r0
    mov.l   @(r0,r8),r7
1:  mov.l   @(32,r8),r1
    mov.l   @r1,r0                  ! the input
    mov.l   @(36,r8),r3
    mov.w   @r3,r1                  ! turn_rate
    mov.l   @(40,r8),r5
    mov.w   @r5,r2                  ! rot.z
    tst     #4,r0
    bt      2f
    mov.l   @(44,r8),r4             ! left
    sub     r4,r1
    neg     r6,r6
    cmp/gt  r1,r6
    bf      3f
    mov     r6,r1
3:  mov.w   r1,@r3
    mov.l   @(48,r8),r4
    sub     r4,r2
    neg     r7,r7
    cmp/gt  r2,r7
    bf      4f
    mov     r7,r2
4:  bra     wd_go
    mov.w   r2,@r5
2:  tst     #8,r0
    bt      wd_go
    mov.l   @(44,r8),r4             ! right
    add     r4,r1
    cmp/gt  r6,r1
    bf      5f
    mov     r6,r1
5:  mov.w   r1,@r3
    mov.l   @(48,r8),r4
    add     r4,r2
    cmp/gt  r7,r2
    bf      6f
    mov     r7,r2
6:  mov.w   r2,@r5
wd_go:
    tst     #1,r0                   ! forward
    bt      wd_stop
    mov     #68,r0
    mov.l   @(r0,r8),r2
    tst     r9,r9
    bf      wd_goal
    mov     #72,r0                  ! out of the water: she runs
    mov.l   @(r0,r8),r1
    mov.l   @r1,r1
    mov     #76,r0
    mov.l   @(r0,r8),r3
    cmp/eq  r3,r1
    bf      wd_goal
    mov     #80,r0
    bra     wd_goal
    mov.l   @(r0,r8),r2
wd_stop:
    mov.l   @(16,r8),r2
wd_goal:
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_wade(const uint32_t *c);   lara/col/land.c M_Wade
! Wading into the world: slopes walls, any step down; a ceiling or a vault;
! a wall stops her (smashed into from the wade, with the fix, out of a
! swamp); a fall (out of a swamp); a step up (its animation for the foot);
! a slide; else she comes down 50, keeps to the floor, or sinks in a swamp.
! c: 0 item  4 coll  8 &move_angle  12 &rot.y  16 the flags' offset
! 20 NO_BAD_POS  24 STEPUP_HEIGHT  28 Lara_Col_GetInfo
! 32 Lara_Col_TestCeiling  36 Lara_Col_TestVault  40 swamp(item)
! 44 deflect(item, coll)  48 &rot.z  52 &fix_wade_wall_hit  56 LS(WADE)
! 60 Item_TestAnimEqual  64 LA(WADE)  68 LS(SPLAT)  72 &current_anim_state
! 76 Item_TestFrameRange  80 Item_SwitchToAnim  84 LA(WALL_SMASH_LEFT)
! 88 LA(WALL_SMASH_RIGHT)  92 collide_stop(item, coll)  96 Lara_Col_Fallen
! 100 LA(RUN_UP_STEP_LEFT)  104 LA(RUN_UP_STEP_RIGHT)
! 108 Lara_Col_TestSlide  112 &pos.y  116 Lara_Col_AlignToFloor
! 120 the sink rate
! COLL_INFO: 0 side_mid.floor  12 side_front.floor  20 side_front.type
! 112 old_anim_state
! r8 c  r9 item  r10 coll  r11 a swamp
    .macro CD off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CD_CALL off
    CD      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CD_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CD_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CD_ANIM off               ! Item_SwitchToAnim(item, c[off], 0)
    mov     r9,r4
    CD      \off,r5
    mov     #0,r6
    CD_CALL 80
    .endm
    .macro CD_RANGE lo, hi           ! frames lo..hi -> T when not
    mov     r9,r4
    mov     #\lo,r5
    mov     #\hi,r6
    CD_CALL 76
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_wade
_dc_lara_col_wade:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r1             ! her way
    mov.w   @r1,r0
    mov.l   @(8,r8),r1
    mov.w   r0,@r1
    mov.l   @(16,r8),r0             ! slopes walls
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #1,r0
    mov.w   r0,@r1
    mov     r10,r2
    add     #76,r2
    mov.l   @(20,r8),r1
    mov.l   r1,@r2
    mov.l   @(24,r8),r1
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    CD_CALL 28
    CD_TEST 32                      ! a ceiling, a vault
    bf      cd_out
    CD_TEST 36
    bf      cd_out
    mov     r9,r4                   ! a swamp
    CD_CALL 40
    extu.b  r0,r11
    CD_TEST 44                      ! a wall
    bt      cd_nowall
    mov     #0,r0
    mov.l   @(48,r8),r1
    mov.w   r0,@r1
    mov.l   @(52,r8),r1             ! smashed into, with the fix
    mov.b   @r1,r0
    tst     r0,r0
    bt      cd_stop
    mov.l   @(20,r10),r0            ! a wall or a split ahead
    tst     r0,r0
    bt      1f
    cmp/eq  #4,r0
    bf      cd_stop
1:  mov.l   @(12,r10),r1            ! far below
    mov.w   .Lcd_640,r2
    cmp/ge  r2,r1
    bt      cd_stop
    mov     r10,r1                  ! from the wade
    add     #112,r1
    mov.w   @r1,r1
    mov.l   @(56,r8),r2
    cmp/eq  r2,r1
    bf      cd_stop
    mov     r9,r4
    CD      64,r5
    CD_CALL 60
    extu.b  r0,r0
    tst     r0,r0
    bt      cd_stop
    tst     r11,r11
    bf      cd_stop
    CD      68,r2
    CD      72,r1
    mov.w   r2,@r1
    CD_RANGE 0,9
    bt      2f
    CD_ANIM 84
    bra     cd_out
    nop
2:  CD_RANGE 10,21
    bt      cd_stop
    CD_ANIM 88
    bra     cd_out
    nop
cd_stop:
    mov     r9,r4
    mov     r10,r5
    CD_CALL 92
cd_nowall:
    tst     r11,r11                 ! a fall
    bf      3f
    CD_TEST 96
    bf      cd_out
3:  mov.l   @r10,r1                 ! a step up
    mov.l   @(24,r8),r2
    neg     r2,r2
    cmp/ge  r2,r1
    bf      cd_slide
    mov     #-128,r3
    cmp/ge  r3,r1
    bt      cd_slide
    tst     r11,r11
    bf      cd_slide
    CD_RANGE 3,14
    bt      4f
    CD_ANIM 100
    bra     cd_slide
    nop
4:  CD_ANIM 104
cd_slide:
    CD_TEST 108                     ! a slide
    bf      cd_out
    mov.l   @r10,r1
    mov     #50,r2
    cmp/ge  r2,r1
    bf      5f
    tst     r11,r11
    bf      5f
    CD      112,r1                  ! comes down 50
    mov.l   @r1,r3
    add     #50,r3
    bra     cd_out
    mov.l   r3,@r1
5:  cmp/pz  r1
    bf      6f
    tst     r11,r11
    bt      6f
    CD      112,r1                  ! sinks
    mov.l   @r1,r3
    CD      120,r2
    add     r2,r3
    bra     cd_out
    mov.l   r3,@r1
6:  mov     r9,r4
    mov     r10,r5
    CD_CALL 116
cd_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lcd_640:
    .short  -640
    .align 2

! void dc_lara_sprint(const uint32_t *c);   lara/state/land.c M_Sprint
! Sprinting: dead, out of breath or wading, or the sprint let go (toggled
! off, or no longer held): back to the run; else the breath spent (not
! endless), a roll, a crouch; else she looks (PS1 demos), turns and leans
! (wide), and rolls on a jump, walks, sprints on, or stops.
! c: 0 item  4 &hit_points  8 &sprint_timer  12 &water_status  16 LWS_WADE
! 20 &sprinting  24 &goal_anim_state  28 LS(RUN)  32 &enable_toggle_sprint
! 36 &g_InputDB  40 &g_Input  44 &enable_endless_sprint
! 48 Lara_Col_WadeSplash  52 &current_anim_state  56 LS(ROLL)  60 LS(STOP)
! 64 Item_SwitchToAnim  68 LA(ROLL_START)  72 crouch()  76 the crouch's state
! 80 look  84 &turn_rate  88 &rot.z  92 the turn rate  96 the most turn
! 100 LARA_LEAN_RATE  104 the most lean  108 &gravity  112 LS(SPRINT_ROLL)
! 116 LS(WALK)  120 LS(SPRINT)
! r8 c  r9 the input
    .macro SP off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SP_CALL off
    SP      \off,r0
    jsr     @r0
    nop
    .endm
    .macro SP_GOAL off
    SP      \off,r2
    mov.l   @(24,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_sprint
_dc_lara_sprint:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r1              ! dead, out of breath, wading
    mov.w   @r1,r0
    cmp/pl  r0
    bf      sp_run
    mov.l   @(8,r8),r1
    mov.w   @r1,r0
    cmp/pl  r0
    bf      sp_run
    mov.l   @(12,r8),r1
    mov.l   @r1,r1
    mov.l   @(16,r8),r2
    cmp/eq  r2,r1
    bt      sp_run
    mov.l   @(40,r8),r1
    mov.l   @r1,r9                  ! the input
    mov.l   @(32,r8),r1             ! the sprint let go
    mov.b   @r1,r0
    tst     r0,r0
    bt      1f
    mov.l   @(20,r8),r1             ! toggled: off, or pressed again
    mov.b   @r1,r0
    tst     r0,r0
    bt      sp_run
    mov.l   @(36,r8),r1
    mov.l   @r1,r0
    shlr8   r0
    tst     #0x20,r0
    bf      sp_run
    bra     2f
    nop
1:  mov     r9,r0                   ! held
    shlr8   r0
    tst     #0x20,r0
    bt      sp_run
2:  mov.l   @(44,r8),r1             ! the breath spent
    mov.b   @r1,r0
    tst     r0,r0
    bf      3f
    mov.l   @(8,r8),r1
    mov.w   @r1,r0
    add     #-1,r0
    mov.w   r0,@r1
3:  mov     r9,r0                   ! a roll
    shlr8   r0
    tst     #0x10,r0
    bt      sp_noroll
    mov.l   @r8,r4
    SP_CALL 48
    mov     #0,r0
    mov.l   @(20,r8),r1
    mov.b   r0,@r1
    SP      56,r2
    SP      52,r1
    mov.w   r2,@r1
    SP_GOAL 60
    mov.l   @r8,r4
    SP      68,r5
    mov     #2,r6
    SP_CALL 64
    bra     sp_out
    nop
sp_noroll:
    SP_CALL 72                      ! a crouch
    extu.b  r0,r0
    tst     r0,r0
    bt      4f
    SP_GOAL 76
    bra     sp_out
    nop
4:  SP_CALL 80                      ! looks: may take the input
    SP      40,r1
    mov.l   @r1,r9
    SP      84,r3                   ! turns and leans
    mov.w   @r3,r1
    SP      88,r5
    mov.w   @r5,r2
    SP      92,r6
    SP      96,r7
    mov     r9,r0
    tst     #4,r0
    bt      5f
    sub     r6,r1                   ! left
    neg     r7,r7
    cmp/gt  r1,r7
    bf      6f
    mov     r7,r1
6:  mov.w   r1,@r3
    SP      100,r6
    SP      104,r7
    sub     r6,r2
    neg     r7,r7
    cmp/gt  r2,r7
    bf      7f
    mov     r7,r2
7:  bra     sp_go
    mov.w   r2,@r5
5:  tst     #8,r0
    bt      sp_go
    add     r6,r1                   ! right
    cmp/gt  r7,r1
    bf      8f
    mov     r7,r1
8:  mov.w   r1,@r3
    SP      100,r6
    SP      104,r7
    add     r6,r2
    cmp/gt  r7,r2
    bf      9f
    mov     r7,r2
9:  mov.w   r2,@r5
sp_go:
    mov     r9,r0                   ! a jump: a roll
    shlr8   r0
    tst     #1,r0
    bt      10f
    SP      108,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      10f
    SP_GOAL 112
    bra     sp_out
    nop
10: mov     r9,r0                   ! forward
    tst     #1,r0
    bt      11f
    tst     #64,r0
    bt      12f
    SP_GOAL 116
    bra     sp_out
    nop
12: SP_GOAL 120
    bra     sp_out
    nop
11: tst     #12,r0                  ! no turn: she stops
    bf      sp_out
    SP_GOAL 60
    bra     sp_out
    nop
sp_run:
    mov     #0,r0
    mov.l   @(20,r8),r1
    mov.b   r0,@r1
    SP_GOAL 28
sp_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_sprint(const uint32_t *c);   lara/col/land.c M_Sprint
! Sprinting into the world: slopes walls, any step down; a ceiling or a
! vault; a wall stops her, smashed into (the sprint over); a fall; a step
! up (its animation for the foot, the sprint not responsive); a slide;
! else she comes down to the floor, 50 at most.
! c: 0 item  4 coll  8 &move_angle  12 &rot.y  16 the flags' offset
! 20 NO_BAD_POS  24 STEPUP_HEIGHT  28 Lara_Col_GetInfo
! 32 Lara_Col_TestCeiling  36 Lara_Col_TestVault  40 deflect(item, coll)
! 44 &rot.z  48 wall(item)  52 Item_SwitchToAnim  56 LA(WALL_SMASH_LEFT)
! 60 &sprinting  64 collide_stop(item, coll)  68 Lara_Col_Fallen
! 72 &enable_responsive_sprint  76 Item_TestFrameRange
! 80 LA(RUN_UP_STEP_LEFT)  84 LA(RUN_UP_STEP_RIGHT)  88 Lara_Col_TestSlide
! 92 &pos.y
! r8 c  r9 item  r10 coll
    .macro CP off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CP_CALL off
    CP      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CP_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CP_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_sprint
_dc_lara_col_sprint:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r1             ! her way
    mov.w   @r1,r0
    mov.l   @(8,r8),r1
    mov.w   r0,@r1
    mov     r10,r2                  ! any step down
    add     #76,r2
    mov.l   @(20,r8),r1
    mov.l   r1,@r2
    mov.l   @(24,r8),r1
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(16,r8),r0             ! slopes walls
    add     r10,r0
    mov     r0,r1
    mov.w   @r1,r0
    or      #1,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    CP_CALL 28
    CP_TEST 32                      ! a ceiling, a vault
    bf      cp_out
    CP_TEST 36
    bf      cp_out
    CP_TEST 40                      ! a wall
    bt      cp_nowall
    mov     #0,r0
    mov.l   @(44,r8),r1
    mov.w   r0,@r1
    mov     r9,r4
    CP_CALL 48
    extu.b  r0,r0
    tst     r0,r0
    bt      1f
    mov     r9,r4                   ! smashed into
    mov.l   @(56,r8),r5
    mov     #0,r6
    CP_CALL 52
    mov     #0,r0
    mov.l   @(60,r8),r1
    bra     cp_out
    mov.b   r0,@r1
1:  mov     r9,r4
    mov     r10,r5
    CP_CALL 64
cp_nowall:
    CP_TEST 68                      ! a fall
    bf      cp_out
    CP      72,r1                   ! a step up
    mov.b   @r1,r0
    tst     r0,r0
    bf      cp_slide
    mov.l   @r10,r1
    mov.l   @(24,r8),r2
    neg     r2,r2
    cmp/ge  r2,r1
    bf      cp_slide
    mov     #-128,r3
    cmp/ge  r3,r1
    bt      cp_slide
    mov     r9,r4
    mov     #4,r5
    mov     #13,r6
    CP_CALL 76
    extu.b  r0,r0
    tst     r0,r0
    CP      80,r5
    bf      2f
    CP      84,r5
2:  mov     r9,r4
    mov     #0,r6
    CP_CALL 52
cp_slide:
    CP_TEST 88                      ! a slide
    bf      cp_out
    mov.l   @r10,r1                 ! down to the floor, 50 at most
    mov     #50,r2
    cmp/gt  r2,r1
    bf      3f
    mov     r2,r1
3:  CP      92,r3
    mov.l   @r3,r0
    add     r1,r0
    mov.l   r0,@r3
cp_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_slide(const uint32_t *c);   lara/state/land.c M_Slide
! Sliding: forward, the camera low and steady; out of the slide into a run
! (a sprint when held and let), a run asked for early (slide to run,
! responsive), or a jump off (forward or back; with jump twists, not while
! pushing against the slide).
! c: 0 item  4 &current_anim_state  8 LS(SLIDE)  12 &g_Camera.flags
! 16 CF_NO_CHUNKY  20 &target_elevation  24 the slide's elevation
! 28 &g_Input  32 Item_TestAnimEqual  36 LA(SLIDE_FORWARD_TO_RUN)
! 40 &enable_sprint  44 LS(SPRINT)  48 LS(RUN)  52 &goal_anim_state
! 56 &enable_slide_to_run  60 LS(STOP)  64 Lara_State_IsResponsive
! 68 LA_SLIDE_FORWARD  72 LS(RESPONSIVE)  76 &enable_jump_twists
! 80 LS(JUMP_FORWARD)  84 LS(JUMP_BACK)
! r8 c  r9 forward  r10 the opposite held  r11 the input
    .macro SL off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SL_GOAL off
    SL      \off,r2
    mov.l   @(52,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_slide
_dc_lara_slide:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(28,r8),r1
    mov.l   @r1,r11
    mov.l   @(4,r8),r1              ! forward or back
    mov.w   @r1,r1
    mov.l   @(8,r8),r2
    cmp/eq  r2,r1
    movt    r9
    mov     r11,r0
    tst     r9,r9
    bt      1f
    mov.l   @(16,r8),r2             ! forward: the camera
    mov.l   @(12,r8),r1
    mov.l   r2,@r1
    mov.l   @(24,r8),r2
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    shlr    r0                      ! back held
1:  and     #1,r0                   ! (back: forward held)
    mov     r0,r10
    mov.l   @r8,r4                  ! out of the slide: a run
    mov.l   @(36,r8),r5
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      sl_early
    mov     r11,r0
    shlr8   r0
    tst     #0x20,r0
    bt      2f
    mov.l   @(40,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    SL_GOAL 44
    bra     sl_out
    nop
2:  SL_GOAL 48
    bra     sl_out
    nop
sl_early:
    tst     r9,r9                   ! a run asked for early
    bt      sl_jump
    mov.l   @(56,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      sl_jump
    mov.l   @(52,r8),r1
    mov.w   @r1,r1
    mov.l   @(60,r8),r2
    cmp/eq  r2,r1
    bf      sl_jump
    mov     r11,r0
    tst     #1,r0
    bt      sl_jump
    SL      68,r4
    SL      64,r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      sl_jump
    SL_GOAL 72
    bra     sl_out
    nop
sl_jump:
    mov     r11,r0                  ! a jump off
    shlr8   r0
    tst     #1,r0
    bt      sl_out
    SL      76,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      3f
    tst     r10,r10
    bf      sl_out
3:  tst     r9,r9
    bt      4f
    SL_GOAL 80
    bra     sl_out
    nop
4:  SL_GOAL 84
sl_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_sprint_roll(const uint32_t *c);
! lara/state/land.c M_SprintRoll
! The roll out of a sprint: no sprint; falling fast (not dying, stopping or
! running): the fast fall.
! c: 0 &sprinting  4 &goal_anim_state  8 LS(DEATH)  12 LS(STOP)  16 LS(RUN)
! 20 &fall_speed  24 M_FAST_FALL_SPEED  28 LS(FAST_FALL)
    .text
    .align 2
    .global _dc_lara_sprint_roll
_dc_lara_sprint_roll:
    mov.l   @r4,r1
    mov     #0,r0
    mov.b   r0,@r1
    mov.l   @(4,r4),r3
    mov.w   @r3,r1
    mov.l   @(8,r4),r2
    cmp/eq  r2,r1
    bt      1f
    mov.l   @(12,r4),r2
    cmp/eq  r2,r1
    bt      1f
    mov.l   @(16,r4),r2
    cmp/eq  r2,r1
    bt      1f
    mov.l   @(20,r4),r1
    mov.w   @r1,r1
    mov.l   @(24,r4),r2
    cmp/gt  r2,r1
    bf      1f
    mov.l   @(28,r4),r2
    mov.w   r2,@r3
1:  rts
    nop

! void dc_lara_roll(uint16_t *flags, int32_t ps1);
! lara/state/land.c M_Roll
! Rolling: no hit taken, but in a PS1 demo.
    .text
    .align 2
    .global _dc_lara_roll
_dc_lara_roll:
    tst     r5,r5
    bf      1f
    mov.w   @r4,r0
    mov     #-17,r1                 ! ~0x10: enable_hit
    and     r1,r0
    mov.w   r0,@r4
1:  rts
    nop

! void dc_lara_pose(const uint32_t *c);   lara/state/land.c M_Pose
! Posing when idle: dead, she dies; she looks; a roll; in the pose, the
! idle time counted and the pose given up when she moves (or now and then
! after ten seconds); the camera swung round for it (with the pose camera)
! or back.
! c: 0 item  4 &hit_points  8 &goal_anim_state  12 LS(DEATH)  16 &g_Input
! 20 Lara_Look_UpDown  24 &look_mode  28 LOOK_MODE_RESTRICTED
! 32 Lara_Look_LeftRight  36 LS(ROLL)  40 &current_anim_state  44 LS(POSE)
! 48 &idle_timer  52 should_stop()  56 M_CANCEL_POSE_TIME
! 60 Random_GetControl  64 M_CANCEL_POSE_CHANCE  68 LS(STOP)
! 72 &enable_idle_pose_camera  76 LS(POSE_START)  80 Item_TestFrameEqual
! 84 &g_Camera.type  88 CAM_CHASE  92 Item_TestAnimEqual
! 96 LA(POSE_RIGHT_START)  100 the right angle  104 the left angle
! 108 &additional_angle
! r8 c  r9 the camera cancelled
    .macro PO off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro PO_CALL off
    PO      \off,r0
    jsr     @r0
    nop
    .endm
    .macro PO_GOAL off
    PO      \off,r2
    mov.l   @(8,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_pose
_dc_lara_pose:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r1              ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    PO_GOAL 12
    bra     po_out
    nop
1:  mov.l   @(16,r8),r1             ! looks
    mov.l   @r1,r0
    shlr8   r0
    tst     #0x08,r0
    bt      2f
    PO_CALL 20
    mov.l   @(24,r8),r1
    mov.l   @r1,r1
    mov.l   @(28,r8),r2
    cmp/eq  r2,r1
    bf      2f
    PO_CALL 32
    bra     po_out
    nop
2:  mov     #0,r9
    mov.l   @(16,r8),r1             ! a roll (not a jump)
    mov.l   @r1,r0
    shlr8   r0
    tst     #0x10,r0
    bt      3f
    tst     #0x01,r0
    bf      3f
    PO_GOAL 36
    bra     po_camera
    mov     #1,r9
3:  mov.l   @(40,r8),r1             ! in the pose
    mov.w   @r1,r1
    mov.l   @(44,r8),r2
    cmp/eq  r2,r1
    bf      po_camera
    mov.l   @(48,r8),r1
    mov.l   @r1,r0
    add     #1,r0
    mov.l   r0,@r1
    PO_CALL 52                      ! moves
    extu.b  r0,r0
    tst     r0,r0
    bf      4f
    mov.l   @(48,r8),r1             ! after ten seconds, now and then
    mov.l   @r1,r1
    mov.l   @(56,r8),r2
    cmp/ge  r2,r1
    bf      po_camera
    PO_CALL 60
    mov     r0,r3
    PO      64,r2
    cmp/ge  r2,r3
    bt      po_camera
4:  PO_GOAL 68
    mov     #1,r9
po_camera:
    PO      72,r1                   ! the pose camera
    mov.b   @r1,r0
    tst     r0,r0
    bt      po_out
    mov.l   @(40,r8),r1
    mov.w   @r1,r1
    PO      76,r2
    cmp/eq  r2,r1
    bf      po_back
    mov.l   @r8,r4
    mov     #-1,r5
    PO_CALL 80
    extu.b  r0,r0
    tst     r0,r0
    bt      po_back
    PO      84,r1
    mov.l   @r1,r1
    PO      88,r2
    cmp/eq  r2,r1
    bf      po_back
    mov.l   @r8,r4                  ! swung round
    PO      96,r5
    PO_CALL 92
    extu.b  r0,r0
    tst     r0,r0
    PO      100,r2
    bf      5f
    PO      104,r2
5:  PO      108,r1
    bra     po_out
    mov.w   r2,@r1
po_back:
    tst     r9,r9                   ! or back
    bt      po_out
    PO      108,r1
    mov     #0,r0
    mov.w   r0,@r1
po_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! Lara's jumps (lara/state/jump.c), each with its table c (r4); the
! offsets are in the C (jump.c's dc_ tables).
    .macro JP off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm

! void dc_lara_compress(const uint32_t *c);   M_Compress
! Crouched to jump: out of the water, the way asked for when the floor
! there lets her (forward, left, right, back), else a responsive roll;
! falling fast: the fast fall.
! c: 0 item  4 &water_status  8 LWS_WADE  12 &g_Input  16 Lara_FloorFront
! 20 &rot.y  24 STEP_L  28 -STEPUP_HEIGHT  32 &goal_anim_state
! 36 &move_angle  40 LS(JUMP_FORWARD)  44 LS(JUMP_LEFT)  48 LS(JUMP_RIGHT)
! 52 LS(JUMP_BACK)  56 &enable_alternative_turns  60 Lara_State_IsResponsive
! 64 LA_STAND_TO_JUMP  68 LS(RESPONSIVE)  72 &fall_speed  76 the fast fall
! 80 LS(FAST_FALL)
! r8 c  r9 the input  r10 the way
    .macro CM_WAY bit, angle, goal
    mov     r9,r0
    tst     #\bit,r0
    bt      1f
    mov.l   @(20,r8),r1
    mov.w   @r1,r10
    mov     #\angle,r0
    shll8   r0
    add     r0,r10
    exts.w  r10,r10
    mov.l   @r8,r4
    mov     r10,r5
    mov.l   @(24,r8),r6
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
    mov.l   @(28,r8),r1
    cmp/ge  r1,r0
    bf      1f
    mov.l   @(\goal,r8),r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
    mov.l   @(36,r8),r1
    bra     cm_fall
    mov.w   r10,@r1
1:
    .endm
    .text
    .align 2
    .global _dc_lara_compress
_dc_lara_compress:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r1
    mov.l   @r1,r1
    mov.l   @(8,r8),r2
    cmp/eq  r2,r1
    bt      cm_fall
    mov.l   @(12,r8),r1
    mov.l   @r1,r9
    CM_WAY  1,0,40                  ! forward
    CM_WAY  4,-64,44                ! left
    CM_WAY  8,64,48                 ! right
    CM_WAY  2,-128,52               ! back
    mov     r9,r0                   ! a responsive roll
    shlr8   r0
    tst     #0x10,r0
    bt      cm_fall
    mov.l   @(56,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      cm_fall
    JP      64,r4
    mov.l   @(60,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      cm_fall
    JP      68,r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
cm_fall:
    JP      72,r1                   ! falling fast
    mov.w   @r1,r1
    JP      76,r2
    cmp/gt  r2,r1
    bf      cm_out
    JP      80,r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
cm_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_forward_jump(const uint32_t *c);   M_ForwardJump
! Jumping forward: a dive or reach asked for undone; in the air (not dying,
! stopping or running): a reach (action, no guns), a twist (with jump
! twists, roll or back), a swan dive (slow, no guns), the fast fall; she
! turns a little.
! c: 0 &goal_anim_state  4 LS(SWAN_DIVE)  8 LS(REACH)  12 LS(JUMP_FORWARD)
! 16 LS(DEATH)  20 LS(STOP)  24 LS(RUN)  28 &g_Input  32 &gun_status
! 36 LGS_ARMLESS  40 &enable_jump_twists  44 LS(TWIST)  48 &fall_speed
! 52 the fast fall  56 LS(FAST_FALL)  60 &turn_rate  64 LARA_TURN_RATE
! 68 the jump's turn
! r3 &goal  r5 the goal  r6 the input  r7 armless
    .text
    .align 2
    .global _dc_lara_forward_jump
_dc_lara_forward_jump:
    mov.l   @r4,r3
    mov.w   @r3,r5
    mov.l   @(4,r4),r1              ! a dive or reach undone
    cmp/eq  r1,r5
    bt      1f
    mov.l   @(8,r4),r1
    cmp/eq  r1,r5
    bf      2f
1:  mov.l   @(12,r4),r5
2:  mov.l   @(28,r4),r1
    mov.l   @r1,r6
    mov.l   @(32,r4),r1             ! no guns
    mov.l   @r1,r1
    mov.l   @(36,r4),r2
    cmp/eq  r2,r1
    movt    r7
    mov.l   @(16,r4),r1             ! in the air
    cmp/eq  r1,r5
    bt      fj_turn
    mov.l   @(20,r4),r1
    cmp/eq  r1,r5
    bt      fj_turn
    mov.l   @(24,r4),r1
    cmp/eq  r1,r5
    bt      fj_turn
    mov     r6,r0                   ! a reach
    shlr8   r0
    tst     #2,r0
    bt      3f
    tst     r7,r7
    bt      3f
    mov.l   @(8,r4),r5
3:  mov.l   @(40,r4),r1             ! a twist
    mov.b   @r1,r0
    tst     r0,r0
    bt      4f
    mov     r6,r0
    tst     #2,r0
    bf      5f
    shlr8   r0
    tst     #0x10,r0
    bt      4f
5:  mov.l   @(44,r4),r5
4:  mov     r6,r0                   ! a swan dive
    tst     #64,r0
    bt      6f
    tst     r7,r7
    bt      6f
    mov.l   @(4,r4),r5
6:  mov.l   @(48,r4),r1             ! the fast fall
    mov.w   @r1,r1
    mov.l   @(52,r4),r2
    cmp/gt  r2,r1
    bf      fj_turn
    mov.l   @(56,r4),r5
fj_turn:
    mov.w   r5,@r3
    mov.l   @(60,r4),r3             ! she turns
    mov.w   @r3,r1
    mov     #64,r0
    mov.l   @(r0,r4),r2
    mov     #68,r0
    mov.l   @(r0,r4),r7
    mov     r6,r0
    tst     #4,r0
    bt      7f
    sub     r2,r1
    neg     r7,r7
    cmp/gt  r1,r7
    bf      8f
    bra     8f
    mov     r7,r1
7:  tst     #8,r0
    bt      9f
    add     r2,r1
    cmp/gt  r7,r1
    bf      8f
    mov     r7,r1
8:  mov.w   r1,@r3
9:  rts
    nop

! void dc_lara_back_jump(const uint32_t *c);   M_BackJump
! Jumping back: the camera round (not from a hang); the fast fall; a run
! asked for: a stop; a twist (with jump twists, forward or roll).
! c: 0 item  4 Item_TestAnimEqual  8 LA(HANG_TO_JUMP_BACK)  12 &target_angle
! 16 the camera's angle  20 &fall_speed  24 the fast fall  28 &goal
! 32 LS(FAST_FALL)  36 LS(RUN)  40 LS(STOP)  44 &enable_jump_twists
! 48 &g_Input  52 LS(TWIST)
    .text
    .align 2
    .global _dc_lara_back_jump
_dc_lara_back_jump:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r4
    mov.l   @(8,r8),r5
    mov.l   @(4,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      1f
    mov.l   @(16,r8),r2
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
1:  mov.l   @(28,r8),r3
    mov.l   @(20,r8),r1
    mov.w   @r1,r1
    mov.l   @(24,r8),r2
    cmp/gt  r2,r1
    bf      2f
    mov.l   @(32,r8),r2
    bra     bj_out
    mov.w   r2,@r3
2:  mov.w   @r3,r1
    mov.l   @(36,r8),r2
    cmp/eq  r2,r1
    bf      3f
    mov.l   @(40,r8),r2
    bra     bj_out
    mov.w   r2,@r3
3:  mov.l   @(44,r8),r2
    mov.b   @r2,r0
    tst     r0,r0
    bt      bj_out
    mov.l   @(48,r8),r2
    mov.l   @r2,r0
    tst     #1,r0
    bf      4f
    shlr8   r0
    tst     #0x10,r0
    bt      bj_out
4:  mov.l   @(40,r8),r2
    cmp/eq  r2,r1
    bt      bj_out
    mov.l   @(52,r8),r2
    mov.w   r2,@r3
bj_out:
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_lara_side_jump(const uint32_t *c);   M_SideJump
! Jumping aside: the fast fall; a twist (with jump twists, the other way
! held, not stopping).
! c: 0 &fall_speed  4 the fast fall  8 &goal  12 LS(FAST_FALL)
! 16 &current_anim_state  20 LS(JUMP_LEFT)  24 &g_Input
! 28 &enable_jump_twists  32 LS(STOP)  36 LS(TWIST)
    .text
    .align 2
    .global _dc_lara_side_jump
_dc_lara_side_jump:
    mov.l   @(8,r4),r3
    mov.l   @r4,r1
    mov.w   @r1,r1
    mov.l   @(4,r4),r2
    cmp/gt  r2,r1
    bf      1f
    mov.l   @(12,r4),r2
    rts
    mov.w   r2,@r3
1:  mov.l   @(16,r4),r1             ! the other way
    mov.w   @r1,r1
    mov.l   @(20,r4),r2
    cmp/eq  r2,r1
    mov.l   @(24,r4),r1
    mov.l   @r1,r0
    bf      2f
    shlr    r0                      ! left: right held (8 to 4)
2:  tst     #4,r0
    bt      3f
    mov.l   @(28,r4),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      3f
    mov.w   @r3,r1
    mov.l   @(32,r4),r2
    cmp/eq  r2,r1
    bt      3f
    mov.l   @(36,r4),r2
    mov.w   r2,@r3
3:  rts
    nop

! void dc_lara_fall_back(const uint32_t *c);   M_FallBack
! Falling back: the fast fall; a reach (action, no guns).
! c: 0 &fall_speed  4 the fast fall  8 &goal  12 LS(FAST_FALL)  16 &g_Input
! 20 &gun_status  24 LGS_ARMLESS  28 LS(REACH)
    .text
    .align 2
    .global _dc_lara_fall_back
_dc_lara_fall_back:
    mov.l   @(8,r4),r3
    mov.l   @r4,r1
    mov.w   @r1,r1
    mov.l   @(4,r4),r2
    cmp/gt  r2,r1
    bf      1f
    mov.l   @(12,r4),r2
    rts
    mov.w   r2,@r3
1:  mov.l   @(16,r4),r1
    mov.l   @r1,r0
    shlr8   r0
    tst     #2,r0
    bt      2f
    mov.l   @(20,r4),r1
    mov.l   @r1,r1
    mov.l   @(24,r4),r2
    cmp/eq  r2,r1
    bf      2f
    mov.l   @(28,r4),r2
    mov.w   r2,@r3
2:  rts
    nop

! void dc_lara_fast_check(const uint32_t *c);
! M_Reach, M_UpJump, M_SwanDive, M_Zipline: the camera's angle (when given),
! the hit and push flags (when given), and past a speed, a state (not when
! the goal is the one to keep).
! c: 0 &target_angle or 0  4 the angle  8 the flags or 0  12 the flags to
! clear  16 the flags to set  20 &fall_speed or 0  24 the speed  28 &goal
! 32 the goal kept or -32768 (none)  36 the state
    .text
    .align 2
    .global _dc_lara_fast_check
_dc_lara_fast_check:
    mov.l   @r4,r1                  ! the camera
    tst     r1,r1
    bt      1f
    mov.l   @(4,r4),r2
    mov.w   r2,@r1
1:  mov.l   @(8,r4),r1              ! the flags
    tst     r1,r1
    bt      2f
    mov.w   @r1,r0
    mov.l   @(12,r4),r2
    not     r2,r2
    and     r2,r0
    mov.l   @(16,r4),r2
    or      r2,r0
    mov.w   r0,@r1
2:  mov.l   @(20,r4),r1             ! past a speed
    tst     r1,r1
    bt      3f
    mov.w   @r1,r1
    mov.l   @(24,r4),r2
    cmp/gt  r2,r1
    bf      3f
    mov.l   @(28,r4),r3
    mov.w   @r3,r1
    mov.l   @(32,r4),r2
    cmp/eq  r2,r1
    bt      3f
    mov.l   @(36,r4),r2
    mov.w   r2,@r3
3:  rts
    nop

! int32_t dc_lara_slow95(int32_t speed);   M_FastDive, M_FastFall
! speed * 95 / 100, toward zero.
    .text
    .align 2
    .global _dc_lara_slow95
_dc_lara_slow95:
    mov     #95,r1
    mul.l   r1,r4
    sts     macl,r4
    mov.l   .Lsw_m100,r1
    dmuls.l r1,r4
    sts     mach,r0
    shar    r0
    shar    r0
    shar    r0
    shar    r0
    shar    r0
    shll    r4                      ! + 1 when negative
    movt    r1
    rts
    add     r1,r0
    .align 2
.Lsw_m100:
    .long   0x51eb851f

! void dc_lara_fast_dive(const uint32_t *c);   M_FastDive
! Diving fast: a twist (with jump twists, roll held); no hit, pushed;
! slowing.
! c: 0 &enable_jump_twists  4 &g_Input  8 &goal  12 LS(FAST_DIVE)
! 16 LS(TWIST)  20 the flags  24 &speed
    .text
    .align 2
    .global _dc_lara_fast_dive
_dc_lara_fast_dive:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      1f
    mov.l   @(4,r8),r1
    mov.l   @r1,r0
    shlr8   r0
    tst     #0x10,r0
    bt      1f
    mov.l   @(8,r8),r3
    mov.w   @r3,r1
    mov.l   @(12,r8),r2
    cmp/eq  r2,r1
    bf      1f
    mov.l   @(16,r8),r2
    mov.w   r2,@r3
1:  mov.l   @(20,r8),r1             ! no hit, pushed
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    or      #8,r0
    mov.w   r0,@r1
    mov.l   @(24,r8),r1             ! slowing
    mov.w   @r1,r4
    bsr     _dc_lara_slow95
    nop
    mov.l   @(24,r8),r1
    mov.w   r0,@r1
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_lara_fast_fall(const uint32_t *c);   M_FastFall
! Falling fast: slowing; a scream at the speed (TR1: from it on), but
! invulnerable; down a pole: the hands free at the end.
! c: 0 item  4 &speed  8 the version  12 &fall_speed  16 the scream's speed
! 20 &enable_invulnerability  24 Sound_Effect  28 SFX_LARA_FALL  32 &pos
! 36 SPM_NORMAL  40 Item_TestAnimEqual  44 LA(POLE_FALL)
! 48 Item_TestFrameEqual  52 &gun_status  56 LGS_ARMLESS
    .text
    .align 2
    .global _dc_lara_fast_fall
_dc_lara_fast_fall:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r1              ! slowing
    mov.w   @r1,r4
    bsr     _dc_lara_slow95
    nop
    mov.l   @(4,r8),r1
    mov.w   r0,@r1
    mov.l   @(12,r8),r1             ! a scream
    mov.w   @r1,r1
    mov.l   @(16,r8),r2
    mov.l   @(8,r8),r0
    cmp/eq  #1,r0
    bf      1f
    cmp/ge  r2,r1
    bra     2f
    nop
1:  cmp/eq  r2,r1
2:  bf      3f
    mov.l   @(20,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      3f
    mov.l   @(28,r8),r4
    mov.l   @(32,r8),r5
    mov.l   @(36,r8),r6
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
3:  mov.l   @r8,r4                  ! down a pole
    mov.l   @(44,r8),r5
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      4f
    mov.l   @r8,r4
    mov     #-2,r5
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      4f
    mov.l   @(56,r8),r2
    mov.l   @(52,r8),r1
    mov.l   r2,@r1
4:  lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_lara_neutral_roll(const uint32_t *c);   M_NeutralJumpRoll
! The roll in a neutral jump: no hit; jump and roll: responsive; a jump:
! crouched to jump; a roll; else (a splash at its frame when wading) she
! stops.
! c: 0 item  4 the flags  8 &g_Input  12 &goal  16 LS(RESPONSIVE)
! 20 LS(COMPRESS)  24 LS(ROLL)  28 Item_TestFrameEqual  32 the splash's frame
! 36 Lara_Col_WadeSplash  40 LS(STOP)
    .text
    .align 2
    .global _dc_lara_neutral_roll
_dc_lara_neutral_roll:
    mov.l   r8,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r1              ! no hit
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    mov.w   r0,@r1
    mov.l   @(8,r8),r1
    mov.l   @r1,r0
    shlr8   r0
    and     #0x11,r0                ! jump 1, roll 16
    cmp/eq  #0x11,r0
    bf      1f
    bra     nr_goal
    mov.l   @(16,r8),r2
1:  cmp/eq  #1,r0
    bf      2f
    bra     nr_goal
    mov.l   @(20,r8),r2
2:  cmp/eq  #0x10,r0
    bf      3f
    bra     nr_goal
    mov.l   @(24,r8),r2
3:  mov.l   @r8,r4
    mov.l   @(32,r8),r5
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      4f
    mov.l   @r8,r4
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
4:  mov.l   @(40,r8),r2
nr_goal:
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
    lds.l   @r15+,pr
    rts
    mov.l   @r15+,r8

! void dc_lara_col_fwd_jump(const uint32_t *c);   lara/col/jump.c M_ForwardJump
! Jumping forward into the world: the slide's sound stopped at the start;
! her way (backwards when flying back, but in TR1's walls); her collision
! (no step limit, a jump's ceiling); a monkey grab; deflected off edges (not
! out of a hang); on landing (not above an abyss) she runs, stops or lands
! badly, on the ground, at the floor, stopped, and the next frame on (but
! against a wall, the wall glitch fixed).
! c: 0 item  4 coll  8 Item_TestAnimEqual  12 LA(JUMP_FORWARD_START)
! 16 Lara_StopSlidingSFX  20 &speed  24 &wall_glitch_mode  28 WALL_GLITCH_TR1
! 32 &move_angle  36 &rot.y  40 NO_BAD_POS  44 -STEPUP_HEIGHT
! 48 the jump's ceiling  52 Lara_Col_GetInfo  56 grab(item, coll)
! 60 LA(HANG_TO_JUMP_BACK_CONTINUE)  64 Lara_Col_DeflectEdgeJump
! 68 &fall_speed  72 abyss(item, coll)  76 Lara_Col_LandedBad  80 LANDED_OK
! 84 LANDED_BAD  88 &water_status  92 LWS_WADE  96 &g_Input
! 100 &goal_anim_state  104 LS(RUN)  108 LS(STOP)  112 bad_state(item)
! 116 &gravity  120 Lara_Col_AlignToFloor  124 WALL_GLITCH_FIXED
! 128 COLL_FRONT  132 Lara_Animate
! r8 c  r9 item  r10 coll
    .macro FJ off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro FJ_CALL off
    FJ      \off,r0
    jsr     @r0
    nop
    .endm
    .macro FJ_BACK                   ! T: flying back, but in TR1's walls
    mov.l   @(20,r8),r1
    mov.w   @r1,r1
    cmp/pz  r1
    bt      91f
    mov.l   @(24,r8),r1
    mov.l   @r1,r1
    mov.l   @(28,r8),r2
    cmp/eq  r2,r1
    bra     92f
    movt    r0
91: mov     #1,r0
92: tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_fwd_jump
_dc_lara_col_fwd_jump:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     r9,r4                   ! the slide's sound stopped
    mov.l   @(12,r8),r5
    FJ_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bt      1f
    FJ_CALL 16
1:  FJ_BACK                         ! her way
    mov.l   @(36,r8),r1
    mov.w   @r1,r2
    bf      2f
    mov     #-128,r0
    shll8   r0
    add     r0,r2
2:  mov.l   @(32,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! her collision
    add     #76,r2
    mov.l   @(40,r8),r1
    mov.l   r1,@r2
    mov.l   @(44,r8),r1
    mov.l   r1,@(4,r2)
    mov.l   @(48,r8),r1
    mov.l   r1,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    FJ_CALL 52
    mov     r9,r4                   ! a monkey grab
    mov     r10,r5
    FJ_CALL 56
    extu.b  r0,r0
    tst     r0,r0
    bf      fj_out
    mov     r9,r4                   ! off edges, not out of a hang
    FJ      60,r5
    FJ_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bf      3f
    mov     r9,r4
    mov     r10,r5
    FJ_CALL 64
3:  FJ_BACK                         ! her way again
    bf      4f
    mov.l   @(36,r8),r1
    mov.w   @r1,r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
4:  mov.l   @r10,r1                 ! landing
    cmp/pl  r1
    bt      fj_out
    FJ      68,r1
    mov.w   @r1,r1
    cmp/pl  r1
    bf      fj_out
    mov     r9,r4
    mov     r10,r5
    FJ_CALL 72
    extu.b  r0,r0
    tst     r0,r0
    bf      fj_out
    mov     r9,r4
    FJ_CALL 76
    mov     r0,r3
    FJ      80,r1
    cmp/eq  r1,r3
    bf      5f
    FJ      88,r1                   ! well: she runs or stops
    mov.l   @r1,r1
    FJ      92,r2
    cmp/eq  r2,r1
    bt      6f
    FJ      96,r1
    mov.l   @r1,r0
    tst     #1,r0
    bt      6f
    tst     #64,r0
    bf      6f
    FJ      104,r2
    bra     fj_goal
    nop
6:  FJ      108,r2
    bra     fj_goal
    nop
5:  FJ      84,r1                   ! badly
    cmp/eq  r1,r3
    bf      fj_land
    mov     r9,r4
    FJ_CALL 112
    mov     r0,r2
fj_goal:
    FJ      100,r1
    mov.w   r2,@r1
fj_land:
    FJ      116,r1                  ! on the ground, at the floor
    mov     #0,r0
    mov.b   r0,@r1
    FJ      68,r1
    mov     #0,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    FJ_CALL 120
    mov     #0,r0                   ! stopped
    mov.l   @(20,r8),r1
    mov.w   r0,@r1
    mov.l   @(24,r8),r1             ! the next frame on
    mov.l   @r1,r1
    FJ      124,r2
    cmp/eq  r2,r1
    bf      7f
    mov.l   @(20,r10),r1            ! side_front.type
    FJ      128,r2
    cmp/eq  r2,r1
    bt      fj_out
7:  mov     r9,r4
    FJ_CALL 132
fj_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_air(const uint32_t *c);   lara/col/jump.c M_SideBackJump,
! M_FallBack, M_SwanDive, M_FastDive, M_FastFall
! In the air into the world: (aside or back: the slide's sound stopped at
! its start, her way by the jump, none for another state); her way; (the
! fast fall: gravity on); her collision (no step limit, a jump's ceiling);
! off edges; on landing (falling, not above an abyss): by the mode, she
! stops or lands badly (0), stops (1), dies diving too fast (2), or lands
! from the fall, its scream stopped (3); on the ground, at the floor.
! c: 0 item  4 coll  8 the mode  12 &move_angle  16 &rot.y  20 her way
! 24 aside or back  28 LS(JUMP_BACK)  32 LS(JUMP_RIGHT)  36 LS(JUMP_LEFT)
! 40 &gravity  44 gravity on first  48 NO_BAD_POS  52 -STEPUP_HEIGHT
! 56 the jump's ceiling  60 Lara_Col_GetInfo  64 the edges(item, coll)
! 68 only falling  72 &fall_speed  76 abyss(item, coll)
! 80 Lara_Col_LandedBad  84 LANDED_OK  88 LANDED_BAD  92 &goal_anim_state
! 96 LS(STOP)  100 bad_state(item)  104 LS(DEATH)  108 &enable_invulnerability
! 112 the deadly dive  116 &current_anim_state  120 Item_SwitchToAnim
! 124 LA(FREEFALL_LAND)  128 Sound_StopEffect  132 SFX_LARA_FALL
! 136 Lara_Col_AlignToFloor  140 Item_TestAnimEqual  144 LA(JUMP_BACK_START)
! 148 Lara_StopSlidingSFX  152 &current (aside or back)
! r8 c  r9 item  r10 coll  r11 her way
    .macro AR off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro AR_CALL off
    AR      \off,r0
    jsr     @r0
    nop
    .endm
    .macro AR_GOAL off
    AR      \off,r2
    AR      92,r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_air
_dc_lara_col_air:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(20,r8),r11
    mov.l   @(24,r8),r0             ! aside or back
    tst     r0,r0
    bt      ar_way
    mov     r9,r4
    AR      144,r5
    AR_CALL 140
    extu.b  r0,r0
    tst     r0,r0
    bt      1f
    AR_CALL 148
1:  AR      152,r1                  ! the way by the jump
    mov.w   @r1,r1
    mov     #-128,r11
    shll8   r11                     ! back: 180
    mov.l   @(28,r8),r2
    cmp/eq  r2,r1
    bt      ar_way
    mov     #64,r11
    shll8   r11                     ! right: 90
    mov.l   @(32,r8),r2
    cmp/eq  r2,r1
    bt      ar_way
    mov     #-64,r11
    shll8   r11                     ! left: -90
    mov.l   @(36,r8),r2
    cmp/eq  r2,r1
    bt      ar_way
    bra     ar_out                  ! another state: nothing
    nop
ar_way:
    mov.l   @(8,r8),r0              ! her way (the fast fall keeps it)
    cmp/eq  #3,r0
    bt      1f
    mov.l   @(16,r8),r1
    mov.w   @r1,r0
    add     r11,r0
    mov.l   @(12,r8),r1
    mov.w   r0,@r1
1:
    mov.l   @(44,r8),r0             ! gravity on first
    tst     r0,r0
    bt      2f
    mov     #1,r0
    mov.l   @(40,r8),r1
    mov.b   r0,@r1
2:  mov     r10,r2                  ! her collision
    add     #76,r2
    mov.l   @(48,r8),r1
    mov.l   r1,@r2
    mov.l   @(52,r8),r1
    mov.l   r1,@(4,r2)
    mov.l   @(56,r8),r1
    mov.l   r1,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    AR_CALL 60
    mov     r9,r4                   ! off edges
    mov     r10,r5
    AR_CALL 64
    mov.l   @r10,r1                 ! landing
    cmp/pl  r1
    bt      ar_out
    AR      68,r0
    tst     r0,r0
    bt      3f
    AR      72,r1
    mov.w   @r1,r1
    cmp/pl  r1
    bf      ar_out
3:  mov     r9,r4
    mov     r10,r5
    AR_CALL 76
    extu.b  r0,r0
    tst     r0,r0
    bf      ar_out
    mov.l   @(8,r8),r0              ! by the mode
    cmp/eq  #1,r0
    bt      ar_stop
    cmp/eq  #2,r0
    bt      ar_dive
    mov     r9,r4                   ! 0 and 3: how she landed
    AR_CALL 80
    mov     r0,r3
    mov.l   @(8,r8),r0
    cmp/eq  #3,r0
    bt      ar_fall
    AR      84,r1
    cmp/eq  r1,r3
    bt      ar_stop
    AR      88,r1
    cmp/eq  r1,r3
    bf      ar_ground
    mov     r9,r4
    AR_CALL 100
    mov     r0,r2
    AR      92,r1
    bra     ar_ground
    mov.w   r2,@r1
ar_fall:
    AR      84,r1
    cmp/eq  r1,r3
    bf      4f
    AR_GOAL 96                      ! landed from the fall
    AR      96,r2
    AR      116,r1
    mov.w   r2,@r1
    mov     r9,r4
    AR      124,r5
    mov     #0,r6
    AR_CALL 120
    bra     5f
    nop
4:  AR      88,r1
    cmp/eq  r1,r3
    bf      5f
    AR_GOAL 104
5:  AR      132,r4                  ! its scream stopped
    AR_CALL 128
    bra     ar_ground
    nop
ar_dive:
    AR      72,r1                   ! too fast: she dies
    mov.w   @r1,r1
    AR      112,r2
    cmp/gt  r2,r1
    bf      ar_stop
    AR      108,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      ar_stop
    AR_GOAL 104
    bra     ar_ground
    nop
ar_stop:
    AR_GOAL 96
ar_ground:
    mov     #0,r0                   ! on the ground, at the floor
    mov.l   @(40,r8),r1
    mov.b   r0,@r1
    AR      72,r1
    mov     #0,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    AR_CALL 136
ar_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_crouch_jump(const uint32_t *c);
! lara/col/jump.c M_Compress (mode 0), M_NeutralJumpRoll (mode 1)
! Crouched to jump, or rolling in a neutral jump: on the ground, any step;
! (crouched: a fall, with the fix); a ceiling too low: she stands back where
! she was; else (crouched, from TR2: a small step taken; rolling: at the
! floor, but too far below).
! c: 0 item  4 coll  8 the mode  12 &gravity  16 &fall_speed  20 NO_BAD_POS
! 24 NO_BAD_NEG  28 Lara_Col_GetInfo  32 &fix_falling_glitch
! 36 Lara_Col_Fallen  40 Item_SwitchToAnim  44 LA(STAND_STILL)
! 48 &goal_anim_state  52 &current_anim_state  56 LS(STOP)  60 &speed
! 64 &pos  68 the version  72 Lara_Col_AlignToFloor  76 STEPUP_HEIGHT
! COLL_INFO: 0 side_mid.floor  4 side_mid.ceiling  100 old_pos
! r8 c  r9 item  r10 coll
    .text
    .align 2
    .global _dc_lara_col_crouch_jump
_dc_lara_col_crouch_jump:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #0,r0                   ! on the ground
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov     r10,r2                  ! any step
    add     #76,r2
    mov.l   @(20,r8),r1
    mov.l   r1,@r2
    mov.l   @(24,r8),r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    mov.l   @(8,r8),r0              ! crouched: a fall, with the fix
    tst     r0,r0
    bf      1f
    mov.l   @(32,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      1f
    mov     r9,r4
    mov     r10,r5
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      cg_out
1:  mov.l   @(4,r10),r1             ! a ceiling too low
    mov     #-100,r2
    cmp/gt  r2,r1
    bf      cg_open
    mov     r9,r4
    mov.l   @(44,r8),r5
    mov     #0,r6
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    mov.l   @(56,r8),r2
    mov.l   @(48,r8),r1
    mov.w   r2,@r1
    mov.l   @(52,r8),r1
    mov.w   r2,@r1
    mov     #0,r0
    mov.l   @(8,r8),r1              ! crouched: on the ground, unmoving
    tst     r1,r1
    bf      2f
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
2:  mov.l   @(60,r8),r1
    mov.w   r0,@r1
    mov     #64,r0
    mov.l   @(r0,r8),r1             ! back where she was
    mov     r10,r2
    add     #100,r2
    mov.l   @r2,r0
    mov.l   r0,@r1
    mov.l   @(4,r2),r0
    mov.l   r0,@(4,r1)
    mov.l   @(8,r2),r0
    mov.l   r0,@(8,r1)
    mov.l   @(8,r8),r0              ! rolling: done
    tst     r0,r0
    bf      cg_out
    bra     cg_step
    nop
cg_open:
    mov.l   @(8,r8),r0
    tst     r0,r0
    bt      cg_step
    mov.l   @r10,r1                 ! rolling: at the floor, not too far
    mov     #76,r0
    mov.l   @(r0,r8),r2
    cmp/gt  r2,r1
    bt      cg_out
    mov     r9,r4
    mov     r10,r5
    mov     #72,r0
    mov.l   @(r0,r8),r0
    jsr     @r0
    nop
    bra     cg_out
    nop
cg_step:
    mov     #68,r0
    mov.l   @(r0,r8),r1             ! crouched, from TR2: a small step
    mov     #2,r2
    cmp/ge  r2,r1
    bf      cg_out
    mov.l   @r10,r1
    mov     #-128,r2
    shll    r2                      ! -256
    cmp/gt  r2,r1
    bf      cg_out
    neg     r2,r2
    cmp/ge  r2,r1
    bt      cg_out
    mov     #64,r0
    mov.l   @(r0,r8),r2
    mov.l   @(4,r2),r0
    add     r1,r0
    mov.l   r0,@(4,r2)
cg_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_up_jump(const uint32_t *c);   lara/col/jump.c M_UpJump
! Jumping up into the world: dead, she stops; her way and her collision
! (facing back when leaning back); a hang above; the walls (fixed: shifted
! out, and a ceiling or clamp sends her down; else slid along); leaning
! (with it): stopped against a wall, else nudged forward or back while
! rising; on landing: she stops or dies, on the ground, at the floor.
! c: 0 item  4 coll  8 &hit_points  12 &goal_anim_state  16 LS(STOP)
! 20 &move_angle  24 &rot.y  28 NO_BAD_POS  32 -STEPUP_HEIGHT
! 36 the jump's ceiling  40 &enable_lean_jumping  44 &speed  48 info(item, coll)
! 52 hang_up(item, coll)  56 &wall_glitch_mode  60 WALL_GLITCH_FIXED
! 64 Lara_Col_Shift  68 &fall_speed  72 slide_edge(item, coll)  76 &g_Input
! 80 abyss(item, coll)  84 Lara_Col_LandedBad  88 LANDED_OK  92 LANDED_BAD
! 96 LS(DEATH)  100 &gravity  104 Lara_Col_AlignToFloor  108 &coll->facing
! 112 &coll->coll_type
! r8 c  r9 item  r10 coll
    .macro UJ off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro UJ_CALL off
    UJ      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_col_up_jump
_dc_lara_col_up_jump:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r1              ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    mov.l   @(16,r8),r2
    mov.l   @(12,r8),r1
    bra     uj_out
    mov.w   r2,@r1
1:  mov.l   @(24,r8),r1             ! her way
    mov.w   @r1,r3
    mov.l   @(20,r8),r1
    mov.w   r3,@r1
    mov     r10,r2                  ! her collision
    add     #76,r2
    mov.l   @(28,r8),r1
    mov.l   r1,@r2
    mov.l   @(32,r8),r1
    mov.l   r1,@(4,r2)
    mov.l   @(36,r8),r1
    mov.l   r1,@(8,r2)
    mov.l   @(40,r8),r1             ! leaning back: facing back
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    mov.l   @(44,r8),r1
    mov.w   @r1,r1
    cmp/pz  r1
    bt      2f
    mov     #-128,r0
    shll8   r0
    add     r0,r3
2:  UJ      108,r1
    mov.w   r3,@r1
    mov     r9,r4
    mov     r10,r5
    UJ_CALL 48
    mov     r9,r4                   ! a hang above
    mov     r10,r5
    UJ_CALL 52
    extu.b  r0,r0
    tst     r0,r0
    bf      uj_out
    mov.l   @(56,r8),r1             ! the walls
    mov.l   @r1,r1
    mov.l   @(60,r8),r2
    cmp/eq  r2,r1
    bf      3f
    mov     r10,r4                  ! fixed: shifted out
    UJ_CALL 64
    UJ      112,r1
    mov.w   @r1,r0
    tst     #0x38,r0                ! a clamp or a ceiling: down
    bt      4f
    mov     #1,r2
    UJ      68,r1
    bra     4f
    mov.w   r2,@r1
3:  mov     r9,r4
    mov     r10,r5
    UJ_CALL 72
4:  mov.l   @(40,r8),r1             ! leaning
    mov.b   @r1,r0
    tst     r0,r0
    bt      uj_land
    mov.l   @(44,r8),r3
    mov.w   @r3,r2                  ! the speed
    UJ      112,r1
    mov.w   @r1,r0
    tst     r0,r0
    bt      5f
    mov     #2,r1                   ! against a wall
    cmp/pl  r2
    bt      6f
    mov     #-2,r1
6:  bra     uj_land
    mov.w   r1,@r3
5:  UJ      68,r1                   ! rising
    mov.w   @r1,r1
    mov     #-70,r0
    cmp/ge  r0,r1
    bt      uj_land
    UJ      76,r1
    mov.l   @r1,r0
    tst     #1,r0
    bt      7f
    mov     #5,r1                   ! forward
    cmp/ge  r1,r2
    bt      7f
    add     #1,r2
    bra     uj_land
    mov.w   r2,@r3
7:  tst     #2,r0
    bt      uj_land
    mov     #-5,r1                  ! back
    cmp/gt  r1,r2
    bf      uj_land
    add     #-2,r2
    mov.w   r2,@r3
uj_land:
    UJ      68,r1                   ! landing
    mov.w   @r1,r1
    cmp/pl  r1
    bf      uj_out
    mov.l   @r10,r1
    cmp/pl  r1
    bt      uj_out
    mov     r9,r4
    mov     r10,r5
    UJ_CALL 80
    extu.b  r0,r0
    tst     r0,r0
    bf      uj_out
    mov     r9,r4
    UJ_CALL 84
    mov     r0,r3
    UJ      88,r1
    cmp/eq  r1,r3
    bf      8f
    mov.l   @(16,r8),r2
    bra     9f
    nop
8:  UJ      92,r1
    cmp/eq  r1,r3
    bf      uj_ground
    UJ      96,r2
9:  mov.l   @(12,r8),r1
    mov.w   r2,@r1
uj_ground:
    UJ      100,r1
    mov     #0,r0
    mov.b   r0,@r1
    UJ      68,r1
    mov     #0,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    UJ_CALL 104
uj_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_uw(const uint32_t *c);   lara/state/swim.c M_Tread (mode 0),
! M_Swim (1), M_Glide (2)
! Under water: dead, the death; no hit; a roll (with it); (treading: she
! looks); she turns (pitch by forward and back; yaw by turning, TR2's or the
! old way, and leans); then treading: a stroke on jump, slowing to a stop,
! the hands freed; swimming: faster (twice in the cheat), gliding (or a
! responsive cancel) when jump is let go; gliding: a stroke on jump,
! slowing, treading when slow.
! c: 0 item  4 &hit_points  8 &goal_anim_state  12 LS(UW_DEATH)  16 the flags
! 20 &enable_uw_roll  24 &g_Input  28 &current_anim_state  32 LS(WATER_ROLL)
! 36 Item_SwitchToAnim  40 LA(UNDERWATER_ROLL_START)  44 the mode
! 48 &look_mode  52 LOOK_MODE_RESTRICTED  56 Lara_Look_UpDown
! 60 &enable_tr2_swimming  64 &rot.x  68 &rot.y  72 &rot.z  76 &turn_rate
! 80 LS(SWIM)  84 &fall_speed  88 &gun_status  92 LGS_HANDS_BUSY
! 96 LGS_ARMLESS  100 &water_status  104 LWS_CHEAT  108 &enable_tr2_swim_cancel
! 112 Lara_State_IsResponsive  116 LA_UNDERWATER_SWIM_FORWARD
! 120 LS(RESPONSIVE)  124 LS(GLIDE)  128 LS(TREAD)
! r8 c  r9 the input  r10 the mode
    .macro UW off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro UW_GOAL off
    UW      \off,r2
    mov.l   @(8,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_uw
_dc_lara_uw:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(44,r8),r10
    mov.l   @(4,r8),r1              ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    UW_GOAL 12
    bra     uw_out
    nop
1:  mov.l   @(16,r8),r1             ! no hit
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    mov.w   r0,@r1
    mov.l   @(24,r8),r1
    mov.l   @r1,r9
    mov.l   @(20,r8),r1             ! a roll
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    mov     r9,r0
    shlr8   r0
    tst     #0x10,r0
    bt      2f
    mov.l   @(32,r8),r2
    mov.l   @(28,r8),r1
    mov.w   r2,@r1
    mov.l   @r8,r4
    mov.l   @(40,r8),r5
    mov     #0,r6
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    bra     uw_out
    nop
2:  tst     r10,r10                 ! treading: she looks
    bf      3f
    mov.l   @(48,r8),r1
    mov.l   @r1,r1
    mov.l   @(52,r8),r2
    cmp/eq  r2,r1
    bt      3f
    mov     r9,r0
    shlr8   r0
    tst     #0x08,r0
    bt      3f
    mov.l   @(56,r8),r0
    jsr     @r0
    nop
    mov.l   @(24,r8),r1
    mov.l   @r1,r9
3:  UW      64,r3                   ! she turns: the pitch
    mov.w   @r3,r1
    mov     #91,r2
    shll2   r2                      ! 364
    mov     r9,r0
    tst     #1,r0
    bt      4f
    sub     r2,r1
    bra     5f
    mov.w   r1,@r3
4:  tst     #2,r0
    bt      5f
    add     r2,r1
    mov.w   r1,@r3
5:  UW      72,r5                   ! the lean
    mov.w   @r5,r6
    mov.w   .Luw_lean,r7
    mov.l   @(60,r8),r1             ! TR2's turn, or the old one
    mov.b   @r1,r0
    tst     r0,r0
    bt      uw_old
    UW      76,r3
    mov.w   @r3,r1
    mov.w   .Luw_med,r2
    mov     r9,r0
    tst     #4,r0
    bt      6f
    mov.w   .Luw_rate,r4            ! left
    sub     r4,r1
    neg     r2,r2
    cmp/gt  r1,r2
    bf      7f
    mov     r2,r1
7:  mov.w   r1,@r3
    sub     r7,r6
    bra     uw_turned
    mov.w   r6,@r5
6:  tst     #8,r0
    bt      uw_turned
    mov.w   .Luw_rate,r4            ! right
    add     r4,r1
    cmp/gt  r2,r1
    bf      8f
    mov     r2,r1
8:  mov.w   r1,@r3
    add     r7,r6
    bra     uw_turned
    mov.w   r6,@r5
uw_old:
    UW      68,r3
    mov.w   @r3,r1
    mov.w   .Luw_med,r2
    mov     r9,r0
    tst     #4,r0
    bt      9f
    sub     r2,r1
    mov.w   r1,@r3
    sub     r7,r6
    bra     uw_turned
    mov.w   r6,@r5
9:  tst     #8,r0
    bt      uw_turned
    add     r2,r1
    mov.w   r1,@r3
    add     r7,r6
    mov.w   r6,@r5
uw_turned:
    UW      84,r3                   ! the speed
    mov.w   @r3,r1
    mov     r10,r0
    cmp/eq  #1,r0
    bt      uw_swim
    mov     r9,r0                   ! treading, gliding: a stroke on jump
    shlr8   r0
    tst     #1,r0
    bt      10f
    UW_GOAL 80
10: UW      84,r3
    mov.w   @r3,r1
    add     #-6,r1                  ! slowing
    cmp/pz  r1
    bt      11f
    mov     #0,r1
11: mov.w   r1,@r3
    tst     r10,r10
    bf      uw_glide
    UW      88,r3                   ! treading: the hands freed
    mov.l   @r3,r1
    UW      92,r2
    cmp/eq  r2,r1
    bf      uw_out
    UW      96,r2
    bra     uw_out
    mov.l   r2,@r3
uw_glide:
    mov     #127,r2                 ! slow: treading
    add     #6,r2                   ! 133
    cmp/gt  r2,r1
    bt      uw_out
    UW_GOAL 128
    bra     uw_out
    nop
uw_swim:
    add     #8,r1                   ! faster
    mov.w   .Luw_max,r2
    UW      100,r4
    mov.l   @r4,r4
    UW      104,r0
    cmp/eq  r0,r4
    bf      12f
    add     r2,r2
12: cmp/gt  r2,r1
    bf      13f
    mov     r2,r1
13: UW      84,r3
    mov.w   r1,@r3
    mov     r9,r0                   ! jump let go: gliding
    shlr8   r0
    tst     #1,r0
    bf      uw_out
    UW      108,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      14f
    UW      116,r4
    UW      112,r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      14f
    UW_GOAL 120
    bra     uw_out
    nop
14: UW_GOAL 124
uw_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Luw_lean:
    .short  546
.Luw_med:
    .short  1092
.Luw_rate:
    .short  409
.Luw_max:
    .short  200
    .align 2

! void dc_lara_surf(const uint32_t *c);   lara/state/swim.c M_TreadSurface
! (mode 0), M_ForwardSurface (1), M_SideBackSurface (2)
! On the surface: (treading: slowing first); dead, the death; no hit;
! treading: she looks (nothing else), turns, swims the way asked for, and
! held jump dives after a while; swimming forward: no dive, turning,
! treading when forward is let go or on jump; back or aside: no dive,
! turning slowly, treading when its way is let go; both faster, to the
! surface's most.
! c: 0 item  4 the mode  8 &fall_speed  12 &hit_points  16 &goal_anim_state
! 20 LS(UW_DEATH)  24 the flags  28 &g_Input  32 Lara_Look_UpDown  36 &rot.y
! 40 LS(SURF_SWIM)  44 LS(SURF_BACK)  48 LS(SURF_LEFT)  52 LS(SURF_RIGHT)
! 56 &dive_timer  60 LARA_DIVE_WAIT  64 Item_SwitchToAnim  68 LA(ONWATER_DIVE)
! 72 LS(SWIM)  76 &current_anim_state  80 LS(DIVE)  84 &rot.x
! 88 &water_status  92 LWS_UNDERWATER  96 LS(SURF_TREAD)
! r8 c  r9 the input  r10 the mode
    .macro SF off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SF_GOAL off
    SF      \off,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_surf
_dc_lara_surf:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r10
    tst     r10,r10                 ! treading: slowing
    bf      1f
    mov.l   @(8,r8),r3
    mov.w   @r3,r1
    add     #-4,r1
    cmp/pz  r1
    bt      2f
    mov     #0,r1
2:  mov.w   r1,@r3
1:  mov.l   @(12,r8),r1             ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bt      3f
    SF_GOAL 20
    bra     sf_out
    nop
3:  mov.l   @(24,r8),r1             ! no hit
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    mov.w   r0,@r1
    mov.l   @(28,r8),r1
    mov.l   @r1,r9
    tst     r10,r10
    bt      4f
    mov     #0,r0                   ! swimming: no dive
    mov.l   @(56,r8),r1
    mov.w   r0,@r1
    bra     5f
    nop
4:  mov     r9,r0                   ! treading: she looks
    shlr8   r0
    tst     #0x08,r0
    bt      5f
    mov.l   @(32,r8),r0
    jsr     @r0
    nop
    bra     sf_out
    nop
5:  mov.l   @(36,r8),r3             ! she turns
    mov.w   @r3,r1
    mov.w   .Lsf_slow,r2
    mov     r10,r0
    cmp/eq  #2,r0
    bf      6f
    mov.w   .Lsf_turn,r2
6:  mov     r9,r0
    tst     #4,r0
    bt      7f
    sub     r2,r1
    bra     8f
    mov.w   r1,@r3
7:  tst     #8,r0
    bt      8f
    add     r2,r1
    mov.w   r1,@r3
8:  mov     r10,r0
    cmp/eq  #1,r0
    bt      sf_forward
    cmp/eq  #2,r0
    bt      sf_aside
    mov     r9,r0                   ! treading: the way asked for
    tst     #1,r0
    bt      9f
    SF_GOAL 40
    bra     10f
    nop
9:  mov     r9,r0
    tst     #2,r0
    bt      10f
    SF_GOAL 44
10: mov     r9,r0
    tst     #16,r0
    bt      11f
    SF_GOAL 48
    bra     12f
    nop
11: mov     r9,r0
    tst     #32,r0
    bt      12f
    SF_GOAL 52
12: mov.l   @(56,r8),r3             ! held jump: a dive after a while
    mov     r9,r0
    shlr8   r0
    tst     #1,r0
    bf      13f
    mov     #0,r0
    bra     sf_out
    mov.w   r0,@r3
13: mov.w   @r3,r1
    add     #1,r1
    mov.w   r1,@r3
    mov.l   @(60,r8),r2
    cmp/eq  r2,r1
    bf      sf_out
    mov.l   @r8,r4                  ! dives
    SF      68,r5
    mov     #0,r6
    SF      64,r0
    jsr     @r0
    nop
    SF_GOAL 72
    SF      80,r2
    SF      76,r1
    mov.w   r2,@r1
    mov.w   .Lsf_dive,r2
    SF      84,r1
    mov.w   r2,@r1
    mov     #80,r2
    mov.l   @(8,r8),r1
    mov.w   r2,@r1
    SF      92,r2
    SF      88,r1
    bra     sf_out
    mov.l   r2,@r1
sf_forward:
    mov     r9,r0                   ! forward let go, or jump: treading
    tst     #1,r0
    bt      14f
    shlr8   r0
    tst     #1,r0
    bt      sf_faster
14: SF_GOAL 96
    bra     sf_faster
    nop
sf_aside:
    SF      76,r1                   ! its way let go: treading
    mov.w   @r1,r1
    mov     r9,r0
    SF      44,r2
    cmp/eq  r2,r1
    bf      15f
    tst     #2,r0
    bt      16f
    bra     sf_faster
    nop
15: SF      48,r2
    cmp/eq  r2,r1
    bf      17f
    mov     r9,r0
    tst     #16,r0
    bt      16f
    bra     sf_faster
    nop
17: SF      52,r2
    cmp/eq  r2,r1
    bf      sf_faster
    mov     r9,r0
    tst     #32,r0
    bf      sf_faster
16: SF_GOAL 96
sf_faster:
    mov.l   @(8,r8),r3              ! faster, to the most
    mov.w   @r3,r1
    add     #8,r1
    mov     #60,r2
    cmp/gt  r2,r1
    bf      18f
    mov     r2,r1
18: mov.w   r1,@r3
sf_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lsf_slow:
    .short  728
.Lsf_turn:
    .short  364
.Lsf_dive:
    .short  -8190
    .align 2

! void dc_lara_swim_misc(const uint32_t *c);   lara/state/swim.c M_Dive (0),
! M_UWDeath (1), M_WaterOut (2), M_UWTwist (3)
! Diving: forward pitches her down. Dead under water: no hit, no gravity,
! slowing, her pitch back to level. Out of the water: no hit nor push, the
! camera on her. The twist under water: stopped, treading after.
! c: 0 the mode  4 &g_Input  8 &rot.x  12 the flags  16 &gravity
! 20 &fall_speed  24 &g_Camera.flags  28 CF_FOLLOW_CENTRE  32 &goal_anim_state
! 36 LS(TREAD)
    .text
    .align 2
    .global _dc_lara_swim_misc
_dc_lara_swim_misc:
    mov.l   @r4,r0
    cmp/eq  #1,r0
    bt      sm_death
    cmp/eq  #2,r0
    bt      sm_out
    cmp/eq  #3,r0
    bt      sm_twist
    mov.l   @(4,r4),r1              ! diving
    mov.l   @r1,r0
    tst     #1,r0
    bt      1f
    mov.l   @(8,r4),r3
    mov.w   @r3,r1
    mov     #-91,r2
    add     r2,r1
    add     r2,r1                   ! -182
    mov.w   r1,@r3
1:  rts
    nop
sm_death:
    mov.l   @(12,r4),r1             ! no hit
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    mov.w   r0,@r1
    mov     #0,r0                   ! no gravity
    mov.l   @(16,r4),r1
    mov.b   r0,@r1
    mov.l   @(20,r4),r3             ! slowing
    mov.w   @r3,r1
    add     #-8,r1
    cmp/pz  r1
    bt      2f
    mov     #0,r1
2:  mov.w   r1,@r3
    mov.l   @(8,r4),r3              ! level
    mov.w   @r3,r1
    mov     #91,r2
    shll2   r2                      ! 364
    cmp/gt  r2,r1
    bt      3f
    neg     r2,r5
    cmp/ge  r5,r1
    bf      4f
    mov     #0,r1
    rts
    mov.w   r1,@r3
3:  sub     r2,r1
    rts
    mov.w   r1,@r3
4:  add     r2,r1
    rts
    mov.w   r1,@r3
sm_out:
    mov.l   @(12,r4),r1             ! no hit nor push
    mov.w   @r1,r0
    mov     #-25,r2
    and     r2,r0
    mov.w   r0,@r1
    mov.l   @(28,r4),r2             ! the camera on her
    mov.l   @(24,r4),r1
    rts
    mov.l   r2,@r1
sm_twist:
    mov     #0,r0
    mov.l   @(20,r4),r1
    mov.w   r0,@r1
    mov.l   @(36,r4),r2
    mov.l   @(32,r4),r1
    rts
    mov.w   r2,@r1

! void dc_lara_col_swim(const uint32_t *c);   lara/col/swim.c M_Swim
! Under water into the world: her way (backwards past a vertical pitch);
! her height (wading: by her pitch, at least 200, as the step down; else
! the swimmer's); her collision, shifted out; a wall ahead pitches her off
! it (or stops her), a ceiling down, a corner stops her, the sides turn
! her, a clamp puts her back; the floor pitches her up and she keeps above
! it; wading (not flying, not in an extra animation): shallow water.
! c: 0 item  4 coll  8 &rot.x  12 &rot.y  16 &move_angle  20 &coll->facing
! 24 &enable_wading  28 Math_Sin  32 LARA_HEIGHT  36 info(item, coll, height)
! 40 Lara_Col_Shift  44 &coll->coll_type  48 the deflecting pitch
! 52 &fall_speed  56 &pos  60 &coll->old_pos  64 Lara_Col_AlignToFloor
! 68 &water_status  72 LWS_CHEAT  76 &extra_anim  80 depth(item, coll)
! 84 &coll->bad_neg
! r8 c  r9 the height
    .macro CW2 off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .text
    .align 2
    .global _dc_lara_col_swim
_dc_lara_col_swim:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(8,r8),r1              ! her way
    mov.w   @r1,r1
    mov.l   @(12,r8),r2
    mov.w   @r2,r2
    mov     #64,r3
    shll8   r3                      ! 90
    cmp/gt  r3,r1
    bt      1f
    neg     r3,r3
    cmp/ge  r3,r1
    bt      2f
1:  mov     #-128,r3
    shll8   r3
    add     r3,r2
2:  mov.l   @(16,r8),r1
    mov.w   r2,@r1
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    mov.l   @(24,r8),r1             ! her height
    mov.b   @r1,r0
    tst     r0,r0
    bf      3f
    mov     #100,r9
    bra     4f
    shll2   r9                      ! 400
3:  mov.l   @(8,r8),r1
    mov.w   @r1,r4
    mov.l   @(28,r8),r0
    jsr     @r0
    nop
    mov.l   @(32,r8),r1
    mul.l   r1,r0
    sts     macl,r9
    mov     #-14,r1
    shad    r1,r9
    cmp/pz  r9
    bt      5f
    neg     r9,r9
5:  mov     #100,r1
    add     r1,r1                   ! 200
    cmp/ge  r1,r9
    bt      6f
    mov     r1,r9
6:  neg     r9,r1
    CW2     84,r2
    mov.l   r1,@r2
4:  mov.l   @r8,r4                  ! her collision
    mov.l   @(4,r8),r5
    mov     r9,r6
    mov.l   @(36,r8),r0
    jsr     @r0
    nop
    mov.l   @(4,r8),r4
    mov.l   @(40,r8),r0
    jsr     @r0
    nop
    mov.l   @(44,r8),r1             ! what it hit
    mov.w   @r1,r0
    mov.l   @(8,r8),r3
    mov.w   @r3,r1
    mov     #91,r2
    shll2   r2                      ! 364
    cmp/eq  #1,r0
    bf      7f
    mov.l   @(48,r8),r4             ! a wall ahead
    cmp/gt  r4,r1
    bf      8f
    add     r2,r1
    bra     lara_col_swim_cs_floor
    mov.w   r1,@r3
8:  neg     r4,r4
    cmp/gt  r1,r4
    bf      cs_stop
    sub     r2,r1
    bra     lara_col_swim_cs_floor
    mov.w   r1,@r3
7:  cmp/eq  #8,r0
    bf      9f
    mov     #-128,r4                ! a ceiling: down
    shll2   r4
    shll2   r4
    shll2   r4                      ! -8192
    add     #2,r4                   ! -8190
    cmp/ge  r4,r1
    bf      lara_col_swim_cs_floor
    sub     r2,r1
    bra     lara_col_swim_cs_floor
    mov.w   r1,@r3
9:  cmp/eq  #16,r0
    bt      cs_stop
    cmp/eq  #2,r0
    bf      10f
    mov.l   @(12,r8),r3             ! the sides
    mov.w   @r3,r1
    mov.w   .Lcs_5,r2
    add     r2,r1
    bra     lara_col_swim_cs_floor
    mov.w   r1,@r3
10: cmp/eq  #4,r0
    bf      11f
    mov.l   @(12,r8),r3
    mov.w   @r3,r1
    mov.w   .Lcs_5,r2
    sub     r2,r1
    bra     lara_col_swim_cs_floor
    mov.w   r1,@r3
11: cmp/eq  #32,r0
    bf      lara_col_swim_cs_floor
    mov.l   @(60,r8),r2             ! a clamp: back
    mov.l   @(56,r8),r1
    mov.l   @r2,r0
    mov.l   r0,@r1
    mov.l   @(4,r2),r0
    mov.l   r0,@(4,r1)
    mov.l   @(8,r2),r0
    mov.l   r0,@(8,r1)
    mov     #0,r0
    mov.l   @(52,r8),r1
    bra     lara_col_swim_cs_out
    mov.w   r0,@r1
cs_stop:
    mov     #0,r0
    mov.l   @(52,r8),r1
    mov.w   r0,@r1
lara_col_swim_cs_floor:
    mov.l   @(4,r8),r1              ! the floor
    mov.l   @r1,r1
    cmp/pz  r1
    bt      12f
    mov.l   @(8,r8),r3
    mov.w   @r3,r1
    mov     #91,r2
    shll2   r2
    add     r2,r1
    mov.w   r1,@r3
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    CW2     64,r0
    jsr     @r0
    nop
12: mov.l   @(24,r8),r1             ! shallow water
    mov.b   @r1,r0
    tst     r0,r0
    bt      lara_col_swim_cs_out
    CW2     68,r1
    mov.l   @r1,r1
    CW2     72,r2
    cmp/eq  r2,r1
    bt      lara_col_swim_cs_out
    CW2     76,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      lara_col_swim_cs_out
    mov.l   @r8,r4
    mov.l   @(4,r8),r5
    CW2     80,r0
    jsr     @r0
    nop
lara_col_swim_cs_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lcs_5:
    .short  910
    .align 2

! void dc_lara_col_surf(const uint32_t *c);   lara/col/swim.c
! M_ForwardSurface (mode 0), M_SideBackSurface (mode 1)
! On the surface into the world: her way (forward, any step down; or back
! or aside by her state); her collision at the surface (taller wading),
! shifted out; the sides turn her, anything else (or a steep floor above
! her) stops her where she was; the water dropped away: she dives; else
! out of the water (wading: stepped out, and forward climbed out too).
! c: 0 item  4 coll  8 the mode  12 &rot.y  16 &move_angle  20 &coll->bad_neg
! 24 -STEPUP_HEIGHT  28 &current_anim_state  32 LS(SURF_BACK)  36 LS(SURF_LEFT)
! 40 LS(SURF_RIGHT)  44 &coll->facing  48 &enable_wading  52 info(item, coll, h)
! 56 Lara_Col_Shift  60 &coll->coll_type  64 &fall_speed  68 &pos
! 72 &coll->old_pos  76 water(item)  80 LS(DIVE)  84 &goal_anim_state
! 88 LS(SWIM)  92 Item_SwitchToAnim  96 LA(ONWATER_DIVE)  100 &rot.x
! 104 &water_status  108 LWS_UNDERWATER  112 step_out(item, coll)
! 116 climb_out(item, coll)
! COLL_INFO: 0 side_mid.floor  8 side_mid.type
! r8 c  r9 item  r10 coll
    .macro SU off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SU_CALL off
    SU      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_col_surf
_dc_lara_col_surf:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r1             ! her way
    mov.w   @r1,r2
    mov.l   @(8,r8),r0
    tst     r0,r0
    bf      1f
    mov.l   @(24,r8),r1             ! forward: any step down
    mov.l   @(20,r8),r3
    bra     4f
    mov.l   r1,@r3
1:  mov.l   @(28,r8),r1             ! back or aside
    mov.w   @r1,r1
    mov.l   @(32,r8),r3
    cmp/eq  r3,r1
    bf      2f
    mov     #-128,r0
    shll8   r0
    bra     4f
    add     r0,r2
2:  mov.l   @(36,r8),r3
    cmp/eq  r3,r1
    bf      3f
    mov     #-64,r0
    shll8   r0
    bra     4f
    add     r0,r2
3:  mov.l   @(40,r8),r3
    cmp/eq  r3,r1
    bf      4f
    mov     #64,r0
    shll8   r0
    add     r0,r2
4:  mov.l   @(16,r8),r1
    mov.w   r2,@r1
    mov.l   @(44,r8),r1             ! her collision at the surface
    mov.w   r2,@r1
    mov.w   .Lsu_700,r6
    mov.l   @(48,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      5f
    add     #100,r6
5:  mov     r9,r4
    mov     r10,r5
    SU_CALL 52
    mov     r10,r4
    SU_CALL 56
    SU      60,r1                   ! what it hit
    mov.w   @r1,r0
    cmp/eq  #2,r0
    bf      6f
    mov.l   @(12,r8),r3             ! left
    mov.w   @r3,r1
    mov.w   .Lsu_5,r2
    add     r2,r1
    bra     su_water
    mov.w   r1,@r3
6:  cmp/eq  #4,r0
    bf      7f
    mov.l   @(12,r8),r3             ! right
    mov.w   @r3,r1
    mov.w   .Lsu_5,r2
    sub     r2,r1
    bra     su_water
    mov.w   r1,@r3
7:  tst     r0,r0                   ! anything else, a steep floor above
    bf      su_back
    mov.l   @r10,r1
    cmp/pz  r1
    bt      su_water
    mov.l   @(8,r10),r0
    cmp/eq  #2,r0
    bt      su_back
    cmp/eq  #3,r0
    bf      su_water
su_back:
    SU      64,r1
    mov     #0,r0
    mov.w   r0,@r1
    SU      72,r2
    SU      68,r1
    mov.l   @r2,r0
    mov.l   r0,@r1
    mov.l   @(4,r2),r0
    mov.l   r0,@(4,r1)
    mov.l   @(8,r2),r0
    mov.l   r0,@(8,r1)
su_water:
    mov     r9,r4                   ! the water dropped away: she dives
    SU_CALL 76
    mov     r0,r3
    SU      68,r1
    mov.l   @(4,r1),r1
    sub     r1,r3
    mov     #-100,r1
    cmp/gt  r1,r3
    bt      su_out_water
    SU      80,r2
    mov.l   @(28,r8),r1
    mov.w   r2,@r1
    SU      88,r2
    SU      84,r1
    mov.w   r2,@r1
    mov     r9,r4
    SU      96,r5
    mov     #0,r6
    SU_CALL 92
    mov.w   .Lsu_dive,r2
    SU      100,r1
    mov.w   r2,@r1
    mov     #80,r2
    SU      64,r1
    mov.w   r2,@r1
    SU      108,r2
    SU      104,r1
    mov.l   r2,@r1
    mov.l   @(8,r8),r0              ! forward, wading: climbed out still
    tst     r0,r0
    bf      lara_col_surf_su_out
    mov.l   @(48,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      lara_col_surf_su_out
    bra     8f
    nop
su_out_water:
    mov.l   @(48,r8),r1             ! out of the water
    mov.b   @r1,r0
    tst     r0,r0
    bt      8f
    mov     r9,r4
    mov     r10,r5
    SU_CALL 112
    mov.l   @(8,r8),r0              ! forward: climbed out too
    tst     r0,r0
    bf      lara_col_surf_su_out
8:  mov     r9,r4
    mov     r10,r5
    SU_CALL 116
lara_col_surf_su_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lsu_700:
    .short  700
.Lsu_5:
    .short  910
.Lsu_dive:
    .short  -8190
    .align 2

! void dc_lara_crawl(const uint32_t *c);   lara/state/crouch.c M_CrawlForward
! (mode 0), M_CrawlTurn (1), M_CrawlBack (2)
! Crawling: dead, to the crawl's idle; (but turning: she looks); the torso
! straight; no hit, pushed; the camera low; a slide; forward: on while
! forward and the crouch are held, turning; turning: on the spot while the
! way is held; back: on while back is held, turning the other way.
! c: 0 item  4 the mode  8 &hit_points  12 &goal_anim_state  16 LS(CRAWL_IDLE)
! 20 &g_Input  24 Lara_Look_UpDown  28 &torso_rot.x  32 &torso_rot.y
! 36 the flags  40 &target_elevation  44 the crawl's elevation
! 48 Lara_Col_TestSlide  52 coll  56 &enable_toggle_crouch  60 &crouching
! 64 &keep_crouched  68 &turn_rate  72 &current_anim_state
! 76 LS(CRAWL_TURN_LEFT)  80 &rot.y
! r8 c  r9 the mode  r10 the input
    .macro CL off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .text
    .align 2
    .global _dc_lara_crawl
_dc_lara_crawl:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    mov.l   @(8,r8),r1              ! dead
    mov.w   @r1,r0
    cmp/pl  r0
    bf      cl_idle
    mov.l   @(20,r8),r1
    mov.l   @r1,r10
    mov     r9,r0                   ! she looks
    cmp/eq  #1,r0
    bt      1f
    mov     r10,r0
    shlr8   r0
    tst     #0x08,r0
    bt      1f
    mov.l   @(24,r8),r0
    jsr     @r0
    nop
    mov.l   @(20,r8),r1
    mov.l   @r1,r10
1:  mov     #0,r0                   ! the torso straight
    mov.l   @(28,r8),r1
    mov.w   r0,@r1
    mov.l   @(32,r8),r1
    mov.w   r0,@r1
    mov.l   @(36,r8),r1             ! no hit, pushed
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    or      #8,r0
    mov.w   r0,@r1
    mov.l   @(44,r8),r2             ! the camera low
    mov.l   @(40,r8),r1
    mov.w   r2,@r1
    mov.l   @r8,r4                  ! a slide
    mov.l   @(52,r8),r5
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bf      cl_out
    mov     r9,r0
    cmp/eq  #1,r0
    bt      cl_turn
    cmp/eq  #2,r0
    bt      cl_back
    mov     r10,r0                  ! forward: held, the crouch held
    tst     #1,r0
    bt      cl_idle
    mov.l   @(56,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    mov.l   @(60,r8),r1             ! toggled: crouching
    bra     3f
    mov.b   @r1,r0
2:  mov     r10,r0                  ! held: crouch, or kept crouched
    tst     #0x80,r0
    movt    r0
    xor     #1,r0
3:  tst     r0,r0
    bf      4f
    CL      64,r1                   ! kept crouched
    mov.b   @r1,r0
    tst     r0,r0
    bt      cl_idle
4:  mov     r10,r0                  ! turning: 4 left, 8 right
    bra     cl_steer
    mov     #0,r7
cl_back:
    mov     r10,r0                  ! back: held, turning the other way
    tst     #2,r0
    bt      cl_idle
    tst     #8,r0                   ! right first: as left
    bt      5f
    mov     #4,r0
    bra     cl_steer
    mov     #0,r7
5:  tst     #4,r0                   ! left: as right
    bt      cl_out
    mov     #8,r0
    mov     #0,r7
cl_steer:
    mov     r0,r5                   ! the way, kept from the table's r0
    CL      68,r3
    mov     r5,r0
    mov.w   @r3,r1
    mov.w   .Lcl_rate,r2
    mov.w   .Lcl_max,r4
    tst     #4,r0
    bt      6f
    sub     r2,r1
    neg     r4,r4
    cmp/gt  r1,r4
    bf      7f
    bra     7f
    mov     r4,r1
6:  tst     #8,r0
    bt      cl_out
    add     r2,r1
    cmp/gt  r4,r1
    bf      7f
    mov     r4,r1
7:  bra     cl_out
    mov.w   r1,@r3
cl_turn:
    CL      72,r1                   ! turning on the spot
    mov.w   @r1,r1
    CL      76,r2
    cmp/eq  r2,r1
    movt    r3                      ! left
    CL      80,r4
    mov.w   @r4,r1
    mov.w   .Lcl_slow,r2
    tst     r3,r3
    bt      8f
    neg     r2,r2
8:  add     r2,r1
    mov.w   r1,@r4
    mov     r10,r0
    tst     r3,r3
    bt      9f
    shll    r0                      ! left: 4 to 8
9:  tst     #8,r0
    bf      cl_out
cl_idle:
    mov.l   @(16,r8),r2
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
cl_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lcl_rate:
    .short  409
.Lcl_max:
    .short  546
.Lcl_slow:
    .short  273
    .align 2

! void dc_lara_crouch_misc(const uint32_t *c);   lara/state/crouch.c
! M_CrouchRoll (mode 0), M_CrawlJumpDown (1), M_CrawlClimb (2)
! The crouched roll: the camera low, crouched after, the torso straight,
! crouched. Jumping down from a crawl: no hit nor push, the hands free.
! Climbing to or from a crawl: no hit nor push.
! c: 0 the mode  4 &target_elevation  8 the roll's elevation
! 12 &goal_anim_state  16 LS(CROUCH_IDLE)  20 &torso_rot.x  24 &torso_rot.y
! 28 &is_crouched  32 the flags  36 &gun_status  40 LGS_ARMLESS
    .text
    .align 2
    .global _dc_lara_crouch_misc
_dc_lara_crouch_misc:
    mov.l   @r4,r0
    tst     r0,r0
    bf      1f
    mov.l   @(8,r4),r2              ! the roll
    mov.l   @(4,r4),r1
    mov.w   r2,@r1
    mov.l   @(16,r4),r2
    mov.l   @(12,r4),r1
    mov.w   r2,@r1
    mov     #0,r0
    mov.l   @(20,r4),r1
    mov.w   r0,@r1
    mov.l   @(24,r4),r1
    mov.w   r0,@r1
    mov     #1,r0
    mov.l   @(28,r4),r1
    rts
    mov.b   r0,@r1
1:  mov.l   @(32,r4),r1             ! no hit nor push
    mov.w   @r1,r2
    mov     #-25,r3
    and     r3,r2
    mov.w   r2,@r1
    cmp/eq  #1,r0
    bf      2f
    mov.l   @(40,r4),r2             ! the hands free
    mov.l   @(36,r4),r1
    mov.l   r2,@r1
2:  rts
    nop

! void dc_lara_crouch(const uint32_t *c);   lara/state/crouch.c
! M_CrouchIdle (mode 0), M_CrouchTurn (1), M_CrawlIdle (2)
! Crouched: hit and pushed; dead, to the crawl; a slide; no sprint,
! crouched; she looks; the torso eased to rest (or toward her aim); into a
! crawl (forward or back, crouched, no guns, a moment in); a roll; or a jump
! down from the edge.
! Turning crouched: dead or not responsive, crouched again; no hit; let go
! of the crouch, she stands; the torso eased; a roll; a crawl; else on
! turning while the way is held.
! Crawling still: dead, she dies; she looks; the torso straight; no hit,
! pushed; the camera low; the hands busy entering it; a slide; a roll (back
! to the crouch first) or a jump down.
! c: 0 item  4 coll  8 the mode  12 the flags  16 &hit_points  20 &goal
! 24 LS(CRAWL_IDLE)  28 Lara_Col_TestSlide  32 &enable_toggle_crouch
! 36 &crouching  40 &keep_crouched  44 &g_Input  48 &sprinting
! 52 &is_crouched  56 Lara_Look_UpDown  60 &gun_status  64 LGS_ARMLESS
! 68 LGS_UNDRAW  72 LGS_READY  76 LGS_DRAW  80 Lara_SmoothlyRotateMeshTo
! 84 &torso_rot  88 &head_rot.x  92 &head_rot.y  96 enter(item)  100 roll(item)
! 104 Item_SwitchToAnim  108 LA(CROUCH_ROLL_FORWARD_START)  112 &current
! 116 LS(CROUCH_ROLL)  120 jump_down(item)  124 Lara_AnimateUntil
! 128 LS(CRAWL_JUMP_DOWN)  132 &enable_responsive_crawl  136 LS(CROUCH_IDLE)
! 140 LS(STOP)  144 LS(CROUCH_TURN_LEFT)  148 LS(CROUCH_TURN_RIGHT)
! 152 &rot.y  156 LS(DEATH)  160 &target_elevation  164 the crawl's elevation
! 168 Item_TestAnimEqual  172 LA(CROUCH_TO_CRAWL_START)  176 LGS_HANDS_BUSY
! 180 &torso_rot.y  184 LARA_TORSO_SMOOTHING
! r8 c  r9 the mode  r10 the input  r11 crouch held
    .macro CI off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CI_CALL off
    CI      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CI_GOAL off
    CI      \off,r2
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    .endm
    .macro CI_INPUT
    mov.l   @(44,r8),r1
    mov.l   @r1,r10
    .endm
    .text
    .align 2
    .global _dc_lara_crouch
_dc_lara_crouch:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(8,r8),r9
    CI_INPUT
    mov     r9,r0
    cmp/eq  #1,r0
    bt      ci_turn
    cmp/eq  #2,r0
    bt      ci_crawl
    mov.l   @(12,r8),r1             ! crouched: hit, pushed
    mov.w   @r1,r0
    or      #0x18,r0
    mov.w   r0,@r1
    mov.l   @(16,r8),r1             ! dead: to the crawl
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    CI_GOAL 24
    bra     lara_crouch_ci_out
    nop
1:  mov.l   @r8,r4                  ! a slide
    mov.l   @(4,r8),r5
    CI_CALL 28
    extu.b  r0,r0
    tst     r0,r0
    bf      lara_crouch_ci_out
    bsr     ci_active
    nop
    mov     #0,r0                   ! no sprint, crouched
    mov.l   @(48,r8),r1
    mov.b   r0,@r1
    mov     #1,r0
    mov.l   @(52,r8),r1
    mov.b   r0,@r1
    mov     r10,r0                  ! she looks
    shlr8   r0
    tst     #0x08,r0
    bt      2f
    CI_CALL 56
    CI_INPUT
2:  bsr     ci_torso
    nop
    mov     r10,r0                  ! into a crawl
    tst     #3,r0
    bt      3f
    tst     r11,r11
    bt      3f
    mov.l   @(60,r8),r1
    mov.l   @r1,r1
    CI      64,r2
    cmp/eq  r2,r1
    bf      3f
    mov.l   @r8,r4
    CI_CALL 96
    extu.b  r0,r0
    tst     r0,r0
    bt      3f
    bsr     ci_straight
    nop
    CI_GOAL 24
    bra     lara_crouch_ci_out
    nop
3:  mov.l   @r8,r4                  ! a roll
    CI_CALL 100
    extu.b  r0,r0
    tst     r0,r0
    bt      4f
    bsr     ci_straight
    nop
    mov.l   @r8,r4
    CI      108,r5
    mov     #0,r6
    CI_CALL 104
    CI      116,r2
    CI      112,r1
    mov.w   r2,@r1
    CI_GOAL 116
    bra     lara_crouch_ci_out
    nop
4:  tst     r11,r11                 ! a jump down
    bt      lara_crouch_ci_out
    mov.l   @r8,r4
    CI_CALL 120
    extu.b  r0,r0
    tst     r0,r0
    bt      lara_crouch_ci_out
    mov.l   @r8,r4
    CI      24,r5
    CI_CALL 124
    CI_GOAL 128
    mov     #0,r0
    mov.l   @(36,r8),r1
    bra     lara_crouch_ci_out
    mov.b   r0,@r1
ci_turn:
    mov.l   @(16,r8),r1             ! dead or not responsive: crouched
    mov.w   @r1,r0
    cmp/pl  r0
    bf      5f
    CI      132,r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      6f
5:  CI_GOAL 136
    bra     lara_crouch_ci_out
    nop
6:  mov.l   @(12,r8),r1             ! no hit
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    mov.w   r0,@r1
    bsr     ci_active
    nop
    tst     r11,r11                 ! let go: she stands
    bf      7f
    CI_GOAL 140
    bra     lara_crouch_ci_out
    nop
7:  bsr     ci_torso
    nop
    mov.l   @r8,r4                  ! a roll
    CI_CALL 100
    extu.b  r0,r0
    tst     r0,r0
    bt      8f
    CI_GOAL 116
    bra     lara_crouch_ci_out
    nop
8:  mov     r10,r0                  ! a crawl
    tst     #3,r0
    bt      9f
    mov.l   @(60,r8),r1
    mov.l   @r1,r1
    CI      64,r2
    cmp/eq  r2,r1
    bf      9f
    bsr     ci_straight
    nop
    CI_GOAL 24
    bra     lara_crouch_ci_out
    nop
9:  CI      112,r1                  ! on turning while held
    mov.w   @r1,r1
    CI      144,r2
    cmp/eq  r2,r1
    movt    r3                      ! left
    mov     r10,r0
    tst     r3,r3
    bt      10f
    shll    r0                      ! left: 4 to 8
10: tst     #8,r0
    bf      11f
    CI_GOAL 136
    bra     lara_crouch_ci_out
    nop
11: CI      152,r4
    mov.w   @r4,r1
    mov.w   .Lci_slow,r2
    tst     r3,r3
    bt      12f
    neg     r2,r2
12: add     r2,r1
    mov.w   r1,@r4
    tst     r3,r3
    bt      13f
    CI_GOAL 144
    bra     lara_crouch_ci_out
    nop
13: CI_GOAL 148
    bra     lara_crouch_ci_out
    nop
ci_crawl:
    mov.l   @(16,r8),r1             ! dead: she dies
    mov.w   @r1,r0
    cmp/pl  r0
    bt      14f
    CI_GOAL 156
    bra     lara_crouch_ci_out
    nop
14: mov     r10,r0                  ! she looks
    shlr8   r0
    tst     #0x08,r0
    bt      15f
    CI_CALL 56
15: bsr     ci_straight
    nop
    mov.l   @(12,r8),r1             ! no hit, pushed
    mov.w   @r1,r0
    mov     #-17,r2
    and     r2,r0
    or      #8,r0
    mov.w   r0,@r1
    bsr     ci_low
    nop
    mov.l   @r8,r4                  ! the hands busy entering it
    CI      172,r5
    CI_CALL 168
    extu.b  r0,r0
    tst     r0,r0
    bt      16f
    CI      176,r2
    mov.l   @(60,r8),r1
    mov.l   r2,@r1
16: mov.l   @r8,r4                  ! a slide
    mov.l   @(4,r8),r5
    CI_CALL 28
    extu.b  r0,r0
    tst     r0,r0
    bf      lara_crouch_ci_out
    mov.l   @r8,r4                  ! a roll
    CI_CALL 100
    extu.b  r0,r0
    tst     r0,r0
    bt      17f
    mov.l   @r8,r4
    CI      136,r5
    CI_CALL 124
    CI_GOAL 116
    bra     18f
    nop
17: mov.l   @r8,r4                  ! a jump down
    CI_CALL 120
    extu.b  r0,r0
    tst     r0,r0
    bt      18f
    CI_GOAL 128
    mov     #0,r0
    mov.l   @(36,r8),r1
    mov.b   r0,@r1
18: bsr     ci_low
    nop
lara_crouch_ci_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! r11: the crouch held (toggled: crouching; else the button), or kept
ci_active:
    mov.l   @(32,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      1f
    mov.l   @(36,r8),r1
    bra     2f
    mov.b   @r1,r11
1:  mov     r10,r0
    tst     #0x80,r0
    movt    r11
    mov     #1,r0
    xor     r0,r11
2:  tst     r11,r11
    bf      3f
    mov.l   @(40,r8),r1
    mov.b   @r1,r11
3:  rts
    extu.b  r11,r11

! The torso eased to rest (no guns, or putting them away) or toward her aim
! (guns out or coming out).
ci_torso:
    sts.l   pr,@-r15
    mov.l   @(60,r8),r1
    mov.l   @r1,r1
    CI      64,r2
    cmp/eq  r2,r1
    bt      1f
    CI      68,r2
    cmp/eq  r2,r1
    bt      1f
    CI      72,r2
    cmp/eq  r2,r1
    bt      2f
    CI      76,r2
    cmp/eq  r2,r1
    bf      3f
2:  CI      88,r1
    mov.w   @r1,r5
    CI      92,r1
    bra     4f
    mov.w   @r1,r6
1:  mov     #0,r5
    mov     #0,r6
4:  CI      84,r4
    CI      184,r7
    CI_CALL 80
3:  lds.l   @r15+,pr
    rts
    nop

! The torso straight.
ci_straight:
    mov     #0,r0
    CI      84,r1
    mov     #0,r0
    mov.w   r0,@r1
    CI      180,r1
    mov     #0,r0
    rts
    mov.w   r0,@r1

! The camera low.
ci_low:
    CI      164,r2
    CI      160,r1
    rts
    mov.w   r2,@r1
    .align 2
.Lci_slow:
    .short  273
    .align 2

! void dc_lara_col_crouch(const uint32_t *c);   lara/col/crouch.c M_Crouch
! (mode 0), M_CrouchRoll (1), M_CrouchTurn (2)
! Crouched into the world: on the ground, (crouched), facing her way, her
! crouched collision (a step either way, slopes as walls); a fall frees her
! hands; (crouch, turn: a slide ends it, but the crouch); kept crouched under
! a low ceiling; crouched: shifted, and stands when let go (not wading, not
! kept down, at rest) or turns (responsive); rolling: a slide, else back
! where she was when the way is bad, else shifted, stopped by a ceiling.
! c: 0 item  4 coll  8 the mode  12 &gravity  16 &fall_speed  20 &is_crouched
! 24 &move_angle  28 &rot.y  32 &coll->facing  36 the crouch's radius
! 40 STEPUP_HEIGHT  44 the flags  48 info(item, coll, height)  52 the height
! 56 Lara_Col_Fallen  60 &gun_status  64 LGS_ARMLESS  68 Lara_Col_TestSlide
! 72 &keep_crouched  76 the low ceiling  80 crouch_shift(item, coll)
! 84 &enable_toggle_crouch  88 &crouching  92 &g_InputDB  96 &g_Input
! 100 &water_status  104 LWS_WADE  108 Item_TestAnimEqual  112 LA(CROUCH_IDLE)
! 116 &goal_anim_state  120 LS(STOP)  124 &enable_responsive_crawl
! 128 LS(CROUCH_TURN_LEFT)  132 LS(CROUCH_TURN_RIGHT)  136 bad_way(item, angle)
! 140 &pos  144 &coll->old_pos  148 Lara_Col_Shift  152 &coll->coll_type
! 156 &speed  160 Lara_Col_AlignToFloor
! COLL_INFO: 0 side_mid.floor  4 side_mid.ceiling  12 side_front.floor
! 72 radius  76 bad_pos  80 bad_neg  84 bad_ceiling
! r8 c  r9 item  r10 coll  r11 the mode
    .macro CC off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CC_CALL off
    CC      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CC_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CC_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CC_BACK                   ! back where she was
    CC      144,r2
    CC      140,r1
    mov.l   @r2,r0
    mov.l   r0,@r1
    mov.l   @(4,r2),r0
    mov.l   r0,@(4,r1)
    mov.l   @(8,r2),r0
    mov.l   r0,@(8,r1)
    .endm
    .text
    .align 2
    .global _dc_lara_col_crouch
_dc_lara_col_crouch:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    mov     #0,r0                   ! on the ground
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov     r11,r0                  ! crouched (not rolling)
    cmp/eq  #1,r0
    bt      1f
    mov     #1,r0
    mov.l   @(20,r8),r1
    mov.b   r0,@r1
1:  mov.l   @(28,r8),r1             ! facing her way
    mov.w   @r1,r2
    mov.l   @(24,r8),r1
    mov.w   r2,@r1
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! her crouched collision
    add     #72,r2
    mov.l   @(36,r8),r1
    mov.l   r1,@r2
    mov.l   @(40,r8),r1
    mov.l   r1,@(4,r2)
    neg     r1,r1
    mov.l   r1,@(8,r2)
    mov     #0,r0
    mov.l   r0,@(12,r2)
    mov.l   @(44,r8),r1
    mov.w   @r1,r0
    or      #1,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    mov.l   @(52,r8),r6
    CC_CALL 48
    CC_TEST 56                      ! a fall frees her hands
    bt      2f
    CC      64,r2
    mov.l   @(60,r8),r1
    bra     cc_out
    mov.l   r2,@r1
2:  mov     r11,r0
    cmp/eq  #1,r0
    bt      cc_roll
    cmp/eq  #2,r0
    bf      3f
    CC_TEST 68                      ! turning: a slide
    bf      cc_out
3:  bsr     cc_keep
    nop
    mov     r9,r4
    mov     r10,r5
    CC_CALL 80                      ! shifted
    mov     r11,r0
    cmp/eq  #2,r0
    bt      cc_out
    CC      84,r1                   ! the crouch held
    mov.b   @r1,r0
    tst     r0,r0
    bt      4f
    CC      88,r1                   ! toggled: not pressed again
    mov.b   @r1,r0
    tst     r0,r0
    bt      5f
    CC      92,r1
    mov.l   @r1,r0
    tst     #0x80,r0
    bt      5f
    bra     6f
    nop
4:  CC      96,r1                   ! held
    mov.l   @r1,r0
    tst     #0x80,r0
    bf      5f
6:  bra     7f                      ! let go
    nop
5:  CC      100,r1                  ! held: but wading
    mov.l   @r1,r1
    CC      104,r2
    cmp/eq  r2,r1
    bf      cc_turns
7:  CC      72,r1                   ! not kept down, at rest: she stands
    mov.b   @r1,r0
    tst     r0,r0
    bf      cc_turns
    mov     r9,r4
    CC      112,r5
    CC_CALL 108
    extu.b  r0,r0
    tst     r0,r0
    bt      cc_turns
    CC      88,r1
    mov     #0,r0
    mov.b   r0,@r1
    CC      120,r2
    CC      116,r1
    bra     cc_out
    mov.w   r2,@r1
cc_turns:
    CC      124,r1                  ! responsive: she turns
    mov.b   @r1,r0
    tst     r0,r0
    bt      cc_out
    CC      96,r1
    mov.l   @r1,r0
    tst     #4,r0
    bt      8f
    CC      128,r2
    CC      116,r1
    bra     cc_out
    mov.w   r2,@r1
8:  tst     #8,r0
    bt      cc_out
    CC      132,r2
    CC      116,r1
    bra     cc_out
    mov.w   r2,@r1
cc_roll:
    CC_TEST 68                      ! rolling: a slide
    bf      cc_out
    bsr     cc_keep
    nop
    mov     r10,r3                  ! a bad way: back where she was
    add     #76,r3
    mov.l   @r10,r1
    mov.l   @(4,r3),r2              ! bad_neg
    cmp/gt  r1,r2
    bt      9f
    mov.l   @(12,r10),r1
    mov.l   @r3,r2                  ! bad_pos
    cmp/gt  r2,r1
    bt      9f
    mov     r9,r4
    mov.l   @(24,r8),r1
    mov.w   @r1,r5
    CC_CALL 136
    extu.b  r0,r0
    tst     r0,r0
    bt      10f
9:  CC_BACK
    bra     cc_out
    nop
10: mov     r10,r4                  ! shifted
    CC_CALL 148
    CC      152,r1                  ! a ceiling or clamp: stopped there
    mov.w   @r1,r0
    tst     #0x28,r0
    bt      11f
    CC_BACK
    CC      156,r1
    mov     #0,r0
    bra     cc_out
    mov.w   r0,@r1
11: mov     r9,r4
    mov     r10,r5
    CC_CALL 160
cc_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! Kept crouched under a low ceiling.
cc_keep:
    mov.l   @(4,r10),r1
    CC      76,r2
    cmp/ge  r2,r1
    movt    r3
    CC      72,r1
    rts
    mov.b   r3,@r1

! void dc_lara_col_crawl(const uint32_t *c);   lara/col/crouch.c
! M_CrawlForward (mode 0), M_CrawlBack (1), M_CrawlTurn (2)
! Crawling into the world: (forward, back: on the ground, crouched, facing
! her way, her crawl's collision); tilted to the floor; forward or back: a
! wall or a bad way stops her (the crawl's idle), a fall frees her hands,
! else shifted (forward: as crouched; back: out of the walls, at the floor,
! facing forward); turning: with the falling fix, a fall (with the
! descending fix) or at the floor near enough.
! c: 0 item  4 coll  8 the mode  12 &gravity  16 &fall_speed  20 &is_crouched
! 24 &move_angle  28 &rot.y  32 &coll->facing  36 the radius  40 M_CRAWL_BAD_POS
! 44 M_CRAWL_BAD_NEG  48 M_CRAWL_BAD_CEILING  52 the flags
! 56 info(item, coll, height)  60 the height  64 Lara_Col_CrawlTilt
! 68 deflect(item, coll)  72 bad_way(item, angle)  76 &current_anim_state
! 80 &goal_anim_state  84 LS(CRAWL_IDLE)  88 Item_TestAnimEqual  92 LA(CRAWL_IDLE)
! 96 Item_SwitchToAnim  100 Lara_Col_Fallen  104 &gun_status  108 LGS_ARMLESS
! 112 crouch_shift(item, coll)  116 Lara_Col_Shift  120 Lara_Col_AlignToFloor
! 124 &fix_falling_glitch  128 &fix_descending_glitch
! r8 c  r9 item  r10 coll  r11 the mode
    .macro CK off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CK_CALL off
    CK      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CK_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CK_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_crawl
_dc_lara_col_crawl:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    mov     r11,r0
    cmp/eq  #2,r0
    bt      ck_info
    mov     #0,r0                   ! on the ground, crouched
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov     #1,r0
    mov.l   @(20,r8),r1
    mov.b   r0,@r1
    mov.l   @(28,r8),r1             ! her way
    mov.w   @r1,r2
    tst     r11,r11
    bt      1f
    mov     #-128,r0
    shll8   r0
    add     r0,r2
1:  mov.l   @(24,r8),r1
    mov.w   r2,@r1
    mov     r10,r3                  ! her crawl's collision
    add     #72,r3
    mov.l   @(36,r8),r1
    mov.l   r1,@r3
    mov.l   @(40,r8),r1
    mov.l   r1,@(4,r3)
    mov.l   @(44,r8),r1
    mov.l   r1,@(8,r3)
    mov.l   @(48,r8),r1
    mov.l   r1,@(12,r3)
    mov.l   @(52,r8),r1
    mov.w   @r1,r0
    or      #3,r0
    mov.w   r0,@r1
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
ck_info:
    mov     r9,r4
    mov     r10,r5
    mov.l   @(60,r8),r6
    mov.l   @(56,r8),r0
    jsr     @r0
    nop
    mov     r9,r4                   ! tilted to the floor
    CK_CALL 64
    mov     r11,r0
    cmp/eq  #2,r0
    bt      ck_turn
    CK_TEST 68                      ! a wall or a bad way
    bf      2f
    mov     r9,r4
    mov.l   @(24,r8),r1
    mov.w   @r1,r5
    CK_CALL 72
    extu.b  r0,r0
    tst     r0,r0
    bt      3f
2:  CK      84,r2                   ! stopped
    CK      76,r1
    mov.w   r2,@r1
    CK      80,r1
    mov.w   r2,@r1
    mov     r9,r4
    CK      92,r5
    CK_CALL 88
    extu.b  r0,r0
    tst     r0,r0
    bf      ck_out
    mov     r9,r4
    CK      92,r5
    mov     #0,r6
    CK_CALL 96
    bra     ck_out
    nop
3:  CK_TEST 100                     ! a fall frees her hands
    bt      4f
    CK      108,r2
    CK      104,r1
    bra     ck_out
    mov.l   r2,@r1
4:  tst     r11,r11
    bf      5f
    mov     r9,r4                   ! forward: shifted as crouched
    mov     r10,r5
    CK_CALL 112
    bra     ck_out
    nop
5:  mov     r10,r4                  ! back: shifted, at the floor
    CK_CALL 116
    mov     r9,r4
    mov     r10,r5
    CK_CALL 120
    mov.l   @(28,r8),r1             ! facing forward
    mov.w   @r1,r2
    mov.l   @(24,r8),r1
    bra     ck_out
    mov.w   r2,@r1
ck_turn:
    CK      124,r1                  ! with the falling fix
    mov.b   @r1,r0
    tst     r0,r0
    bt      ck_out
    CK      128,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      6f
    CK_TEST 100                     ! a fall
    bt      6f
    CK      108,r2
    CK      104,r1
    bra     ck_out
    mov.l   r2,@r1
6:  mov.l   @r10,r1                 ! at the floor, near enough
    mov     #-128,r2
    shll    r2                      ! -256
    cmp/gt  r2,r1
    bf      ck_out
    mov     r9,r4
    mov     r10,r5
    CK_CALL 120
ck_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_act(const uint32_t *c);   lara/state/land.c M_Default (0),
! M_PushBlock (1), M_PPReady (2), M_Pickup (3), M_SwitchOn (4), M_UseKey (5),
! M_UsePulley (6), M_Special (7), M_QuickTurn (8), M_PullUp (9)
! Lara busy with something: no hit nor push (but the special: none of it;
! the quick turn: no hit only); the camera set for it (pushing: centred, the
! angle by the camera mode; ready to push: let go of action, she stops and
! lets the block be; picking up: done at the last frame, the flare in hand
! freeing them; a switch or key: angle, elevation, distance (and speed); the
! pulley let go: done; the special: on what killed her, else centred; the
! quick turn: round at the last frame, else the camera turning with it;
! pulling up: a run when forward is held at the end).
! c: 0 item  4 the mode  8 the flags  12 &g_Camera.flags  16 CF_FOLLOW_CENTRE
! 20 &target_angle  24 the angle  28 &target_elevation  32 the elevation
! 36 &target_distance  40 the distance  44 &g_Camera.speed  48 the speed
! 52 &current_anim_state  56 LS(PUSH_BLOCK)  60 &camera_mode
! 64 CAMERA_MODE_TR4  68 TR4's push angle  72 &g_Input  76 &goal_anim_state
! 80 LS(STOP)  84 &interact_target.item_num  88 NO_ITEM
! 92 Item_TestFrameEqual  96 LS(FLARE_PICKUP)  100 &gun_status
! 104 LGS_ARMLESS  108 Item_TestAnimEqual  112 LA(PULLEY_UNGRAB)
! 116 Lara_GetDeathCameraTarget  120 &g_Camera.item  124 CF_CHASE_OBJECT
! 128 &g_Camera.type  132 CAM_FIXED  136 &rot.y  140 Interpolation_RememberItem
! 144 Item_GetRelativeFrame  148 LA(CLIMB_2CLICK_END)  152 LS(RUN)
! 156 the special's distance
! r8 c  r9 the mode
    .macro AC off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro AC_CALL off
    AC      \off,r0
    jsr     @r0
    nop
    .endm
    .macro AC_W16 addr, val          ! *(int16)c[addr] = c[val]
    AC      \val,r2
    AC      \addr,r1
    mov.w   r2,@r1
    .endm
    .macro AC_W32 addr, val
    AC      \val,r2
    AC      \addr,r1
    mov.l   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_act
_dc_lara_act:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    mov     r9,r0                   ! the flags
    cmp/eq  #7,r0
    bt      2f
    mov.l   @(8,r8),r1
    mov.w   @r1,r0
    mov     #-25,r2                 ! no hit nor push
    mov     r9,r3
    mov     #8,r4
    cmp/eq  r4,r3
    bf      1f
    mov     #-17,r2                 ! the quick turn: no hit
1:  and     r2,r0
    mov.w   r0,@r1
2:  mov     r9,r0
    cmp/eq  #1,r0
    bt      ac_push
    cmp/eq  #2,r0
    bt      ac_ready
    cmp/eq  #3,r0
    bt      ac_pickup
    cmp/eq  #4,r0
    bt      ac_switch
    cmp/eq  #5,r0
    bt      ac_key
    cmp/eq  #6,r0
    bt      ac_pulley
    cmp/eq  #7,r0
    bt      ac_special
    cmp/eq  #8,r0
    bt      ac_quick
    cmp/eq  #9,r0
    bt      ac_pull_up
    bra     ac_out
    nop
ac_push:
    AC_W32  12,16                   ! centred
    mov.l   @(24,r8),r2             ! the angle by the camera mode
    AC      52,r1
    mov.w   @r1,r1
    AC      56,r3
    cmp/eq  r3,r1
    bf      3f
    AC      60,r1
    mov.l   @r1,r1
    AC      64,r3
    cmp/eq  r3,r1
    bf      3f
    AC      68,r2
3:  AC      20,r1
    mov.w   r2,@r1
    AC_W16  28,32
    bra     ac_out
    nop
ac_ready:
    AC_W16  20,24
    AC      72,r1                   ! action let go: she stops
    mov.l   @r1,r0
    shlr8   r0
    tst     #2,r0
    bf      ac_out
    AC_W16  76,80
    AC_W32  84,88
    bra     ac_out
    nop
ac_pickup:
    AC_W16  20,24
    AC_W16  28,32
    AC_W32  36,40
    mov.l   @r8,r4                  ! done at the last frame
    mov     #-1,r5
    AC_CALL 92
    extu.b  r0,r0
    tst     r0,r0
    bt      ac_out
    AC_W32  84,88
    AC      52,r1
    mov.w   @r1,r1
    AC      96,r2
    cmp/eq  r2,r1
    bf      ac_out
    AC_W32  100,104
    bra     ac_out
    nop
ac_switch:
    AC_W16  44,48
ac_key:
    AC_W16  20,24
    AC_W16  28,32
    AC_W32  36,40
    bra     ac_out
    nop
ac_pulley:
    mov.l   @r8,r4
    AC      112,r5
    AC_CALL 108
    extu.b  r0,r0
    tst     r0,r0
    bt      ac_out
    AC_W32  84,88
    bra     ac_out
    nop
ac_special:
    AC_CALL 116                     ! on what killed her
    mov     r0,r3
    tst     r3,r3
    bt      4f
    AC      120,r1
    mov.l   r3,@r1
    AC_W32  12,124
    AC_W32  128,132
    AC      136,r1
    mov.w   @r1,r2
    AC      20,r1
    mov.w   r2,@r1
    AC_W32  36,156
    bra     5f
    nop
4:  AC_W32  12,16                   ! else centred
    AC_W16  20,24
5:  AC_W16  28,32
    bra     ac_out
    nop
ac_quick:
    mov.l   @r8,r4                  ! round at the last frame
    mov     #-1,r5
    AC_CALL 92
    extu.b  r0,r0
    tst     r0,r0
    bt      6f
    AC      136,r1
    mov.w   @r1,r2
    mov     #-128,r3
    shll8   r3
    add     r3,r2
    mov.w   r2,@r1
    mov.l   @r8,r4
    AC_CALL 140
    bra     ac_out
    nop
6:  mov.l   @r8,r4                  ! the camera turning with it
    AC_CALL 144
    mov.w   .Lac_step,r1
    muls.w  r1,r0
    sts     macl,r2
    AC      20,r1
    mov.w   r2,@r1
    bra     ac_out
    nop
ac_pull_up:
    AC      72,r1                   ! a run when forward is held at the end
    mov.l   @r1,r0
    tst     #1,r0
    bt      ac_out
    mov.l   @r8,r4
    AC      148,r5
    AC_CALL 108
    extu.b  r0,r0
    tst     r0,r0
    bt      ac_out
    AC_W16  76,152
ac_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lac_step:
    .short  910
    .align 2

! void dc_lara_col_default(const uint32_t *c);   lara/col/land.c M_Default
! (mode 0), M_Pickup (1), M_FlarePickup (2), M_PullUp (3), M_LiftDeath (4),
! M_Splat (5)
! Her plain collision (but dying in a lift: the collision alone): facing
! her way, a step either way, slopes as walls and pits. Picking up in a
! crawl: tilted. Picking up a flare: at the floor near enough. Pulled up
! two clicks (not in PS1 demos): a step more at its end. Dying in a lift:
! at the floor. Splatted: shifted, at the floor near enough.
! c: 0 item  4 coll  8 the mode  12 &move_angle  16 &rot.y  20 STEPUP_HEIGHT
! 24 the flags  28 Lara_Col_GetInfo  32 Item_TestAnimEqual  36 LA(CRAWL_PICKUP)
! 40 Lara_Col_CrawlTilt  44 LA(FLARE_PICKUP)  48 Lara_Col_AlignToFloor
! 52 LA(CLIMB_2CLICK)  56 Item_TestFrameEqual  60 Demo_UsesPS1Rules
! 64 Lara_UpdateRoomToHeight  68 -WALL_L  72 Lara_Animate  76 Lara_Col_Shift
! 80 &fix_step_glitch
! r8 c  r9 item  r10 coll  r11 the mode
    .macro DF off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro DF_CALL off
    DF      \off,r0
    jsr     @r0
    nop
    .endm
    .macro DF_ANIM off               ! the animation c[off] -> T when not
    mov     r9,r4
    DF      \off,r5
    DF_CALL 32
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_default
_dc_lara_col_default:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    mov     r11,r0
    cmp/eq  #4,r0
    bt      1f
    mov.l   @(16,r8),r1             ! facing her way
    mov.w   @r1,r2
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! a step either way
    add     #76,r2
    mov.l   @(20,r8),r1
    mov.l   r1,@r2
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(24,r8),r1             ! slopes as walls and pits
    mov.w   @r1,r0
    or      #3,r0
    mov.w   r0,@r1
1:  mov     r9,r4
    mov     r10,r5
    DF_CALL 28
    mov     r11,r0
    cmp/eq  #1,r0
    bt      df_pickup
    cmp/eq  #2,r0
    bt      df_flare
    cmp/eq  #3,r0
    bt      df_pull
    cmp/eq  #4,r0
    bt      df_floor
    cmp/eq  #5,r0
    bt      df_splat
    bra     df_out
    nop
df_pickup:
    DF_ANIM 36                      ! in a crawl: tilted
    bt      df_out
    mov     r9,r4
    DF_CALL 40
    bra     df_out
    nop
df_flare:
    mov.l   @r10,r1                 ! at the floor near enough
    mov.l   @(20,r8),r2
    cmp/gt  r2,r1
    bt      df_out
    DF_ANIM 44
    bt      df_out
    bra     df_floor
    nop
df_pull:
    DF_ANIM 52                      ! a step more at its end
    bt      df_out
    mov     r9,r4
    mov     #-1,r5
    DF_CALL 56
    extu.b  r0,r0
    tst     r0,r0
    bt      df_out
    DF_CALL 60
    extu.b  r0,r0
    tst     r0,r0
    bf      df_out
    DF      68,r4
    DF_CALL 64
    mov     r9,r4
    DF_CALL 72
    bra     df_out
    nop
df_splat:
    mov     r10,r4                  ! shifted
    DF_CALL 76
    mov     #127,r2                 ! near enough: 255, the fix 256
    add     #127,r2
    add     #1,r2
    DF      80,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    add     #1,r2
2:  mov.l   @r10,r1
    cmp/pz  r1
    bt      3f
    neg     r1,r1
3:  cmp/gt  r2,r1
    bt      df_out
df_floor:
    mov     r9,r4
    mov     r10,r5
    DF_CALL 48
df_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_roll(const uint32_t *c);   lara/col/land.c M_Roll (mode 0),
! M_RollContinue (1)
! Rolling into the world: on the ground, her way (rolling on: back), any
! step down, slopes as walls; a ceiling or a slide; rolling: off a step (the
! boost: she drops; else a fall); rolling on: off a step she falls back;
! else shifted, at the floor.
! c: 0 item  4 coll  8 the mode  12 &gravity  16 &fall_speed  20 &move_angle
! 24 &rot.y  28 NO_BAD_POS  32 -STEPUP_HEIGHT  36 the flags  40 Lara_Col_GetInfo
! 44 Lara_Col_TestCeiling  48 Lara_Col_TestSlide  52 &enable_step_roll_boost
! 56 &current_anim_state  60 &goal_anim_state  64 LS(JUMP_FORWARD)
! 68 Item_SwitchToAnim  72 LA(FALL_START)  76 Lara_Col_Fallen
! 80 LS(FALL_BACK)  84 LA(FALL_BACK)  88 Lara_Col_Shift  92 Lara_Col_AlignToFloor
! r8 c  r9 item  r10 coll  r11 the mode
    .macro RL off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro RL_CALL off
    RL      \off,r0
    jsr     @r0
    nop
    .endm
    .macro RL_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    RL_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_roll
_dc_lara_col_roll:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    mov     #0,r0                   ! on the ground
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov.l   @(24,r8),r1             ! her way
    mov.w   @r1,r2
    tst     r11,r11
    bt      1f
    mov     #-128,r0
    shll8   r0
    add     r0,r2
1:  mov.l   @(20,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! any step down
    add     #76,r2
    mov.l   @(28,r8),r1
    mov.l   r1,@r2
    mov.l   @(32,r8),r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov.l   @(36,r8),r1             ! slopes as walls
    mov.w   @r1,r0
    or      #1,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    RL_CALL 40
    RL_TEST 44                      ! a ceiling, a slide
    bf      rl_out
    RL_TEST 48
    bf      rl_out
    tst     r11,r11
    bf      rl_on
    mov.l   @(52,r8),r1             ! the boost: off a step she drops
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    mov.l   @r10,r1
    mov     #100,r2
    add     r2,r2
    cmp/gt  r2,r1
    bf      rl_shift
    RL      64,r2
    RL      72,r5
    bsr     rl_drop
    nop
    bra     rl_out
    nop
2:  RL_TEST 76                      ! a fall
    bf      rl_out
    bra     rl_shift
    nop
rl_on:
    mov.l   @r10,r1                 ! off a step she falls back
    mov     #100,r2
    add     r2,r2
    cmp/gt  r2,r1
    bf      rl_shift
    RL      80,r2
    RL      84,r5
    bsr     rl_drop
    nop
    bra     rl_out
    nop
rl_shift:
    mov     r10,r4
    RL_CALL 88
    mov     r9,r4
    mov     r10,r5
    RL_CALL 92
rl_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! Drops into state r2 with animation r5: in the air.
rl_drop:
    sts.l   pr,@-r15
    mov.l   r2,@-r15
    mov.l   @(56,r8),r1
    mov.w   r2,@r1
    mov.l   @(60,r8),r1
    mov.w   r2,@r1
    mov     r9,r4
    mov     #0,r6
    RL_CALL 68
    mov     #1,r0
    mov.l   @(12,r8),r1
    mov.b   r0,@r1
    mov     #0,r0
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov.l   @r15+,r2
    lds.l   @r15+,pr
    rts
    nop

! void dc_lara_col_death(const uint32_t *c);   lara/col/land.c M_Death (mode 0),
! lara/col/swim.c M_UWDeath (mode 1)
! Dead on land: (from TR2) the fall's scream stopped; facing her way, a step
! either way, wide; shifted, at the floor; no life, no air; on spikes, held
! at their first frame. Dead under water: no air, the hands busy, no life;
! floating up to the surface; the swim's collision.
! c: 0 item  4 coll  8 the mode  12 the version  16 Sound_StopEffect
! 20 SFX_LARA_FALL  24 &move_angle  28 &rot.y  32 STEPUP_HEIGHT
! 36 the wide radius  40 Lara_Col_GetInfo  44 Lara_Col_Shift
! 48 Lara_Col_AlignToFloor  52 &hit_points  56 &air  60 Item_TestAnimEqual
! 64 LA(SPIKE_DEATH)  68 Item_TestFrameEqual  72 &fall_speed  76 &gun_status
! 80 LGS_HANDS_BUSY  84 water(item)  88 NO_HEIGHT  92 &pos.y  96 swim(item, coll)
! r8 c  r9 item  r10 coll
    .macro DT off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro DT_CALL off
    DT      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_col_death
_dc_lara_col_death:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #-1,r2                  ! no air, no life
    mov.l   @(8,r8),r0
    tst     r0,r0
    bt      dt_land
    mov.l   @(56,r8),r1
    mov.w   r2,@r1
    DT      80,r3                   ! the hands busy
    DT      76,r1
    mov.l   r3,@r1
    mov.l   @(52,r8),r1
    mov.w   r2,@r1
    mov     r9,r4                   ! floating up
    DT_CALL 84
    mov     r0,r6
    DT      88,r1
    cmp/eq  r1,r6
    bt      1f
    DT      92,r3
    mov.l   @r3,r2
    add     #-100,r2
    cmp/ge  r2,r6
    bt      1f
    mov.l   @r3,r2
    add     #-5,r2
    mov.l   r2,@r3
1:  mov     r9,r4
    mov     r10,r5
    DT_CALL 96
    bra     dt_out
    nop
dt_land:
    mov.l   @(12,r8),r0             ! the scream stopped
    mov     #2,r1
    cmp/ge  r1,r0
    bf      2f
    mov.l   @(20,r8),r4
    DT_CALL 16
2:  mov.l   @(28,r8),r1             ! facing her way
    mov.w   @r1,r2
    mov.l   @(24,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! a step either way, wide
    add     #72,r2
    mov.l   @(36,r8),r1
    mov.l   r1,@r2
    mov.l   @(32,r8),r1
    mov.l   r1,@(4,r2)
    neg     r1,r1
    mov.l   r1,@(8,r2)
    mov     #0,r0
    mov.l   r0,@(12,r2)
    mov     r9,r4
    mov     r10,r5
    DT_CALL 40
    mov     r10,r4
    DT_CALL 44
    mov     r9,r4
    mov     r10,r5
    DT_CALL 48
    mov     #-1,r2                  ! no life, no air
    mov.l   @(52,r8),r1
    mov.w   r2,@r1
    mov.l   @(56,r8),r1
    mov.w   r2,@r1
    mov     r9,r4                   ! on spikes: held
    DT      64,r5
    DT_CALL 60
    extu.b  r0,r0
    tst     r0,r0
    bt      dt_out
    mov     r9,r4
    mov     #1,r5
    DT_CALL 68
    extu.b  r0,r0
    tst     r0,r0
    bt      dt_out
    mov     #0,r0
    DT      72,r1
    mov     #0,r0
    mov.w   r0,@r1
dt_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_slide(const uint32_t *c);   lara/col/land.c M_Slide
! Sliding into the world: her way (sliding back: facing away), two clicks
! down at most; a ceiling; off edges; off the slope's end: a controlled drop
! or a fall forward, or (sliding back) a fall back, the slide's sound
! stopped; else sliding on at the floor, standing at the slope's end.
! c: 0 item  4 coll  8 &move_angle  12 &rot.y  16 &current_anim_state
! 20 LS(SLIDE_BACK)  24 NO_BAD_POS  28 -2 clicks  32 Lara_Col_GetInfo
! 36 Lara_Col_TestCeiling  40 deflect(item, coll)  44 LS(SLIDE)
! 48 can_drop(item, coll)  52 &goal_anim_state  56 LS(REACH)
! 60 Item_SwitchToAnim  64 LA(CONTROLLED_DROP)  68 &speed  72 LS(JUMP_FORWARD)
! 76 LA(FALL_START)  80 LS(FALL_BACK)  84 LA(FALL_BACK)  88 &gravity
! 92 &fall_speed  96 Lara_StopSlidingSFX  100 Lara_Col_TestSlide
! 104 Lara_Col_AlignToFloor  108 &coll->tilt.x  112 &coll->tilt.z
! 116 MAX_SLOPE  120 LS(STOP)
! r8 c  r9 item  r10 coll
    .macro SX off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SX_CALL off
    SX      \off,r0
    jsr     @r0
    nop
    .endm
    .macro SX_STATE st, an, fr      ! current and goal st, animation an
    SX      \st,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    SX      52,r1
    mov.w   r2,@r1
    mov     r9,r4
    SX      \an,r5
    mov     #\fr,r6
    SX_CALL 60
    .endm
    .text
    .align 2
    .global _dc_lara_col_slide
_dc_lara_col_slide:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r1             ! her way
    mov.w   @r1,r2
    mov.l   @(16,r8),r1
    mov.w   @r1,r1
    mov.l   @(20,r8),r3
    cmp/eq  r3,r1
    bf      1f
    mov     #-128,r0
    shll8   r0
    add     r0,r2
1:  mov.l   @(8,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! two clicks down at most
    add     #76,r2
    mov.l   @(24,r8),r1
    mov.l   r1,@r2
    mov.l   @(28,r8),r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    SX_CALL 32
    mov     r9,r4                   ! a ceiling
    mov     r10,r5
    SX_CALL 36
    extu.b  r0,r0
    tst     r0,r0
    bf      sx_out
    mov     r9,r4                   ! off edges
    mov     r10,r5
    SX_CALL 40
    mov.l   @r10,r1                 ! off the slope's end
    mov     #100,r2
    add     r2,r2
    cmp/gt  r2,r1
    bf      sx_on
    mov.l   @(16,r8),r1
    mov.w   @r1,r1
    mov.l   @(44,r8),r2
    cmp/eq  r2,r1
    bf      3f
    mov     r9,r4                   ! forward: a controlled drop
    mov     r10,r5
    SX_CALL 48
    extu.b  r0,r0
    tst     r0,r0
    bt      2f
    SX_STATE 56,64,2
    mov     #2,r0
    SX      68,r1
    mov     #2,r0
    mov.w   r0,@r1
    bra     4f
    nop
2:  SX_STATE 72,76,0                ! or a fall forward
    bra     4f
    nop
3:  SX_STATE 80,84,0                ! back: a fall back
4:  mov     #1,r0
    SX      88,r1
    mov     #1,r0
    mov.b   r0,@r1
    SX      92,r1
    mov     #0,r0
    mov.w   r0,@r1
    SX_CALL 96
    bra     sx_out
    nop
sx_on:
    mov     r9,r4                   ! sliding on, at the floor
    mov     r10,r5
    SX_CALL 100
    mov     r9,r4
    mov     r10,r5
    SX_CALL 104
    SX      116,r3                  ! the slope's end: she stands
    SX      108,r1
    mov.w   @r1,r1
    cmp/pz  r1
    bt      5f
    neg     r1,r1
5:  cmp/gt  r3,r1
    bt      sx_out
    SX      112,r1
    mov.w   @r1,r1
    cmp/pz  r1
    bt      6f
    neg     r1,r1
6:  cmp/gt  r3,r1
    bt      sx_out
    SX      120,r2
    SX      52,r1
    mov.w   r2,@r1
    SX_CALL 96
sx_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_sprint_roll(const uint32_t *c);   lara/col/land.c
! M_SprintRoll
! The sprint's roll into the world: her way (flying back: facing away), a
! step down, a low ceiling; off edges; a fall; her way again; on landing she
! stops or runs or dies, on the ground, at the floor, the next frame on;
! shifted, at the floor.
! c: 0 item  4 coll  8 &move_angle  12 &rot.y  16 &speed  20 NO_BAD_POS
! 24 -STEP_L  28 the ceiling  32 the flags  36 Lara_Col_GetInfo
! 40 Lara_Col_DeflectEdgeJump  44 Lara_Col_Fallen  48 &fall_speed
! 52 Lara_Col_LandedBad  56 LANDED_OK  60 LANDED_BAD  64 &water_status
! 68 LWS_WADE  72 &g_Input  76 &goal_anim_state  80 LS(STOP)  84 LS(RUN)
! 88 LS(DEATH)  92 &gravity  96 Lara_Col_AlignToFloor  100 Lara_Animate
! 104 Lara_Col_Shift
! r8 c  r9 item  r10 coll
    .macro SR off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SR_CALL off
    SR      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_col_sprint_roll
_dc_lara_col_sprint_roll:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(12,r8),r1             ! her way
    mov.w   @r1,r2
    mov.l   @(16,r8),r1
    mov.w   @r1,r1
    cmp/pz  r1
    bt      1f
    mov     #-128,r0
    shll8   r0
    add     r0,r2
1:  mov.l   @(8,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! a step down, a low ceiling
    add     #76,r2
    mov.l   @(20,r8),r1
    mov.l   r1,@r2
    mov.l   @(24,r8),r1
    mov.l   r1,@(4,r2)
    mov.l   @(28,r8),r1
    mov.l   r1,@(8,r2)
    mov.l   @(32,r8),r1             ! slopes as walls
    mov.w   @r1,r0
    or      #1,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    SR_CALL 36
    mov     r9,r4                   ! off edges
    mov     r10,r5
    SR_CALL 40
    mov     r9,r4                   ! a fall
    mov     r10,r5
    SR_CALL 44
    extu.b  r0,r0
    tst     r0,r0
    bf      sr_out
    mov.l   @(16,r8),r1             ! her way again
    mov.w   @r1,r1
    cmp/pz  r1
    bt      2f
    mov.l   @(12,r8),r1
    mov.w   @r1,r2
    mov.l   @(8,r8),r1
    mov.w   r2,@r1
2:  mov.l   @r10,r1                 ! landing
    cmp/pl  r1
    bt      sr_shift
    mov.l   @(48,r8),r1
    mov.w   @r1,r1
    cmp/pl  r1
    bf      sr_shift
    mov     r9,r4
    SR_CALL 52
    mov     r0,r3
    mov.l   @(56,r8),r1
    cmp/eq  r1,r3
    bf      3f
    SR      64,r1                   ! well: stops or runs
    mov.l   @r1,r1
    SR      68,r2
    cmp/eq  r2,r1
    bt      4f
    SR      72,r1
    mov.l   @r1,r0
    tst     #1,r0
    bt      4f
    tst     #64,r0
    bf      4f
    SR      84,r2
    bra     5f
    nop
4:  SR      80,r2
    bra     5f
    nop
3:  mov.l   @(60,r8),r1             ! badly: dies
    cmp/eq  r1,r3
    bf      6f
    SR      88,r2
5:  SR      76,r1
    mov.w   r2,@r1
6:  mov     #0,r0                   ! on the ground, at the floor
    mov.l   @(48,r8),r1
    mov.w   r0,@r1
    SR      92,r1
    mov     #0,r0
    mov.b   r0,@r1
    mov.l   @(16,r8),r1
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    SR_CALL 96
    mov     r9,r4                   ! the next frame on
    SR_CALL 100
sr_shift:
    mov     r10,r4                  ! shifted, at the floor
    SR_CALL 104
    mov     r9,r4
    mov     r10,r5
    SR_CALL 96
sr_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_monkey(const uint32_t *c);   lara/state/monkey.c
! M_MonkeyIdle (0), M_MonkeyForward (1), M_MonkeyShimmy (2), M_MonkeyTurn (3),
! M_MonkeyRoll (4)
! Hanging from monkey bars: no hit nor push (shimmying: once alive).
! Idle: under bars, held on (action, alive), the camera below; she looks.
! Forward: dead, idle; her way; on while forward is held; turning.
! Shimmying: the camera up; her way aside; idle when the step is let go;
! turning (with it). Turning: the camera up; dead, idle; on while held.
! Rolling: idle after; the camera up; round at the last frame, else the
! camera turning with it.
! c: 0 item  4 the mode  8 the flags  12 can_swing(item)  16 &g_Input
! 20 &hit_points  24 &target_angle  28 the hang's angle  32 &target_elevation
! 36 the hang's elevation  40 &look_mode  44 LOOK_MODE_RESTRICTED
! 48 Lara_Look_UpDown  52 &goal_anim_state  56 LS(MONKEY_IDLE)  60 &move_angle
! 64 &rot.y  68 LS(MONKEY_FORWARD)  72 &turn_rate  76 LARA_TURN_RATE
! 80 M_MONKEY_TURN  84 the bars' elevation  88 &current_anim_state
! 92 LS(MONKEY_LEFT)  96 &enable_monkey_bar_shimmy_turn  100 LS(MONKEY_TURN_LEFT)
! 104 LARA_LEAN_RATE  108 Item_TestFrameEqual  112 Interpolation_RememberItem
! 116 Item_GetRelativeFrame  120 the roll's step
! r8 c  r9 the mode  r10 the input
    .macro MK off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro MK_CALL off
    MK      \off,r0
    jsr     @r0
    nop
    .endm
    .macro MK_GOAL off
    MK      \off,r2
    mov.l   @(52,r8),r1
    mov.w   r2,@r1
    .endm
    .macro MK_UP                     ! the camera up
    MK      84,r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_monkey
_dc_lara_monkey:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    mov.l   @(16,r8),r1
    mov.l   @r1,r10
    mov     r9,r0                   ! no hit nor push (shimmying: alive)
    cmp/eq  #2,r0
    bf      1f
    mov.l   @(20,r8),r1
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    MK_GOAL 56
    bra     mk_out
    nop
1:  mov.l   @(8,r8),r1
    mov.w   @r1,r0
    mov     #-25,r2
    and     r2,r0
    mov.w   r0,@r1
    mov     r9,r0
    cmp/eq  #1,r0
    bt      mk_forward
    cmp/eq  #2,r0
    bt      mk_shimmy
    cmp/eq  #3,r0
    bt      mk_turn
    cmp/eq  #4,r0
    bt      mk_roll
    mov.l   @r8,r4                  ! idle: under bars
    mov.l   @(12,r8),r0
    jsr     @r0
    nop
    extu.b  r0,r0
    tst     r0,r0
    bt      2f
    mov     r10,r0                  ! held on, alive
    shlr8   r0
    tst     #2,r0
    bt      mk_out
    mov.l   @(20,r8),r1
    mov.w   @r1,r0
    cmp/pl  r0
    bf      mk_out
    mov.l   @(28,r8),r2             ! the camera below
    mov.l   @(24,r8),r1
    mov.w   r2,@r1
    mov.l   @(36,r8),r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
2:  mov.l   @(40,r8),r1             ! she looks
    mov.l   @r1,r1
    mov.l   @(44,r8),r2
    cmp/eq  r2,r1
    bt      mk_out
    mov     r10,r0
    shlr8   r0
    tst     #0x08,r0
    bt      mk_out
    mov.l   @(48,r8),r0
    jsr     @r0
    nop
    bra     mk_out
    nop
mk_forward:
    mov.l   @(20,r8),r1             ! dead: idle
    mov.w   @r1,r0
    cmp/pl  r0
    bt      3f
    MK_GOAL 56
    bra     mk_out
    nop
3:  MK      64,r1                   ! her way
    mov.w   @r1,r2
    mov.l   @(60,r8),r1
    mov.w   r2,@r1
    mov     r10,r0                  ! on while forward is held
    tst     #1,r0
    bt      4f
    MK_GOAL 68
    bra     mk_steer
    nop
4:  MK_GOAL 56
    bra     mk_steer
    nop
mk_shimmy:
    MK_UP
    MK      88,r1                   ! her way aside
    mov.w   @r1,r1
    MK      92,r2
    cmp/eq  r2,r1
    movt    r3                      ! left
    MK      64,r1
    mov.w   @r1,r2
    mov     #64,r0
    shll8   r0
    tst     r3,r3
    bt      5f
    neg     r0,r0
5:  add     r0,r2
    mov.l   @(60,r8),r1
    mov.w   r2,@r1
    mov     r10,r0                  ! the step let go: idle
    tst     r3,r3
    bt      6f
    shll    r0                      ! left: 16 to 32
6:  tst     #32,r0
    bf      7f
    MK_GOAL 56
7:  MK      96,r1                   ! turning, with it
    mov.b   @r1,r0
    tst     r0,r0
    bt      mk_out
mk_steer:
    MK      72,r3
    mov.w   @r3,r1
    MK      76,r2
    MK      80,r4
    mov     r10,r0
    tst     #4,r0
    bt      8f
    sub     r2,r1
    neg     r4,r4
    cmp/gt  r1,r4
    bf      9f
    bra     9f
    mov     r4,r1
8:  tst     #8,r0
    bt      mk_out
    add     r2,r1
    cmp/gt  r4,r1
    bf      9f
    mov     r4,r1
9:  bra     mk_out
    mov.w   r1,@r3
mk_turn:
    MK_UP
    mov.l   @(20,r8),r1             ! dead: idle
    mov.w   @r1,r0
    cmp/pl  r0
    bt      10f
    MK_GOAL 56
    bra     mk_out
    nop
10: MK      88,r1                   ! on while held
    mov.w   @r1,r1
    MK      100,r2
    cmp/eq  r2,r1
    movt    r3
    MK      64,r4
    mov.w   @r4,r1
    MK      104,r2
    tst     r3,r3
    bt      11f
    neg     r2,r2
11: add     r2,r1
    mov.w   r1,@r4
    mov     r10,r0
    tst     r3,r3
    bt      12f
    shll    r0                      ! left: 4 to 8
12: tst     #8,r0
    bf      mk_out
    MK_GOAL 56
    bra     mk_out
    nop
mk_roll:
    MK_GOAL 56                      ! idle after
    MK_UP
    mov.l   @r8,r4                  ! round at the last frame
    mov     #-1,r5
    MK_CALL 108
    extu.b  r0,r0
    tst     r0,r0
    bt      13f
    MK      64,r1
    mov.w   @r1,r2
    mov     #-128,r3
    shll8   r3
    add     r3,r2
    mov.w   r2,@r1
    mov.l   @r8,r4
    MK_CALL 112
    bra     mk_out
    nop
13: mov.l   @r8,r4                  ! the camera turning with it
    MK_CALL 116
    mov     r0,r3
    MK      120,r1
    muls.w  r1,r3
    sts     macl,r2
    mov.l   @(24,r8),r1
    mov.w   r2,@r1
mk_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_pole(const uint32_t *c);   lara/state/pole.c M_Default (mode 0),
! M_PoleSpin (1)
! On a pole: no hit nor push. Spinning round it: on while the way and
! action are held (not forward nor back, alive), else back to holding on.
! c: 0 the mode  4 the flags  8 &current_anim_state  12 LS(POLE_LEFT)
! 16 &g_Input  20 &hit_points  24 &goal_anim_state  28 LS(POLE_IDLE)
! 32 &rot.y  36 the turn rate
    .text
    .align 2
    .global _dc_lara_pole
_dc_lara_pole:
    mov.l   @(4,r4),r1              ! no hit nor push
    mov.w   @r1,r0
    mov     #-25,r2
    and     r2,r0
    mov.w   r0,@r1
    mov.l   @r4,r0
    tst     r0,r0
    bt      9f
    mov.l   @(8,r4),r1              ! spinning
    mov.w   @r1,r1
    mov.l   @(12,r4),r2
    cmp/eq  r2,r1
    movt    r3                      ! left
    mov.l   @(16,r4),r1
    mov.l   @r1,r5                  ! the input
    mov     r5,r0
    tst     r3,r3
    bt      1f
    shll    r0                      ! left: 4 to 8
1:  tst     #8,r0                   ! the way held
    bt      2f
    mov     r5,r0                   ! action held
    shlr8   r0
    tst     #2,r0
    bt      2f
    mov     r5,r0                   ! not forward nor back
    tst     #3,r0
    bf      2f
    mov.l   @(20,r4),r1             ! alive
    mov.w   @r1,r0
    cmp/pl  r0
    bf      2f
    mov.l   @(32,r4),r1             ! round it
    mov.w   @r1,r2
    mov.l   @(36,r4),r0
    tst     r3,r3
    bf      3f
    neg     r0,r0
3:  add     r0,r2
    rts
    mov.w   r2,@r1
2:  mov.l   @(28,r4),r2             ! holding on
    mov.l   @(24,r4),r1
    mov.w   r2,@r1
9:  rts
    nop

! void dc_lara_rope(const uint32_t *c);   lara/state/rope.c M_RopeIdle (0),
! M_RopeTurnLeft (1), M_RopeTurnRight (2), M_RopeClimb (3), M_RopeSlide (4)
! On a rope: let go of action, she falls off. Holding: she looks. Turning:
! round it while the way is held, else holding. Climbing (a roll: off):
! up a segment pair each cycle, holding at the top or when forward is let
! go. Sliding down: eased in segment by segment, holding at the bottom or
! when back is let go.
! c: 0 item  4 the mode  8 &g_Input  12 Lara_Rope_FallOff  16 Lara_Look_UpDown
! 20 &rope.y_rot  24 the turn rate  28 &goal_anim_state  32 LS(ROPE_IDLE)
! 36 &target_angle  40 the climb's angle  44 Item_GetAnim  48 &frame_num
! 52 &rope.segment  56 the top segment  60 &rope.count  64 &rope.flag
! 68 &rope.offset  72 &rope.down_vel  76 Rope_Get  80 &rope.index
! 84 the segments' offset in ROPE  88 Item_TestAnimEqual  92 LA(ROPE_DOWN)
! 96 the bottom segment
! ANIM: 28 frame_base  30 frame_end
! r8 c  r9 the mode  r10 the input
    .macro RP off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro RP_CALL off
    RP      \off,r0
    jsr     @r0
    nop
    .endm
    .macro RP_IDLE
    RP      32,r2
    mov.l   @(28,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_rope
_dc_lara_rope:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    mov.l   @(8,r8),r1
    mov.l   @r1,r10
    mov     r9,r0
    cmp/eq  #3,r0
    bt      rp_climb
    mov     r10,r0                  ! let go: off
    shlr8   r0
    tst     #2,r0
    bf      1f
    mov.l   @r8,r4
    RP_CALL 12
    mov     r9,r0
    tst     r0,r0
    bf      rp_out                  ! (holding still looks)
    bra     2f
    nop
1:  mov     r9,r0
    tst     r0,r0
    bt      2f
    cmp/eq  #4,r0
    bt      rp_slide
    mov.l   @(20,r8),r3             ! turning round it
    mov.w   @r3,r1
    mov.l   @(24,r8),r2
    mov     r9,r0
    cmp/eq  #1,r0
    bf      3f
    mov     r10,r0
    tst     #4,r0
    bt      rp_hold
    add     r2,r1
    bra     rp_out
    mov.w   r1,@r3
3:  mov     r10,r0
    tst     #8,r0
    bt      rp_hold
    sub     r2,r1
    bra     rp_out
    mov.w   r1,@r3
2:  mov     r10,r0                  ! holding: she looks
    shlr8   r0
    tst     #0x08,r0
    bt      rp_out
    RP_CALL 16
    bra     rp_out
    nop
rp_climb:
    mov     r10,r0                  ! a roll: off
    shlr8   r0
    tst     #0x10,r0
    bt      4f
    mov.l   @r8,r4
    RP_CALL 12
    bra     rp_out
    nop
4:  bsr     rp_angle
    nop
    bsr     rp_cycle                ! up a pair each cycle
    nop
    tst     r0,r0
    bt      5f
    mov.l   @(52,r8),r1
    mov.w   @r1,r2
    add     #-2,r2
    mov.w   r2,@r1
5:  mov     r10,r0                  ! the top, or forward let go
    tst     #1,r0
    bt      rp_hold
    mov.l   @(52,r8),r1
    mov.w   @r1,r1
    mov.l   @(56,r8),r2
    cmp/gt  r2,r1
    bt      rp_out
rp_hold:
    RP_IDLE
    bra     rp_out
    nop
rp_slide:
    bsr     rp_angle
    nop
    RP      64,r3                   ! eased in
    mov.b   @r3,r0
    mov     r0,r4                   ! the flag
    mov.l   @(60,r8),r1
    mov.l   @r1,r2                  ! the count
    tst     r2,r2
    bt      6f
    tst     r4,r4
    bf      7f
    add     #1,r2                   ! on in the segment
    mov.l   r2,@r1
    RP      68,r5
    mov.l   @r5,r7
    RP      72,r6
    mov.l   @r6,r6
    add     r6,r7
    mov.l   r7,@r5
    tst     r2,r2
    bf      rp_out
    mov     #1,r0
    bra     rp_out
    mov.b   r0,@r3
6:  tst     r4,r4                   ! a new segment
    bf      7f
    RP      80,r1
    mov.w   @r1,r4
    RP_CALL 76
    mov     r0,r5
    RP      84,r1
    add     r1,r5                   ! the segments
    mov.l   @(52,r8),r1
    mov.w   @r1,r1
    mov     r1,r2
    shll    r2
    add     r1,r2
    shll2   r2                      ! * 12
    add     r2,r5
    mov.l   @(4,r5),r1              ! this one's y
    mov.l   @(16,r5),r2             ! the next's
    sub     r1,r2
    shlr16  r2
    shlr    r2                      ! >> 17
    RP      72,r1
    mov.l   r2,@r1                  ! down_vel
    RP      68,r1
    mov.l   r2,@r1                  ! offset = 0 + down_vel
    mov     #0,r0
    mov.l   @(60,r8),r1
    mov.l   r0,@r1
    RP      64,r1
    mov     #1,r0
    bra     rp_out
    mov.b   r0,@r1
7:  mov.l   @r8,r4                  ! down a segment each cycle
    RP      92,r5
    RP_CALL 88
    extu.b  r0,r0
    tst     r0,r0
    bt      8f
    bsr     rp_cycle
    nop
    tst     r0,r0
    bt      8f
    RP      64,r1
    mov     #0,r0
    mov.b   r0,@r1
    mov.l   @(52,r8),r1
    mov.w   @r1,r2
    add     #1,r2
    mov.w   r2,@r1
    RP      68,r1
    mov     #0,r0
    mov.l   r0,@r1
8:  mov     r10,r0                  ! the bottom, or back let go
    tst     #2,r0
    bt      rp_hold
    mov.l   @(52,r8),r1
    mov.w   @r1,r1
    RP      96,r2
    cmp/ge  r2,r1
    bt      rp_hold
rp_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! The camera at the climb's angle.
rp_angle:
    mov.l   @(40,r8),r2
    mov.l   @(36,r8),r1
    rts
    mov.w   r2,@r1

! r0 1 when the animation was at its end, now back at its start.
rp_cycle:
    sts.l   pr,@-r15
    mov.l   @r8,r4
    RP_CALL 44
    mov.w   @(30,r0),r0
    mov     r0,r2                   ! frame_end
    mov.l   @r8,r4
    RP_CALL 44
    mov     r0,r3
    mov.l   @(48,r8),r1
    mov.w   @r1,r0
    cmp/eq  r2,r0
    bf      1f
    mov     r3,r0
    mov.w   @(28,r0),r0             ! frame_base
    mov.w   r0,@r1
    mov     #1,r0
    lds.l   @r15+,pr
    rts
    nop
1:  mov     #0,r0
    lds.l   @r15+,pr
    rts
    nop

! void dc_lara_col_pole(const uint32_t *c);   lara/col/pole.c M_PoleIdle (0),
! M_PoleUp (1), M_PoleDown (2)
! On a pole, into the world: (holding: dead, she falls fast); no hit nor
! push; holding: the hands free at the jump's release; at rest: her
! collision, and held on she turns, looks, climbs (room above), slides down
! (floor below, from still), or jumps back; let go: she stands, or falls
! off it. Climbing: she looks; held on while there is room. Sliding down:
! she looks; held on; her collision; at the floor she holds on; turning;
! faster, or slowing at the end, its sound, down.
! c: 0 item  4 coll  8 the mode  12 &hit_points  16 &goal_anim_state
! 20 LS(FAST_FALL)  24 the flags  28 Item_TestAnimEqual  32 LA(POLE_JUMP)
! 36 Item_TestFrameEqual  40 &gun_status  44 LGS_ARMLESS  48 LA(POLE_IDLE)
! 52 NO_BAD_POS  56 M_BAD_NEG  60 M_BAD_CEILING  64 M_RADIUS  68 &move_angle
! 72 &rot.y  76 Lara_Col_GetInfo  80 &g_Input  84 LS(POLE_IDLE)  88 LS(POLE_LEFT)
! 92 LS(POLE_RIGHT)  96 Lara_Look_UpDown  100 clearance(item)  104 the room above
! 108 LS(POLE_UP)  112 LS(POLE_DOWN)  116 &m_SlideVelocity  120 LS(JUMP_BACK)
! 124 LS(STOP)  128 let_go(item)  132 snap(item)  136 the turn rate
! 140 LA(POLE_CLIMB_DOWN_TO_IDLE)  144 the deceleration  148 the acceleration
! 152 the most speed  156 Sound_Effect  160 SFX_LARA_POLE_LOOP  164 &pos
! 168 SPM_NORMAL  172 &pos.y
! r8 c  r9 item  r10 coll  r11 the mode
    .macro PL off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro PL_CALL off
    PL      \off,r0
    jsr     @r0
    nop
    .endm
    .macro PL_GOAL off
    PL      \off,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    .endm
    .macro PL_INPUT                  ! r0: the input
    PL      80,r1
    mov.l   @r1,r0
    .endm
    .macro PL_ANIM off               ! the animation c[off] -> T when not
    mov     r9,r4
    PL      \off,r5
    PL_CALL 28
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .text
    .align 2
    .global _dc_lara_col_pole
_dc_lara_col_pole:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    tst     r11,r11                 ! holding: dead, she falls fast
    bf      1f
    mov.l   @(12,r8),r1
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    PL_GOAL 20
    bra     pl_out
    nop
1:  mov.l   @(24,r8),r1             ! no hit nor push
    mov.w   @r1,r0
    mov     #-25,r2
    and     r2,r0
    mov.w   r0,@r1
    tst     r11,r11
    bf      pl_moving
    PL_ANIM 32                      ! the hands free at the release
    bt      2f
    mov.l   @r8,r4
    mov     r9,r4
    mov     #-2,r5
    PL_CALL 36
    extu.b  r0,r0
    tst     r0,r0
    bt      2f
    PL      44,r2
    mov.l   @(40,r8),r1
    mov.l   r2,@r1
2:  PL_ANIM 48                      ! at rest
    bt      pl_out
    bsr     pl_coll
    PL      60,r6
    PL_INPUT                        ! held on
    shlr8   r0
    tst     #2,r0
    bt      pl_let_go
    PL_GOAL 84
    PL_INPUT
    tst     #4,r0
    bt      3f
    PL_GOAL 88
    bra     4f
    nop
3:  tst     #8,r0
    bt      4f
    PL_GOAL 92
4:  PL_INPUT                        ! she looks
    shlr8   r0
    tst     #0x08,r0
    bt      5f
    PL_CALL 96
5:  PL_INPUT
    tst     #1,r0
    bt      6f
    mov     r9,r4                   ! climbs, room above
    PL_CALL 100
    mov     r0,r3
    PL      104,r2
    cmp/gt  r2,r3
    bf      7f
    PL_GOAL 108
    bra     7f
    nop
6:  tst     #2,r0                   ! slides down, floor below
    bt      7f
    mov.l   @r10,r1
    cmp/pl  r1
    bf      7f
    PL_GOAL 112
    PL      116,r1
    mov     #0,r0
    mov.l   r0,@r1
7:  PL_INPUT                        ! jumps back
    shlr8   r0
    tst     #1,r0
    bt      pl_out
    PL_GOAL 120
    bra     pl_out
    nop
pl_let_go:
    mov.l   @r10,r1                 ! let go: stands, or falls off
    cmp/pl  r1
    bt      8f
    PL_GOAL 124
    bra     pl_out
    nop
8:  PL_GOAL 20
    mov     r9,r4
    PL_CALL 128
    bra     pl_out
    nop
pl_moving:
    PL_INPUT                        ! she looks
    shlr8   r0
    tst     #0x08,r0
    bt      9f
    PL_CALL 96
9:  mov     r11,r0
    cmp/eq  #1,r0
    bf      pl_down
    PL_INPUT                        ! climbing: held on, room above
    tst     #1,r0
    bt      10f
    shlr8   r0
    tst     #2,r0
    bt      10f
    mov.l   @(12,r8),r1
    mov.w   @r1,r0
    cmp/pl  r0
    bf      10f
    mov     r9,r4
    PL_CALL 100
    mov     r0,r3
    PL      104,r2
    cmp/ge  r2,r3
    bt      pl_out
10: PL_GOAL 84
    bra     pl_out
    nop
pl_down:
    PL_INPUT                        ! sliding down: held on
    tst     #2,r0
    bt      11f
    shlr8   r0
    tst     #2,r0
    bt      11f
    mov.l   @(12,r8),r1
    mov.w   @r1,r0
    cmp/pl  r0
    bt      12f
11: PL_GOAL 84
12: bsr     pl_coll
    mov     #0,r6
    mov.l   @r10,r1                 ! at the floor she holds on
    cmp/pz  r1
    bt      13f
    mov     r9,r4
    PL_CALL 132
    PL_GOAL 84
    PL      116,r1
    mov     #0,r0
    mov.l   r0,@r1
13: PL_INPUT                        ! turning
    PL      72,r3
    mov.w   @r3,r1
    PL      136,r2
    PL_INPUT
    tst     #4,r0
    bt      14f
    add     r2,r1
    bra     15f
    mov.w   r1,@r3
14: tst     #8,r0
    bt      15f
    sub     r2,r1
    mov.w   r1,@r3
15: PL_ANIM 140                     ! faster, or slowing at the end
    PL      116,r3
    mov.l   @r3,r1
    bt      16f
    PL      144,r2
    bra     17f
    sub     r2,r1
16: PL      148,r2
    add     r2,r1
17: cmp/pz  r1
    bt      18f
    mov     #0,r1
18: PL      152,r2
    cmp/gt  r2,r1
    bf      19f
    mov     r2,r1
19: mov.l   r1,@r3
    PL      160,r4                  ! its sound
    PL      164,r5
    PL      168,r6
    PL_CALL 156
    PL      116,r1                  ! down
    mov.l   @r1,r1
    shar    r1
    shar    r1
    shar    r1
    shar    r1
    shar    r1
    shar    r1
    shar    r1
    shar    r1
    PL      172,r3
    mov.l   @r3,r2
    add     r1,r2
    mov.l   r2,@r3
pl_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! Her pole collision, the ceiling r6: any step up, a step down, her radius,
! slopes as walls, facing her way.
pl_coll:
    sts.l   pr,@-r15
    mov     r10,r2
    add     #72,r2
    PL      64,r1
    mov.l   r1,@r2
    PL      52,r1
    mov.l   r1,@(4,r2)
    PL      56,r1
    mov.l   r1,@(8,r2)
    mov.l   r6,@(12,r2)
    PL      24,r1
    mov.w   @r1,r0
    or      #1,r0
    mov.w   r0,@r1
    PL      72,r1
    mov.w   @r1,r2
    PL      68,r1
    mov.w   r2,@r1
    mov     r9,r4
    mov     r10,r5
    PL_CALL 76
    lds.l   @r15+,pr
    rts
    nop

! void dc_lara_col_rope_idle(const uint32_t *c);   lara/col/rope.c M_RopeIdle
! Holding a rope: let go of action, she falls off; the swing kept; a swing
! started (sprint: from its neutral frame), a climb (below the top), a slide
! (above the bottom, eased in afresh), or a turn.
! c: 0 item  4 &g_Input  8 Lara_Rope_FallOff  12 Lara_Rope_UpdateSwing
! 16 the swing's neutral frame << 8 (swing_frame())  20 &rope.d_frame
! 24 &rope.frame  28 &goal_anim_state  32 LS(ROPE_FORWARD)  36 &rope.segment
! 40 the top segment  44 LS(ROPE_CLIMB)  48 the bottom segment
! 52 LS(ROPE_SLIDE)  56 &rope.flag  60 &rope.count  64 LS(ROPE_LEFT)
! 68 LS(ROPE_RIGHT)
! r8 c  r9 the input
    .macro RI off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .text
    .align 2
    .global _dc_lara_col_rope_idle
_dc_lara_col_rope_idle:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r1
    mov.l   @r1,r9
    mov     r9,r0                   ! let go: off
    shlr8   r0
    tst     #2,r0
    bf      1f
    mov.l   @r8,r4
    mov.l   @(8,r8),r0
    jsr     @r0
    nop
    bra     ri_out
    nop
1:  mov.l   @r8,r4                  ! the swing kept
    mov.l   @(12,r8),r0
    jsr     @r0
    nop
    mov     r9,r0                   ! a swing started
    shlr8   r0
    tst     #0x20,r0
    bt      2f
    mov.l   @(16,r8),r0
    jsr     @r0
    nop
    mov.l   @(20,r8),r1
    mov.l   r0,@r1
    mov.l   @(24,r8),r1
    mov.l   r0,@r1
    mov.l   @(32,r8),r2
    bra     ri_goal
    nop
2:  mov.l   @(36,r8),r1             ! the segment
    mov.w   @r1,r3
    mov     r9,r0
    tst     #1,r0                   ! a climb, below the top
    bt      3f
    mov.l   @(40,r8),r1
    cmp/gt  r1,r3
    bf      3f
    mov.l   @(44,r8),r2
    bra     ri_goal
    nop
3:  mov     r9,r0                   ! a slide, above the bottom
    tst     #2,r0
    bt      4f
    mov.l   @(48,r8),r1
    cmp/ge  r1,r3
    bt      4f
    mov     #0,r0
    mov.l   @(56,r8),r1
    mov.b   r0,@r1
    mov.l   @(60,r8),r1
    mov.l   r0,@r1
    mov.l   @(52,r8),r2
    bra     ri_goal
    nop
4:  mov     r9,r0                   ! a turn
    tst     #4,r0
    bt      5f
    RI      64,r2
    bra     ri_goal
    nop
5:  tst     #8,r0
    bt      ri_out
    RI      68,r2
ri_goal:
    mov.l   @(28,r8),r1
    mov.w   r2,@r1
ri_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_monkey(const uint32_t *c);   lara/col/monkey.c
! M_MonkeyForward (mode 0; M_MonkeyRoll goes through it), M_MonkeySide (1),
! M_MonkeyTurn (2)
! Hanging from bars into the world: let go of action or off the bars (but
! rolling), she falls; held: in the air still. Forward: her collision; a
! wall or a step in the ceiling: back to idle; the edge deflects her (with
! it); the camera up. Aside: stopped; the way aside tested: on, or idle.
! Turning: stopped; her collision. Each: snapped under the bars.
! c: 0 item  4 coll  8 the mode  12 &current_anim_state  16 LS(MONKEY_ROLL)
! 20 &g_Input  24 swing(item)  28 fall(item)  32 &gravity  36 &fall_speed
! 40 &speed  44 info(item, coll, angle, bad_neg, walls)  48 &rot.y
! 52 NO_BAD_NEG  56 &coll->coll_type  60 the ceiling's step
! 64 Item_SwitchToAnim  68 LA(MONKEY_IDLE)  72 LS(MONKEY_IDLE)
! 76 &goal_anim_state  80 Lara_Col_MonkeySwingSnap  84 &edge_deflect
! 88 Lara_Col_Shift  92 LARA_DEFLECT_ANGLE  96 &target_elevation
! 100 the bars' elevation  104 LS(MONKEY_RIGHT)  108 side(item, coll, d, right)
! 112 &move_angle  116 -STEPUP_HEIGHT
! COLL_INFO: 4 side_mid.ceiling  16 side_front.ceiling  52 side_left2.ceiling
! 64 side_right2.ceiling
! r8 c  r9 item  r10 coll  r11 the mode
    .macro MC off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro MC_CALL off
    MC      \off,r0
    jsr     @r0
    nop
    .endm
    .macro MC_IDLE                   ! back to idle, snapped
    mov     r9,r4
    MC      68,r5
    mov     #0,r6
    MC_CALL 64
    MC      72,r2
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
    MC      76,r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_monkey
_dc_lara_col_monkey:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r11
    tst     r11,r11                 ! rolling: held regardless
    bf      1f
    mov.l   @(12,r8),r1
    mov.w   @r1,r1
    mov.l   @(16,r8),r2
    cmp/eq  r2,r1
    bt      2f
1:  mov.l   @(20,r8),r1             ! let go, or off the bars: she falls
    mov.l   @r1,r0
    shlr8   r0
    tst     #2,r0
    bt      3f
    mov     r9,r4
    MC_CALL 24
    extu.b  r0,r0
    tst     r0,r0
    bf      2f
3:  mov     r9,r4
    MC_CALL 28
    bra     mc_out
    nop
2:  mov     #0,r0                   ! in the air still
    mov.l   @(32,r8),r1
    mov.b   r0,@r1
    mov.l   @(36,r8),r1
    mov.w   r0,@r1
    mov     r11,r0
    tst     r0,r0
    bt      mc_forward
    mov     #0,r0                   ! stopped
    mov.l   @(40,r8),r1
    mov.w   r0,@r1
    mov     r11,r0
    cmp/eq  #1,r0
    bt      mc_side
    mov     r9,r4                   ! turning: her collision
    mov     r10,r5
    mov.l   @(48,r8),r1
    mov.w   @r1,r6
    MC      116,r7
    mov     #1,r0
    mov.l   r0,@-r15
    MC_CALL 44
    add     #4,r15
    bra     mc_snap
    nop
mc_forward:
    mov     r9,r4                   ! her collision
    mov     r10,r5
    mov.l   @(48,r8),r1
    mov.w   @r1,r6
    mov.l   @(52,r8),r7
    mov     #0,r0
    mov.l   r0,@-r15
    MC_CALL 44
    add     #4,r15
    mov.l   @(56,r8),r1             ! a wall, or a step in the ceiling
    mov.w   @r1,r0
    cmp/eq  #1,r0
    bt      4f
    mov.l   @(4,r10),r1
    mov.l   @(16,r10),r2
    sub     r2,r1
    cmp/pz  r1
    bt      5f
    neg     r1,r1
5:  mov.l   @(60,r8),r2
    cmp/gt  r2,r1
    bf      6f
4:  MC_IDLE
    bra     mc_snap
    nop
6:  MC      84,r1                   ! the edge deflects her
    mov.b   @r1,r0
    tst     r0,r0
    bt      9f
    mov.l   @(4,r10),r1             ! left
    mov.l   @(52,r10),r2
    sub     r2,r1
    cmp/pz  r1
    bt      7f
    neg     r1,r1
7:  mov.l   @(60,r8),r2
    cmp/gt  r2,r1
    bf      8f
    mov     r10,r4
    MC_CALL 88
    MC      92,r2
    bra     10f
    nop
8:  mov     r10,r1                  ! right
    add     #64,r1
    mov.l   @r1,r2
    mov.l   @(4,r10),r1
    sub     r2,r1
    cmp/pz  r1
    bt      11f
    neg     r1,r1
11: mov.l   @(60,r8),r2
    cmp/gt  r2,r1
    bf      9f
    mov     r10,r4
    MC_CALL 88
    MC      92,r2
    neg     r2,r2
10: mov.l   @(48,r8),r1
    mov.w   @r1,r3
    add     r2,r3
    mov.w   r3,@r1
9:  MC      100,r2                  ! the camera up
    MC      96,r1
    mov.w   r2,@r1
    bra     mc_snap
    nop
mc_side:
    mov.l   @(12,r8),r1             ! the way aside tested
    mov.w   @r1,r1
    MC      104,r2
    cmp/eq  r2,r1
    movt    r11                     ! right
    mov     #64,r6
    shll8   r6                      ! 90
    tst     r11,r11
    bf      12f
    neg     r6,r6
12: mov     r6,r3
    mov.l   r3,@-r15
    mov     r9,r4
    mov     r10,r5
    mov     r11,r7
    MC_CALL 108
    mov.l   @r15+,r3
    extu.b  r0,r0
    tst     r0,r0
    bt      13f
    mov.l   @(48,r8),r1             ! on
    mov.w   @r1,r2
    add     r3,r2
    MC      112,r1
    mov.w   r2,@r1
    MC      100,r2
    MC      96,r1
    mov.w   r2,@r1
    bra     mc_snap
    nop
13: MC_IDLE                         ! or idle
mc_snap:
    mov     r9,r4
    MC_CALL 80
mc_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_hang(const uint32_t *c);   lara/state/climb.c M_Hang (0),
! M_Shimmy (1), M_StanceLadder (2), M_SideLadder (3), M_UpDownLadder (4)
! Hanging: dead, she lets go to stand; she looks; no hit nor push; the
! camera below; (a corner being taken: nothing more) a shimmy either way.
! Shimmying: no hit nor push; the camera below; hanging when let go.
! On a ladder: no hit nor push; the camera; she looks; she climbs aside,
! or jumps back off it. Aside on it: the camera to that side; back to the
! stance when let go. Up or down it: the camera for it (at the top: centred).
! c: 0 item  4 the mode  8 the flags  12 &hit_points  16 &goal_anim_state
! 20 LS(STOP)  24 &look_mode  28 LOOK_MODE_RESTRICTED  32 Lara_Look_UpDown
! 36 &g_Input  40 &target_angle  44 the hang's angle  48 &target_elevation
! 52 the hang's elevation  56 Lara_Col_IsCornerShimmyActive
! 60 Lara_Col_GetShimmyState  64 LS_SHIMMY_LEFT  68 LS_SHIMMY_RIGHT
! 72 &current_anim_state  76 LS(SHIMMY_LEFT)  80 LS(HANG)
! 84 the stance's elevation  88 LS(CLIMB_LEFT)  92 LS(CLIMB_RIGHT)
! 96 &move_angle  100 &rot.y  104 LS(JUMP_BACK)  108 &gun_status
! 112 LGS_ARMLESS  116 left's angle  120 left's elevation  124 right's angle
! 128 right's elevation  132 LS(CLIMB_STANCE)  136 LS(CLIMBING)
! 140 climbing's elevation  144 LS(CLIMB_DOWN)  148 down's elevation
! 152 LS(CLIMB_END)  156 &g_Camera.flags  160 CF_FOLLOW_CENTRE
! 164 the top's angle
! r8 c  r9 the mode  r10 the input
    .macro HG off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro HG_CALL off
    HG      \off,r0
    jsr     @r0
    nop
    .endm
    .macro HG_W16 addr, val          ! *(int16)c[addr] = c[val]
    HG      \val,r2
    HG      \addr,r1
    mov.w   r2,@r1
    .endm
    .macro HG_INPUT
    mov.l   @(36,r8),r1
    mov.l   @r1,r10
    .endm
    .text
    .align 2
    .global _dc_lara_hang
_dc_lara_hang:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    HG_INPUT
    tst     r9,r9
    bf      hg_flags
    mov.l   @(12,r8),r1             ! hanging: dead, she lets go
    mov.w   @r1,r0
    cmp/pl  r0
    bt      1f
    HG_W16  16,20
    bra     hg_out
    nop
1:  mov.l   @(24,r8),r1             ! she looks
    mov.l   @r1,r1
    mov.l   @(28,r8),r2
    cmp/eq  r2,r1
    bt      hg_flags
    mov     r10,r0
    shlr8   r0
    tst     #0x08,r0
    bt      hg_flags
    HG_CALL 32
    HG_INPUT
hg_flags:
    mov.l   @(8,r8),r1              ! no hit nor push
    mov.w   @r1,r0
    mov     #-25,r2
    and     r2,r0
    mov.w   r0,@r1
    mov     r9,r0
    cmp/eq  #2,r0
    bt      hg_stance
    cmp/eq  #3,r0
    bt      hg_side
    cmp/eq  #4,r0
    bt      hg_updown
    HG_W16  40,44                   ! the camera below
    HG_W16  48,52
    mov     r9,r0
    cmp/eq  #1,r0
    bt      hg_shimmy
    HG_CALL 56                      ! a corner being taken
    extu.b  r0,r0
    tst     r0,r0
    bf      hg_out
    mov     r10,r0                  ! a shimmy either way
    tst     #0x14,r0
    bt      2f
    HG      64,r4
    bra     3f
    nop
2:  tst     #0x28,r0
    bt      hg_out
    HG      68,r4
3:  HG_CALL 60
    mov     r0,r2
    mov.l   @(16,r8),r1
    bra     hg_out
    mov.w   r2,@r1
hg_shimmy:
    HG      72,r1                   ! hanging when let go
    mov.w   @r1,r1
    HG      76,r2
    cmp/eq  r2,r1
    mov     r10,r0
    bf      4f
    tst     #0x14,r0
    bf      hg_out
    bra     5f
    nop
4:  tst     #0x28,r0
    bf      hg_out
5:  HG_W16  16,80
    bra     hg_out
    nop
hg_stance:
    HG_W16  48,84                   ! the camera
    mov     r10,r0                  ! she looks
    shlr8   r0
    tst     #0x08,r0
    bt      6f
    HG_CALL 32
    HG_INPUT
6:  HG      100,r1
    mov.w   @r1,r3                  ! rot.y
    mov     r10,r0
    tst     #0x14,r0                ! aside: left
    bt      7f
    HG_W16  16,88
    mov     #-64,r0
    bra     8f
    shll8   r0
7:  mov     r10,r0
    tst     #0x28,r0                ! right
    bt      9f
    HG_W16  16,92
    mov     #64,r0
    bra     8f
    shll8   r0
9:  mov     r10,r0                  ! jumps back off it
    shlr8   r0
    tst     #1,r0
    bt      hg_out
    HG_W16  16,104
    HG      112,r2
    HG      108,r1
    mov.l   r2,@r1
    mov     #-128,r0
    shll8   r0
8:  add     r0,r3
    HG      96,r1
    bra     hg_out
    mov.w   r3,@r1
hg_side:
    HG      72,r1                   ! aside: the camera to that side
    mov.w   @r1,r1
    HG      88,r2
    cmp/eq  r2,r1
    bf      10f
    HG_W16  40,116
    HG_W16  48,120
    mov     r10,r0
    tst     #0x14,r0
    bf      hg_out
    bra     11f
    nop
10: HG_W16  40,124
    HG_W16  48,128
    mov     r10,r0
    tst     #0x28,r0
    bf      hg_out
11: HG_W16  16,132                  ! back to the stance
    bra     hg_out
    nop
hg_updown:
    HG      72,r1                   ! up or down: the camera
    mov.w   @r1,r3
    HG      136,r2
    cmp/eq  r2,r3
    bf      12f
    HG_W16  48,140
    bra     hg_out
    nop
12: HG      144,r2
    cmp/eq  r2,r3
    bf      13f
    HG_W16  48,148
    bra     hg_out
    nop
13: HG      152,r2
    cmp/eq  r2,r3
    bf      hg_out
    HG      160,r2                  ! the top: centred
    HG      156,r1
    mov.l   r2,@r1
    HG_W16  40,164
hg_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_reach(const uint32_t *c);   lara/col/jump.c M_Reach
! Reaching in a jump: in the air (but on a rope); facing her way, no step
! down, a jump's ceiling; a hang caught; slid along edges; on landing (not
! above an abyss): she stops or dies, on the ground, at the floor.
! c: 0 item  4 coll  8 &rope.index  12 NO_ROPE  16 &gravity  20 &move_angle
! 24 &rot.y  28 NO_BAD_POS  32 the jump's ceiling  36 Lara_Col_GetInfo
! 40 hang(item, coll)  44 slide_edge(item, coll)  48 &fall_speed
! 52 abyss(item, coll)  56 Lara_Col_LandedBad  60 LANDED_OK  64 LANDED_BAD
! 68 &goal_anim_state  72 LS(STOP)  76 LS(DEATH)  80 Lara_Col_AlignToFloor
! r8 c  r9 item  r10 coll
    .macro RC off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro RC_CALL off
    RC      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_col_reach
_dc_lara_col_reach:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r1              ! in the air, but on a rope
    mov.w   @r1,r1
    mov.l   @(12,r8),r2
    cmp/eq  r2,r1
    bf      1f
    mov     #1,r0
    mov.l   @(16,r8),r1
    mov.b   r0,@r1
1:  mov.l   @(24,r8),r1             ! facing her way
    mov.w   @r1,r2
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    mov     r10,r2                  ! no step down, a jump's ceiling
    add     #76,r2
    mov.l   @(28,r8),r1
    mov.l   r1,@r2
    mov     #0,r0
    mov.l   r0,@(4,r2)
    mov.l   @(32,r8),r1
    mov.l   r1,@(8,r2)
    mov     r9,r4
    mov     r10,r5
    RC_CALL 36
    mov     r9,r4                   ! a hang caught
    mov     r10,r5
    RC_CALL 40
    extu.b  r0,r0
    tst     r0,r0
    bf      rc_out
    mov     r9,r4                   ! slid along edges
    mov     r10,r5
    RC_CALL 44
    mov.l   @(48,r8),r1             ! landing
    mov.w   @r1,r1
    cmp/pl  r1
    bf      rc_out
    mov.l   @r10,r1
    cmp/pl  r1
    bt      rc_out
    mov     r9,r4
    mov     r10,r5
    RC_CALL 52
    extu.b  r0,r0
    tst     r0,r0
    bf      rc_out
    mov     r9,r4
    RC_CALL 56
    mov     r0,r3
    mov.l   @(60,r8),r1
    cmp/eq  r1,r3
    bf      2f
    RC      72,r2
    bra     3f
    nop
2:  RC      64,r1
    cmp/eq  r1,r3
    bf      4f
    RC      76,r2
3:  RC      68,r1
    mov.w   r2,@r1
4:  mov     #0,r0                   ! on the ground, at the floor
    mov.l   @(16,r8),r1
    mov.b   r0,@r1
    mov.l   @(48,r8),r1
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    RC_CALL 80
rc_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_crawl_idle(const uint32_t *c);   lara/col/crouch.c
! M_CrawlIdle
! Crawling still into the world: on the ground; (climbing out: nothing);
! crouched, facing her way, her crawl's collision; tilted to the floor; a
! fall frees her hands; kept down under a low ceiling; shifted; let go of
! the crouch (or the weapon drawn, or toggled off): up to the crouch; at
! rest in the crawl: forward (level ahead), back (the C: back, or down an
! edge), or a turn.
! c: 0 item  4 coll  8 &gravity  12 &fall_speed  16 &goal  20 LS(CRAWL_TO_CLIMB)
! 24 &is_crouched  28 &move_angle  32 &rot.y  36 &coll->facing  40 the radius
! 44 M_CRAWL_BAD_POS  48 M_CRAWL_BAD_NEG  52 M_CRAWL_BAD_CEILING  56 the flags
! 60 info(item, coll, h)  64 the height  68 Lara_Col_CrawlTilt
! 72 Lara_Col_Fallen  76 &gun_status  80 LGS_ARMLESS  84 &keep_crouched
! 88 the low ceiling  92 crouch_shift(item, coll)  96 &enable_toggle_crouch
! 100 &crouching  104 &g_Input  108 &g_InputDB  112 LS(CROUCH_IDLE)
! 116 Item_TestAnimEqual  120 LA(CRAWL_IDLE)  124 LA(CROUCH_TO_CRAWL_END)
! 128 &enable_responsive_crawl  132 LA(CRAWL_FORWARD_TO_IDLE_END_LEFT)
! 136 LA(CRAWL_FORWARD_TO_IDLE_END_RIGHT)  140 Lara_FloorFront
! 144 Room_GetHeightType  148 HT_BIG_SLOPE  152 LS(CRAWL_FORWARD)
! 156 back(item)  160 Item_SwitchToAnim  164 LA(CRAWL_TURN_LEFT)
! 168 LS(CRAWL_TURN_LEFT)  172 LA(CRAWL_TURN_RIGHT)  176 LS(CRAWL_TURN_RIGHT)
! 180 &current_anim_state
! r8 c  r9 item  r10 coll  r11 the input
    .macro CQ off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CQ_CALL off
    CQ      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CQ_ANIM off               ! the animation c[off] -> T when not
    mov     r9,r4
    CQ      \off,r5
    CQ_CALL 116
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CQ_GOAL off
    CQ      \off,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_crawl_idle
_dc_lara_col_crawl_idle:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #0,r0                   ! on the ground
    mov.l   @(8,r8),r1
    mov.b   r0,@r1
    mov.l   @(12,r8),r1
    mov.w   r0,@r1
    mov.l   @(16,r8),r1             ! climbing out: nothing
    mov.w   @r1,r1
    mov.l   @(20,r8),r2
    cmp/eq  r2,r1
    bt      cq_out
    mov     #1,r0                   ! crouched, facing her way
    mov.l   @(24,r8),r1
    mov.b   r0,@r1
    mov.l   @(32,r8),r1
    mov.w   @r1,r2
    mov.l   @(28,r8),r1
    mov.w   r2,@r1
    mov.l   @(36,r8),r1
    mov.w   r2,@r1
    mov     r10,r3                  ! her crawl's collision
    add     #72,r3
    mov.l   @(40,r8),r1
    mov.l   r1,@r3
    mov.l   @(44,r8),r1
    mov.l   r1,@(4,r3)
    mov.l   @(48,r8),r1
    mov.l   r1,@(8,r3)
    mov.l   @(52,r8),r1
    mov.l   r1,@(12,r3)
    mov.l   @(56,r8),r1
    mov.w   @r1,r0
    or      #3,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    CQ      64,r6
    CQ_CALL 60
    mov     r9,r4                   ! tilted
    CQ_CALL 68
    mov     r9,r4                   ! a fall frees her hands
    mov     r10,r5
    CQ_CALL 72
    extu.b  r0,r0
    tst     r0,r0
    bt      1f
    CQ      80,r2
    CQ      76,r1
    bra     cq_out
    mov.l   r2,@r1
1:  mov.l   @(4,r10),r1             ! kept down under a low ceiling
    CQ      88,r2
    cmp/ge  r2,r1
    movt    r3
    CQ      84,r1
    mov.b   r3,@r1
    mov     r9,r4                   ! shifted
    mov     r10,r5
    CQ_CALL 92
    CQ      104,r1                  ! let go: up to the crouch
    mov.l   @r1,r11
    CQ      96,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      2f
    CQ      100,r1                  ! toggled: crouching
    bra     3f
    mov.b   @r1,r0
2:  mov     r11,r0                  ! held
    tst     #0x80,r0
    movt    r0
    xor     #1,r0
3:  tst     r0,r0
    bf      4f
    CQ      84,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      cq_up
4:  mov     r11,r0                  ! the weapon drawn
    shlr8   r0
    tst     #4,r0
    bf      cq_up
    CQ      96,r1                   ! toggled off, not moving
    mov.b   @r1,r0
    tst     r0,r0
    bt      5f
    mov     r11,r0
    tst     #1,r0
    bf      5f
    CQ      108,r1
    mov.l   @r1,r0
    tst     #0x80,r0
    bf      cq_up
5:  CQ_ANIM 120                     ! at rest in the crawl
    bf      6f
    CQ_ANIM 124
    bf      6f
    CQ      128,r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      cq_out
    CQ_ANIM 132
    bf      6f
    CQ_ANIM 136
    bt      cq_out
6:  mov     r11,r0                  ! forward: level ahead
    tst     #1,r0
    bt      7f
    mov     r9,r4
    mov.l   @(32,r8),r1
    mov.w   @r1,r5
    mov     #127,r6
    add     #127,r6
    add     #2,r6                   ! 256
    CQ_CALL 140
    exts.w  r0,r3                   ! h, as a short
    mov     #127,r2
    add     #127,r2
    add     #1,r2                   ! 255
    cmp/ge  r2,r3
    bt      cq_out
    neg     r2,r2
    cmp/gt  r2,r3
    bf      cq_out
    CQ_CALL 144
    mov     r0,r3
    CQ      148,r2
    cmp/eq  r2,r3
    bt      cq_out
    CQ_GOAL 152
    bra     cq_out
    nop
7:  tst     #2,r0                   ! back: the C
    bt      8f
    mov     r9,r4
    CQ_CALL 156
    bra     cq_out
    nop
8:  tst     #4,r0                   ! a turn
    bt      9f
    mov     r9,r4
    CQ      164,r5
    mov     #0,r6
    CQ_CALL 160
    CQ      168,r2
    bra     10f
    nop
9:  tst     #8,r0
    bt      cq_out
    mov     r9,r4
    CQ      172,r5
    mov     #0,r6
    CQ_CALL 160
    CQ      176,r2
10: mov.l   @(16,r8),r1             ! goal and current
    mov.w   r2,@r1
    CQ      180,r1
    bra     cq_out
    mov.w   r2,@r1
cq_up:
    CQ_GOAL 112
cq_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_monkey_idle(const uint32_t *c);   lara/col/monkey.c
! M_MonkeyIdle
! Still on bars (or a thin ledge) into the world: the bars' own idle (the
! C) decides first; the ledge's hang test; still holding: a pull up over a
! ledge ahead (a handstand when slow; not before the animation lets her),
! onto a ladder, into a crawl ahead, or a shimmy either way.
! c: 0 item  4 coll  8 idle(item, coll)  12 Lara_Col_HangTest  16 &goal
! 20 LS(MONKEY_IDLE)  24 &g_Input  28 &coll->hit_static  32 LS(GYMNAST)
! 36 the pull up's state  40 allowed(item)  44 can_climb(item, coll)
! 48 &current_anim_state  52 LS(HANG)  56 Item_SwitchToAnim
! 60 LA(LADDER_UP_HANGING)  64 LS(CLIMB_TO_CRAWL)  68 &required_anim_state
! 72 LS(CROUCH_IDLE)  76 Lara_Col_GetShimmyState  80 LS_SHIMMY_LEFT
! 84 LS_SHIMMY_RIGHT
! COLL_INFO: 12 side_front.floor  16 side_front.ceiling  48 side_left2.floor
! 52 side_left2.ceiling  60 side_right2.floor  64 side_right2.ceiling
! r8 c  r9 item  r10 coll  r11 the input
    .macro MI off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro MI_CALL off
    MI      \off,r0
    jsr     @r0
    nop
    .endm
    .macro MI_GOAL off
    MI      \off,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_monkey_idle
_dc_lara_col_monkey_idle:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     r9,r4                   ! the bars' own idle
    mov     r10,r5
    MI_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bf      mi_out
    mov     r9,r4                   ! the ledge's hang test
    mov     r10,r5
    MI_CALL 12
    mov.l   @(16,r8),r1             ! still holding
    mov.w   @r1,r1
    mov.l   @(20,r8),r2
    cmp/eq  r2,r1
    bf      mi_out
    mov.l   @(24,r8),r1
    mov.l   @r1,r11
    mov     r11,r0                  ! a pull up over a ledge ahead
    tst     #1,r0
    bt      mi_noledge
    mov     #0,r3
    bsr     mi_ledge
    nop
    tst     r0,r0
    bt      mi_noledge
    mov     r11,r0
    tst     #64,r0
    bt      1f
    MI_GOAL 32                      ! slow: a handstand
    bra     2f
    nop
1:  MI_GOAL 36
2:  mov     r9,r4                   ! not before the animation lets her
    MI_CALL 40
    extu.b  r0,r0
    tst     r0,r0
    bf      mi_out
    MI_GOAL 20
    bra     mi_out
    nop
mi_noledge:
    mov     r9,r4                   ! onto a ladder
    mov     r10,r5
    MI_CALL 44
    extu.b  r0,r0
    tst     r0,r0
    bt      3f
    MI      52,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    mov.l   @(48,r8),r1
    mov.w   r2,@r1
    mov     r9,r4
    MI      60,r5
    mov     #0,r6
    MI_CALL 56
    bra     mi_out
    nop
3:  mov     r11,r0                  ! into a crawl ahead
    tst     #1,r0
    bf      4f
    tst     #0x80,r0
    bt      5f
4:  mov     #-128,r3
    shll    r3                      ! -256
    bsr     mi_ledge
    nop
    tst     r0,r0
    bt      5f
    MI_GOAL 64
    MI      72,r2
    MI      68,r1
    bra     mi_out
    mov.w   r2,@r1
5:  mov     r11,r0                  ! a shimmy either way
    tst     #0x14,r0
    bt      6f
    MI      80,r4
    bra     7f
    nop
6:  tst     #0x28,r0
    bt      mi_out
    MI      84,r4
7:  MI_CALL 76
    mov     r0,r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
mi_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! r0 1 when a ledge is ahead to go over: the floor ahead between 650 and
! 850 up, room above it and at both far sides (floor less ceiling at least
! r3), and no static in the way.
mi_ledge:
    mov.l   @(12,r10),r1
    mov.w   .Lmi_850,r2
    cmp/gt  r2,r1
    bf      9f
    mov.w   .Lmi_650,r2
    cmp/ge  r2,r1
    bt      9f
    mov.l   @(16,r10),r2            ! the front
    sub     r2,r1
    cmp/ge  r3,r1
    bf      9f
    mov.l   @(48,r10),r1            ! the far left
    mov.l   @(52,r10),r2
    sub     r2,r1
    cmp/ge  r3,r1
    bf      9f
    mov     r10,r2                  ! the far right
    add     #60,r2
    mov.l   @r2,r1
    mov.l   @(4,r2),r2
    sub     r2,r1
    cmp/ge  r3,r1
    bf      9f
    mov.l   @(28,r8),r1             ! no static
    mov.b   @r1,r0
    tst     r0,r0
    bf      9f
    rts
    mov     #1,r0
9:  rts
    mov     #0,r0
    .align 2
.Lmi_850:
    .short  -850
.Lmi_650:
    .short  -650
    .align 2

! void dc_lara_corner(const uint32_t *c);   lara/state/climb.c
! M_ShimmyCorner{Outer,Inner}{Left,Right} (through M_SetCornerAnim)
! Round a corner hanging or on a ladder: the camera for it; no hit nor
! push; dead: she drops, half turned; at the turn's end: holding on again
! (the ladder's stance or the hang), the camera helped past an outer
! ladder corner, and placed on the other face, turned.
! c: 0 item  4 the flags  8 &target_angle  12 the angle  16 &target_elevation
! 20 the corner's elevation  24 &hit_points  28 the turn  32 &goal_anim_state
! 36 &current_anim_state  40 LS(JUMP_FORWARD)  44 Item_SwitchToAnim
! 48 LA(FALL_START)  52 &pos.y  56 &gravity  60 &speed  64 &fall_speed
! 68 &gun_status  72 LGS_ARMLESS  76 &rot.y  80 Item_TestAnimEqual
! 84 LA(the ladder's end)  88 LA(the hang's end)  92 LA(LADDER_IDLE)
! 96 LS(CLIMB_STANCE)  100 LA(REACH_TO_HANG)  104 M_LF_HANG  108 LS(HANG)
! 112 camera(item, turn, on_ladder)  116 &coll->old_pos.x  120 &coll->old_pos.z
! 124 &corner_pos.x  128 &corner_pos.z  132 &pos.x  136 &pos.z
! 140 Interpolation_RememberItem  144 an outer ladder corner
! r8 c  r9 item  r10 the turn  r11 on the ladder
    .macro CN off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CN_CALL off
    CN      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CN_STATE st               ! goal and current
    CN      \st,r2
    mov.l   @(32,r8),r1
    mov.w   r2,@r1
    mov.l   @(36,r8),r1
    mov.w   r2,@r1
    .endm
    .macro CN_COPY dst, src          ! *(int32)c[dst] = *(int32)c[src]
    CN      \src,r1
    mov.l   @r1,r2
    CN      \dst,r1
    mov.l   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_corner
_dc_lara_corner:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(28,r8),r10
    mov.l   @(12,r8),r2             ! the camera
    mov.l   @(8,r8),r1
    mov.w   r2,@r1
    mov.l   @(20,r8),r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    mov.l   @(4,r8),r1              ! no hit nor push
    mov.w   @r1,r0
    mov     #-25,r2
    and     r2,r0
    mov.w   r0,@r1
    mov.l   @(24,r8),r1             ! dead: she drops
    mov.w   @r1,r0
    cmp/pl  r0
    bt      cn_alive
    CN_STATE 40
    mov     r9,r4
    mov.l   @(48,r8),r5
    mov     #0,r6
    CN_CALL 44
    mov.l   @(52,r8),r1
    mov.l   @r1,r2
    mov     #127,r3
    add     #127,r3
    add     #2,r3                   ! 256
    add     r3,r2
    mov.l   r2,@r1
    mov     #1,r0
    mov.l   @(56,r8),r1
    mov.b   r0,@r1
    mov     #2,r0
    mov.l   @(60,r8),r1
    mov.w   r0,@r1
    mov     #1,r0
    CN      64,r1
    mov     #1,r0
    mov.w   r0,@r1
    CN      72,r2
    CN      68,r1
    mov.l   r2,@r1
    CN      76,r1                   ! half turned
    mov.w   @r1,r2
    mov     r10,r3
    shar    r3
    add     r3,r2
    bra     cn_out
    mov.w   r2,@r1
cn_alive:
    mov     r9,r4                   ! at the turn's end
    CN      84,r5
    CN_CALL 80
    extu.b  r0,r11
    tst     r11,r11
    bf      1f
    mov     r9,r4
    CN      88,r5
    CN_CALL 80
    extu.b  r0,r0
    tst     r0,r0
    bt      cn_out
    mov     r9,r4                   ! the hang
    CN      100,r5
    CN      104,r6
    CN_CALL 44
    CN_STATE 108
    bra     2f
    nop
1:  mov     r9,r4                   ! the ladder's stance
    CN      92,r5
    mov     #0,r6
    CN_CALL 44
    CN_STATE 96
2:  mov     r9,r4                   ! the camera helped
    mov     r10,r5
    mov     r11,r6
    CN      144,r7                  ! an outer corner
    CN_CALL 112
    CN_COPY 116,124                 ! placed on the other face
    CN_COPY 120,128
    CN_COPY 132,124
    CN_COPY 136,128
    CN      76,r1                   ! turned
    mov.w   @r1,r2
    add     r10,r2
    mov.w   r2,@r1
    mov     r9,r4
    CN_CALL 140
cn_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_extra_cam(const uint32_t *c);   lara/state/extra.c
! M_YetiKill (mode 0), M_SharkKill (1), M_Airlock (2), M_GongBong (3),
! M_BeastKill (4), M_WillardKill (5)
! Scripted moments of the camera: killed by a yeti, guard or shark (the
! camera round, no hit side, the death counted from early on; the shark:
! floating up at its end); an airlock or gong (the camera for it); a beast
! (centred, round, the death counted for the T-rex, closer for the torso);
! Willard (chasing, centred, round).
! c: 0 item  4 the mode  8 &target_angle  12 &target_distance
! 16 &target_elevation  20 &g_Camera.flags  24 &g_Camera.type
! 28 &hit_direction  32 DIR_UNKNOWN  36 &death_timer  40 Item_TestFrameRange
! 44 Item_TestFrameEqual  48 water(item)  52 NO_HEIGHT  56 &pos.y
! 60 &current_anim_state  64 LS_EXTRA_TREX_KILL  68 LS_EXTRA_TORSO_KILL
! 72 CF_FOLLOW_CENTRE  76 CAM_CHASE  80 the angle  84 the distance
! 88 the elevation  92 the death's frame  96 the shark's last frame
! 100 the torso's distance
! r8 c  r9 the mode  r10 item
    .macro XC off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro XC_CALL off
    XC      \off,r0
    jsr     @r0
    nop
    .endm
    .macro XC_W16 addr, val
    XC      \val,r2
    XC      \addr,r1
    mov.w   r2,@r1
    .endm
    .macro XC_W32 addr, val
    XC      \val,r2
    XC      \addr,r1
    mov.l   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_extra_cam
_dc_lara_extra_cam:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @(4,r8),r9
    mov.l   @r8,r10
    mov     r9,r0
    cmp/eq  #2,r0
    bt      xc_airlock
    cmp/eq  #3,r0
    bt      xc_gong
    cmp/eq  #4,r0
    bt      xc_beast
    cmp/eq  #5,r0
    bt      xc_willard
    XC_W16  8,80                    ! killed: the camera round
    XC_W32  12,84
    XC_W16  28,32                   ! no hit side
    mov     r9,r0
    cmp/eq  #1,r0
    bf      xc_death
    mov     r10,r4                  ! the shark: floating up at its end
    XC      96,r5
    XC_CALL 44
    extu.b  r0,r0
    tst     r0,r0
    bt      xc_death
    mov     r10,r4
    XC_CALL 48
    mov     r0,r3
    XC      52,r1
    cmp/eq  r1,r3
    bt      xc_death
    XC      56,r1
    mov.l   @r1,r2
    add     #-100,r2
    cmp/ge  r2,r3
    bt      xc_death
    mov.l   @r1,r2
    add     #-5,r2
    mov.l   r2,@r1
xc_death:
    mov     r10,r4                  ! the death counted from early on
    mov     #0,r5
    XC      92,r6
    XC_CALL 40
    extu.b  r0,r0
    tst     r0,r0
    bt      xc_out
    mov     #1,r2
    XC      36,r1
    bra     xc_out
    mov.w   r2,@r1
xc_airlock:
    XC_W16  8,80
    XC_W16  16,88
    bra     xc_out
    nop
xc_gong:
    XC_W16  8,80
    XC_W16  16,88
    XC_W32  12,84
    bra     xc_out
    nop
xc_beast:
    XC_W32  20,72                   ! centred, round
    XC_W16  8,80
    XC_W16  16,88
    XC_W16  28,32
    XC      60,r1
    mov.w   @r1,r3
    XC      64,r2
    cmp/eq  r2,r3
    bt      xc_death                ! the T-rex: the death counted
    XC      68,r2
    cmp/eq  r2,r3
    bf      xc_out
    XC_W32  12,100                  ! the torso: closer
    bra     xc_out
    nop
xc_willard:
    XC_W32  24,76
    XC_W32  20,72
    XC_W16  8,80
    XC_W16  16,88
xc_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_rope_swing(const uint32_t *c);   lara/col/rope.c M_RopeSwing
! Swinging on a rope: the camera back; the swing kept; swinging: pushed on
! with sprint (harder the lower the arc), her frame eased toward the
! swing's, back to holding when still at its middle, off it on a jump;
! starting the swing: the kick's push at its frame.
! c: 0 item  4 &target_distance  8 the swing's distance  12 Lara_Rope_UpdateSwing
! 16 Item_TestAnimEqual  20 LA(ROPE_SWING)  24 swing_base()  28 &g_Input
! 32 &rope.last_x_rot  36 the most arc  40 Lara_Rope_ApplyVelocity  44 &rot.y
! 48 &rope.direction  52 &rope.frame  56 &rope.d_frame  60 &rope.frame_rate
! 64 &frame_num  68 the middle frame  72 &rope.max_x_backward
! 76 &rope.max_x_forward  80 the hang's arc  84 Item_SwitchToAnim
! 88 LA(JUMP_UP_TO_ROPE_END)  92 &current_anim_state  96 &goal_anim_state
! 100 LS(ROPE_IDLE)  104 Lara_Rope_JumpOff  108 the kick's frame
! r8 c  r9 item  r10 the input  r11 the swing's first frame
    .macro RS off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro RS_CALL off
    RS      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_col_rope_swing
_dc_lara_col_rope_swing:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(8,r8),r2              ! the camera back
    mov.l   @(4,r8),r1
    mov.l   r2,@r1
    mov     r9,r4                   ! the swing kept
    RS_CALL 12
    mov.l   @(28,r8),r1
    mov.l   @r1,r10
    mov     r9,r4                   ! swinging
    mov.l   @(20,r8),r5
    RS_CALL 16
    extu.b  r0,r0
    tst     r0,r0
    bt      rs_start
    RS_CALL 24
    mov     r0,r11
    mov     r10,r0                  ! pushed on with sprint
    shlr8   r0
    tst     #0x20,r0
    bt      1f
    mov.l   @(32,r8),r1             ! harder the lower the arc
    mov.w   @r1,r1
    cmp/pz  r1
    bt      2f
    neg     r1,r1
2:  mov.l   @(36,r8),r2
    mov     #0,r5
    cmp/ge  r2,r1
    bt      3f
    sub     r1,r2                   ! 192 * (arc - a) / arc
    mov     #96,r4
    add     r4,r4
    mul.l   r2,r4
    sts     macl,r4
    mov.l   @(36,r8),r5
    mov.l   .Lrs_div,r0
    jsr     @r0
    nop
    mov     r0,r5
3:  shar    r5                      ! >> 5, as a uint16
    shar    r5
    shar    r5
    shar    r5
    shar    r5
    extu.w  r5,r5
    mov.l   @(44,r8),r1             ! her way, or back
    mov.w   @r1,r4
    mov.l   @(48,r8),r1
    mov.w   @r1,r0
    tst     r0,r0
    bf      4f
    mov.w   .Lrs_back,r0
    add     r0,r4
4:  exts.w  r4,r4
    RS_CALL 40
1:  mov.l   @(52,r8),r3             ! her frame eased toward the swing's
    mov.l   @r3,r1
    mov.l   @(56,r8),r2
    mov.l   @r2,r2
    mov.l   @(60,r8),r4
    mov.w   @r4,r4
    extu.w  r4,r4
    cmp/ge  r2,r1
    bt      5f
    add     r4,r1                   ! up to it
    cmp/gt  r2,r1
    bf      6f
    mov     r2,r1
    bra     6f
    nop
5:  cmp/gt  r2,r1
    bf      6f
    sub     r4,r1                   ! down to it
    cmp/ge  r2,r1
    bt      6f
    mov     r2,r1
6:  mov.l   r1,@r3
    mov     r1,r2
    shar    r2
    shar    r2
    shar    r2
    shar    r2
    shar    r2
    shar    r2
    shar    r2
    shar    r2
    RS      64,r3
    mov.w   r2,@r3
    mov     r10,r0                  ! still at the middle: holding
    shlr8   r0
    tst     #0x20,r0
    bf      7f
    RS      68,r3
    add     r11,r3
    cmp/eq  r3,r2
    bf      7f
    RS      80,r3
    RS      72,r1
    mov.w   @r1,r1
    cmp/ge  r3,r1
    bt      7f
    RS      76,r1
    mov.w   @r1,r1
    cmp/ge  r3,r1
    bt      7f
    mov     r9,r4
    RS      88,r5
    mov     #0,r6
    RS_CALL 84
    RS      100,r2
    RS      92,r1
    mov.w   r2,@r1
    RS      96,r1
    mov.w   r2,@r1
7:  mov     r10,r0                  ! a jump: off it
    shlr8   r0
    tst     #1,r0
    bt      rs_out
    mov     r9,r4
    RS_CALL 104
    bra     rs_out
    nop
rs_start:
    RS      64,r1                   ! the kick's push at its frame
    mov.w   @r1,r1
    RS      108,r2
    cmp/eq  r2,r1
    bf      rs_out
    mov.l   @(44,r8),r1
    mov.w   @r1,r4
    mov     #127,r5
    add     #1,r5                   ! 128
    RS_CALL 40
rs_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
    .align 2
.Lrs_div:
    .long   ___sdivsi3
.Lrs_back:
    .short  32760
    .align 2

! void dc_lara_col_hang(const uint32_t *c);   lara/col/climb.c M_Hang (0),
! M_Shimmy (1), M_ShimmyCorner (2)
! Hanging into the world: round a corner first; the hang test; still
! hanging: off a ledge jump (no ladder: up or back), a pull up (room above,
! nothing in the way, a handstand when slow), onto the ladder above, into a
! crawl ahead (crawling on), or down onto the ladder below. Shimmying: her
! way aside, the hang test, her way aside again. Round a corner: her plain
! collision.
! c: 0 item  4 coll  8 the mode  12 try_corner(item, coll)  16 Lara_Col_HangTest
! 20 &goal  24 LS(HANG)  28 &climb_status  32 ledge_jump(item, coll)
! 36 &g_Input  40 LS(JUMP_UP)  44 LS(JUMP_BACK)  48 clearance(item)
! 52 LARA_HEIGHT  56 blocked(item, coll)  60 &coll->hit_static  64 LS(GYMNAST)
! 68 the pull up's state  72 Item_TestAnimEqual  76 LA(REACH_TO_HANG)
! 80 Item_TestFrameEqual  84 M_LF_HANG  88 &current_anim_state
! 92 Item_SwitchToAnim  96 LA(LADDER_UP_HANGING)  100 &enable_crawling
! 104 LS(CLIMB_TO_CRAWL)  108 &required_anim_state  112 LS(CROUCH_IDLE)
! 116 &crouching  120 can_hang_down(item, coll)  124 LA(LADDER_DOWN_HANGING)
! 128 LS(SHIMMY_LEFT)  132 &move_angle  136 &rot.y  140 STEPUP_HEIGHT
! 144 the flags  148 Lara_Col_GetInfo
! COLL_INFO: 4 side_mid.ceiling  12 side_front.floor  16 side_front.ceiling
! 48 side_left2.floor  52 side_left2.ceiling  60 side_right2.floor
! 64 side_right2.ceiling
! r8 c  r9 item  r10 coll  r11 the input
    .macro CH off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .elseif \off < 128
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .else
    mov     #\off-128,r0
    add     #127,r0
    add     #1,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro CH_CALL off
    CH      \off,r0
    jsr     @r0
    nop
    .endm
    .macro CH_TEST off               ! (item, coll) -> T when false
    mov     r9,r4
    mov     r10,r5
    CH_CALL \off
    extu.b  r0,r0
    tst     r0,r0
    .endm
    .macro CH_GOAL off
    CH      \off,r2
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_hang
_dc_lara_col_hang:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov.l   @(8,r8),r0
    cmp/eq  #1,r0
    bt      ch_shimmy
    cmp/eq  #2,r0
    bt      ch_corner
    CH_TEST 12                      ! round a corner first
    bf      ch_out
    mov     r9,r4                   ! the hang test
    mov     r10,r5
    CH_CALL 16
    mov.l   @(20,r8),r1             ! still hanging
    mov.w   @r1,r1
    mov.l   @(24,r8),r2
    cmp/eq  r2,r1
    bf      ch_out
    mov.l   @(36,r8),r1
    mov.l   @r1,r11
    mov.l   @(28,r8),r1             ! a ledge jump, no ladder
    mov.b   @r1,r0
    tst     r0,r0
    bf      1f
    CH_TEST 32
    bt      1f
    mov     r11,r0
    tst     #1,r0
    bt      2f
    CH_GOAL 40
    bra     ch_out
    nop
2:  CH_GOAL 44
    bra     ch_out
    nop
1:  mov     r11,r0                  ! forward
    tst     #1,r0
    bt      ch_crawl
    bsr     ch_range                ! a pull up
    nop
    tst     r0,r0
    bt      3f
    mov     r9,r4
    CH_CALL 48
    mov     r0,r3
    CH      52,r2
    cmp/gt  r2,r3
    bf      3f
    CH_TEST 56
    bf      3f
    mov     #0,r3
    bsr     ch_room
    nop
    tst     r0,r0
    bt      3f
    mov     r11,r0
    tst     #64,r0
    bt      4f
    CH_GOAL 64
    bra     ch_out
    nop
4:  CH_GOAL 68
    bra     ch_out
    nop
3:  mov.l   @(28,r8),r1             ! onto the ladder above
    mov.b   @r1,r0
    tst     r0,r0
    bt      ch_crawl
    bsr     ch_reached
    nop
    tst     r0,r0
    bt      ch_crawl
    mov.l   @(4,r10),r1
    mov     #-128,r2
    shll    r2
    cmp/gt  r2,r1
    bt      ch_crawl
    CH      96,r5
    bsr     ch_hang_anim
    nop
    bra     ch_out
    nop
ch_crawl:
    CH      100,r1                  ! into a crawl ahead
    mov.b   @r1,r0
    tst     r0,r0
    bt      ch_down
    mov     r11,r0
    tst     #1,r0
    bf      5f
    tst     #0x80,r0
    bt      ch_down
5:  bsr     ch_range
    nop
    tst     r0,r0
    bt      ch_down
    CH_TEST 56
    bf      ch_down
    mov     #-128,r3
    shll    r3                      ! -256
    bsr     ch_room
    nop
    tst     r0,r0
    bt      ch_down
    CH_GOAL 104
    CH      112,r2
    CH      108,r1
    mov.w   r2,@r1
    mov     #1,r0
    CH      116,r1
    mov     #1,r0
    bra     ch_out
    mov.b   r0,@r1
ch_down:
    mov     r11,r0                  ! down onto the ladder below
    tst     #2,r0
    bt      ch_out
    mov.l   @(28,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bt      ch_out
    bsr     ch_reached
    nop
    tst     r0,r0
    bt      ch_out
    CH_TEST 120
    bt      ch_out
    CH      124,r5
    bsr     ch_hang_anim
    nop
    bra     ch_out
    nop
ch_shimmy:
    CH      88,r1                   ! her way aside
    mov.w   @r1,r1
    CH      128,r2
    cmp/eq  r2,r1
    mov     #64,r11
    shll8   r11
    bf      6f
    neg     r11,r11
6:  bsr     ch_way
    nop
    mov     r9,r4                   ! the hang test
    mov     r10,r5
    CH_CALL 16
    bsr     ch_way
    nop
    bra     ch_out
    nop
ch_corner:
    mov     #0,r11                  ! her plain collision
    bsr     ch_way
    nop
    mov     r10,r2
    add     #76,r2
    CH      140,r1
    mov.l   r1,@r2
    neg     r1,r1
    mov.l   r1,@(4,r2)
    mov     #0,r0
    mov.l   r0,@(8,r2)
    CH      144,r1
    mov.w   @r1,r0
    or      #3,r0
    mov.w   r0,@r1
    mov     r9,r4
    mov     r10,r5
    CH_CALL 148
ch_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! r0 1: the floor ahead between 650 and 850 up.
ch_range:
    mov.l   @(12,r10),r1
    mov.w   .Lch_850,r2
    cmp/gt  r2,r1
    bf      1f
    mov.w   .Lch_650,r2
    cmp/ge  r2,r1
    bt      1f
    rts
    mov     #1,r0
1:  rts
    mov     #0,r0

! r0 1: room ahead and at both far sides (floor less ceiling at least r3),
! no static in the way.
ch_room:
    mov.l   @(12,r10),r1
    mov.l   @(16,r10),r2
    sub     r2,r1
    cmp/ge  r3,r1
    bf      1f
    mov.l   @(48,r10),r1
    mov.l   @(52,r10),r2
    sub     r2,r1
    cmp/ge  r3,r1
    bf      1f
    mov     r10,r2
    add     #60,r2
    mov.l   @r2,r1
    mov.l   @(4,r2),r2
    sub     r2,r1
    cmp/ge  r3,r1
    bf      1f
    mov.l   @(60,r8),r1
    mov.b   @r1,r0
    tst     r0,r0
    bf      1f
    rts
    mov     #1,r0
1:  rts
    mov     #0,r0

! r0 1: reached the hang, at its frame.
ch_reached:
    sts.l   pr,@-r15
    mov     r9,r4
    CH      76,r5
    CH_CALL 72
    extu.b  r0,r0
    tst     r0,r0
    bt      1f
    mov     r9,r4
    CH      84,r5
    CH_CALL 80
    extu.b  r0,r0
1:  lds.l   @r15+,pr
    rts
    nop

! Hanging, in the animation r5.
ch_hang_anim:
    sts.l   pr,@-r15
    mov.l   r5,@-r15
    CH_GOAL 24
    CH      24,r2
    CH      88,r1
    mov.w   r2,@r1
    mov.l   @r15+,r5
    mov     r9,r4
    mov     #0,r6
    CH_CALL 92
    lds.l   @r15+,pr
    rts
    nop

! Her way: rot.y plus r11.
ch_way:
    CH      136,r1
    mov.w   @r1,r2
    add     r11,r2
    CH      132,r1
    rts
    mov.w   r2,@r1
    .align 2
.Lch_850:
    .short  -850
.Lch_650:
    .short  -650
    .align 2

! void dc_lara_col_side_ladder(const uint32_t *c);   lara/col/climb.c
! M_SideLadder
! Aside on a ladder into the world: let go off it; her way aside; the ladder
! that way: on (aside or to the stance), at its height; no ladder but a
! hold: hanging, the animation run on until she hangs, back where she was;
! nothing: back where she was, at the stance (round a corner, or the stance
! as it was, a frame on) or into its idle.
! c: 0 item  4 coll  8 release(item)  12 &current_anim_state  16 LS(CLIMB_LEFT)
! 20 &move_angle  24 &rot.y  28 the left width  32 the right width
! 36 M_TestClimbPos  40 M_CLIMB_HEIGHT  44 &g_Input  48 &goal_anim_state
! 52 LS(CLIMB_RIGHT)  56 LS(CLIMB_STANCE)  60 &pos.y  64 LS(HANG)
! 68 Item_Animate  72 &pos.x  76 &pos.z  80 try_corner(item, coll)
! 84 &frame_num  88 &anim_num  92 Lara_Animate  96 Item_SwitchToAnim
! 100 LA(LADDER_IDLE)
! COLL_INFO: 72 radius  100 old_pos.x  108 old_pos.z  112 old_anim_state
! 114 old_anim_num  116 old_frame_num
! r8 c  r9 item  r10 coll  r11 left.  Frame: 0 the shift
    .macro SLD off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SLD_CALL off
    SLD     \off,r0
    jsr     @r0
    nop
    .endm
    .macro SLD_BACK                  ! back where she was (x, z)
    mov     r10,r3
    add     #100,r3
    mov.l   @r3,r2
    SLD     72,r1
    mov.l   r2,@r1
    mov.l   @(8,r3),r2
    SLD     76,r1
    mov.l   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_side_ladder
_dc_lara_col_side_ladder:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    sts.l   pr,@-r15
    add     #-4,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     r9,r4                   ! let go: off
    SLD_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bf      lara_col_side_ladder_sl_out
    mov.l   @(12,r8),r1             ! her way aside
    mov.w   @r1,r1
    mov.l   @(16,r8),r2
    cmp/eq  r2,r1
    movt    r11
    mov.l   @(24,r8),r1
    mov.w   @r1,r2
    mov     #64,r0
    shll8   r0
    mov     r10,r3
    add     #72,r3
    mov.l   @r3,r6                  ! the radius
    tst     r11,r11
    bt      1f
    neg     r0,r0                   ! left
    mov.l   @(28,r8),r1
    add     r1,r6
    bra     2f
    neg     r6,r6
1:  mov.l   @(32,r8),r1
    add     r1,r6
2:  add     r0,r2
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    mov.l   @r3,r5                  ! the ladder that way
    mov.l   @(40,r8),r7
    mov     r15,r1
    mov.l   r1,@-r15                ! &shift
    mov.l   r7,@-r15                ! the height
    neg     r7,r7
    mov     r9,r4
    SLD_CALL 36
    add     #8,r15
    cmp/eq  #1,r0
    bf      sl_nopos
    mov.l   @(44,r8),r1             ! on: aside, or to the stance
    mov.l   @r1,r0
    tst     #4,r0
    bt      3f
    mov.l   @(16,r8),r2
    bra     5f
    nop
3:  tst     #8,r0
    bt      4f
    mov.l   @(52,r8),r2
    bra     5f
    nop
4:  mov.l   @(56,r8),r2
5:  mov.l   @(48,r8),r1
    mov.w   r2,@r1
    mov.l   @(60,r8),r1             ! at its height
    mov.l   @r1,r2
    mov.l   @r15,r3
    add     r3,r2
    bra     lara_col_side_ladder_sl_out
    mov.l   r2,@r1
sl_nopos:
    tst     r0,r0
    bt      sl_none
    SLD     64,r2                   ! a hold: hanging
    mov.l   @(48,r8),r1
    mov.w   r2,@r1
6:  mov     r9,r4                   ! run on until she hangs
    SLD_CALL 68
    mov.l   @(12,r8),r1
    mov.w   @r1,r1
    SLD     64,r2
    cmp/eq  r2,r1
    bf      6b
    SLD_BACK
    bra     lara_col_side_ladder_sl_out
    nop
sl_none:
    SLD_BACK                        ! nothing: back, at the stance
    mov.l   @(56,r8),r2
    mov.l   @(48,r8),r1
    mov.w   r2,@r1
    mov.l   @(12,r8),r1
    mov.w   r2,@r1
    mov     r10,r1                  ! the stance as it was
    add     #112,r1
    mov.w   @r1,r1
    cmp/eq  r2,r1
    bf      7f
    mov     r9,r4                   ! round a corner
    mov     r10,r5
    SLD_CALL 80
    extu.b  r0,r0
    tst     r0,r0
    bf      lara_col_side_ladder_sl_out
    mov     r10,r3                  ! a frame on
    add     #112,r3
    mov.w   @(4,r3),r0
    SLD     84,r1
    mov.w   @(4,r3),r0
    mov.w   r0,@r1
    mov.w   @(2,r3),r0
    SLD     88,r1
    mov.w   @(2,r3),r0
    mov.w   r0,@r1
    mov     r9,r4
    SLD_CALL 92
    bra     lara_col_side_ladder_sl_out
    nop
7:  mov     r9,r4                   ! into its idle
    SLD     100,r5
    mov     #0,r6
    SLD_CALL 96
lara_col_side_ladder_sl_out:
    add     #4,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! void dc_lara_col_down_ladder(const uint32_t *c);   lara/col/climb.c
! M_DownLadder
! Down a ladder into the world: let go off it; in the climb down, at a step
! of its cycle (none, one or two steps down): the ladder below tested at
! both sides; none, or back let go: the stance (a frame on, past the start);
! the sides out of step: the stance, a frame on; the end below: holding, to
! hang off it; else on down.
! c: 0 item  4 coll  8 release(item)  12 Item_TestAnimEqual  16 LA(LADDER_DOWN)
! 20 Item_TestFrameEqual  24 Item_TestFrameRange  28 the left shift's start
! 32 its end  36 the right shift's frame  40 &pos.y  44 M_TestClimbPos
! 48 the right width  52 the left width  56 M_CLIMB_HEIGHT  60 &g_Input
! 64 &goal_anim_state  68 LS(CLIMB_STANCE)  72 Lara_Animate
! 76 Item_SwitchToAnim  80 LA(LADDER_IDLE)  84 &current_anim_state  88 LS(HANG)
! 92 LS(CLIMB_DOWN)
! COLL_INFO: 72 radius
! r8 c  r9 item  r10 coll  r11 the step down.  Frame: 0 shift_r  4 shift_l
! r12 result_r  r13 result_l
    .macro DL off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro DL_CALL off
    DL      \off,r0
    jsr     @r0
    nop
    .endm
    .macro DL_TEST side, slot        ! M_TestClimbPos at one side -> r0
    mov     r10,r1
    add     #72,r1
    mov.l   @r1,r5                  ! the radius
    mov.l   @(\side,r8),r6
    add     r5,r6
    .endm
    .text
    .align 2
    .global _dc_lara_col_down_ladder
_dc_lara_col_down_ladder:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-8,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     r9,r4                   ! let go: off
    DL_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bf      dl_out
    mov     r9,r4                   ! in the climb down
    mov.l   @(16,r8),r5
    DL_CALL 12
    extu.b  r0,r0
    tst     r0,r0
    bt      dl_out
    mov     r9,r4                   ! at a step of its cycle
    mov     #0,r5
    DL_CALL 20
    extu.b  r0,r0
    mov     #0,r11
    tst     r0,r0
    bf      1f
    mov     r9,r4
    mov.l   @(28,r8),r5
    mov.l   @(32,r8),r6
    DL_CALL 24
    extu.b  r0,r0
    mov     #127,r11
    add     #127,r11
    add     #2,r11                  ! one step: 256
    tst     r0,r0
    bf      1f
    mov     r9,r4
    mov.l   @(36,r8),r5
    DL_CALL 20
    extu.b  r0,r0
    shll    r11                     ! two: 512
    tst     r0,r0
    bt      dl_out
1:  mov.l   @(40,r8),r1             ! down a step to test
    mov.l   @r1,r2
    add     r11,r2
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    add     r3,r2
    mov.l   r2,@r1
    mov     #0,r0                   ! the ladder below at both sides
    mov.l   r0,@r15
    mov.l   r0,@(4,r15)
    DL_TEST 48
    mov     r15,r1                  ! &shift_r
    bsr     dl_climb
    nop
    mov     r0,r12
    mov     r10,r1
    add     #72,r1
    mov.l   @r1,r5
    mov.l   @(52,r8),r6
    add     r5,r6
    neg     r6,r6
    mov     r15,r1
    add     #4,r1                   ! &shift_l
    bsr     dl_climb
    nop
    mov     r0,r13
    mov.l   @(40,r8),r1             ! back up the step
    mov.l   @r1,r2
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    sub     r3,r2
    mov.l   r2,@r1
    tst     r12,r12                 ! none, or back let go: the stance
    bt      2f
    tst     r13,r13
    bt      2f
    DL      60,r1
    mov.l   @r1,r0
    tst     #2,r0
    bf      3f
2:  DL      68,r2
    DL      64,r1
    mov.w   r2,@r1
    tst     r11,r11
    bt      dl_out
    bra     dl_frame
    nop
3:  mov.l   @r15,r1                 ! the sides out of step
    mov.l   @(4,r15),r2
    tst     r1,r1
    bt      4f
    tst     r2,r2
    bt      4f
    xor     r2,r1
    cmp/pz  r1
    bt      4f
    DL      68,r2
    DL      64,r1
    mov.w   r2,@r1
    bra     dl_frame
    nop
4:  mov     #-1,r1                  ! the end below: to hang off it
    cmp/eq  r1,r12
    bt      5f
    cmp/eq  r1,r13
    bf      6f
5:  mov     r9,r4
    DL      80,r5
    mov     #0,r6
    DL_CALL 76
    DL      68,r2
    DL      84,r1
    mov.w   r2,@r1
    DL      88,r2
    DL      64,r1
    mov.w   r2,@r1
    bra     dl_frame
    nop
6:  DL      92,r2                   ! on down
    DL      64,r1
    mov.w   r2,@r1
    mov.l   @(40,r8),r1
    mov.l   @r1,r2
    sub     r11,r2
    bra     dl_out
    mov.l   r2,@r1
dl_frame:
    mov     r9,r4                   ! a frame on
    DL_CALL 72
dl_out:
    add     #8,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! M_TestClimbPos(item, radius r5, side r6, -height, height, r1) -> r0.
dl_climb:
    sts.l   pr,@-r15
    mov.l   r1,@-r15                ! the shift's address
    mov.l   @(56,r8),r7
    mov.l   r7,@-r15                ! the height
    neg     r7,r7
    mov     r9,r4
    mov.l   @(44,r8),r0
    jsr     @r0
    nop
    add     #8,r15
    lds.l   @r15+,pr
    rts
    nop

! void dc_lara_col_up_ladder(const uint32_t *c);   lara/col/climb.c M_UpLadder
! Up a ladder into the world: let go off it; in the climb up, at a step of
! its cycle (none, one or two steps up): the ladder above tested at both
! sides; none, or forward let go: the stance (a frame on, past the start);
! a ledge or crawl above: the stance a frame on, and (the sides level) a
! pull up onto it or into the crawl; else on up.
! c: 0 item  4 coll  8 release(item)  12 Item_TestAnimEqual  16 LA(LADDER_UP)
! 20 Item_TestFrameEqual  24 Item_TestFrameRange  28 the left shift's start
! 32 its end  36 the right shift's frame  40 &pos.y  44 M_TestClimbUpPos
! 48 the right width  52 the left width  56 &g_Input  60 &goal_anim_state
! 64 LS(CLIMB_STANCE)  68 Lara_Animate  72 LS(PULL_UP)  76 LS(CLIMB_TO_CRAWL)
! 80 &required_anim_state  84 LS(CROUCH_IDLE)  88 &crouching  92 LS(CLIMBING)
! COLL_INFO: 72 radius
! r8 c  r9 item  r10 coll  r11 the step up (negative)  r12 result_r
! r13 result_l.  Frame: 0 shift_r  4 ledge_r  8 shift_l  12 ledge_l
    .macro UL off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro UL_CALL off
    UL      \off,r0
    jsr     @r0
    nop
    .endm
    .macro UL_STANCE
    UL      64,r2
    UL      60,r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_up_ladder
_dc_lara_col_up_ladder:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r11,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-16,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     r9,r4                   ! let go: off
    UL_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bf      ul_out
    mov     r9,r4                   ! in the climb up
    mov.l   @(16,r8),r5
    UL_CALL 12
    extu.b  r0,r0
    tst     r0,r0
    bt      ul_out
    mov     r9,r4                   ! at a step of its cycle
    mov     #0,r5
    UL_CALL 20
    extu.b  r0,r0
    mov     #0,r11
    tst     r0,r0
    bf      1f
    mov     r9,r4
    mov.l   @(28,r8),r5
    mov.l   @(32,r8),r6
    UL_CALL 24
    extu.b  r0,r0
    mov     #-128,r11
    shll    r11                     ! one step: -256
    tst     r0,r0
    bf      1f
    mov     r9,r4
    mov.l   @(36,r8),r5
    UL_CALL 20
    extu.b  r0,r0
    shll    r11                     ! two: -512
    tst     r0,r0
    bt      ul_out
1:  mov.l   @(40,r8),r1             ! up a step to test
    mov.l   @r1,r2
    add     r11,r2
    mov     #-128,r3
    shll    r3
    add     r3,r2
    mov.l   r2,@r1
    mov     #0,r0
    mov.l   r0,@r15
    mov.l   r0,@(4,r15)
    mov.l   r0,@(8,r15)
    mov.l   r0,@(12,r15)
    mov     r10,r1                  ! the right
    add     #72,r1
    mov.l   @r1,r5
    mov.l   @(48,r8),r6
    add     r5,r6
    mov     r15,r1
    bsr     ul_climb
    nop
    mov     r0,r12
    mov     r10,r1                  ! the left
    add     #72,r1
    mov.l   @r1,r5
    mov.l   @(52,r8),r6
    add     r5,r6
    neg     r6,r6
    mov     r15,r1
    add     #8,r1
    bsr     ul_climb
    nop
    mov     r0,r13
    mov.l   @(40,r8),r1             ! back down the step
    mov.l   @r1,r2
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    add     r3,r2
    mov.l   r2,@r1
    tst     r12,r12                 ! none, or forward let go: the stance
    bt      2f
    tst     r13,r13
    bt      2f
    UL      56,r1
    mov.l   @r1,r0
    tst     #1,r0
    bf      3f
2:  UL_STANCE
    tst     r11,r11
    bt      ul_out
    bra     ul_frame
    nop
3:  cmp/pz  r12                     ! a ledge or crawl above
    bf      4f
    cmp/pz  r13
    bt      ul_on
4:  UL_STANCE
    mov     r9,r4
    UL_CALL 68
    mov.l   @(12,r15),r1            ! the sides level
    mov.l   @(4,r15),r2
    sub     r2,r1
    cmp/pz  r1
    bt      5f
    neg     r1,r1
5:  mov     #120,r2
    cmp/gt  r2,r1
    bt      ul_out
    mov     #-1,r1                  ! a pull up onto it
    cmp/eq  r1,r12
    bt      6f
    cmp/eq  r1,r13
    bf      7f
6:  UL      72,r2
    UL      60,r1
    mov.w   r2,@r1
    mov.l   @(4,r15),r1             ! (ledge_r + ledge_l) / 2 - 256
    mov.l   @(12,r15),r2
    add     r2,r1
    mov     r1,r2
    shll    r2
    movt    r2
    add     r2,r1
    shar    r1
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    sub     r3,r1
    mov.l   @(40,r8),r3
    mov.l   @r3,r2
    add     r1,r2
    bra     ul_out
    mov.l   r2,@r3
7:  UL      76,r2                   ! into the crawl
    UL      60,r1
    mov.w   r2,@r1
    UL      84,r2
    UL      80,r1
    mov.w   r2,@r1
    mov     #1,r0
    UL      88,r1
    mov     #1,r0
    bra     ul_out
    mov.b   r0,@r1
ul_on:
    UL      92,r2                   ! on up
    UL      60,r1
    mov.w   r2,@r1
    mov.l   @(40,r8),r1
    mov.l   @r1,r2
    sub     r11,r2
    bra     ul_out
    mov.l   r2,@r1
ul_frame:
    mov     r9,r4
    UL_CALL 68
ul_out:
    add     #16,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r11
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! M_TestClimbUpPos(item, radius r5, side r6, &shift r1, &ledge r1 + 4) -> r0.
ul_climb:
    sts.l   pr,@-r15
    mov     r1,r7
    add     #4,r1
    mov.l   r1,@-r15                ! &ledge
    mov     r9,r4
    mov.l   @(44,r8),r0
    jsr     @r0
    nop
    add     #4,r15
    lds.l   @r15+,pr
    rts
    nop

! void dc_lara_col_stance_ladder(const uint32_t *c);   lara/col/climb.c
! M_StanceLadder
! Still on a ladder into the world: let go off it; at rest on it: forward
! (not pulling up already): the ladder above tested; a ledge or crawl above
! (the sides level): a pull up onto it or into the crawl; else up, by the
! sides' shift. Back (not hanging already): the ladder below tested; both
! sides on it: down, by their shift; else to hang off it.
! c: 0 item  4 coll  8 release(item)  12 Item_TestAnimEqual  16 LA(LADDER_IDLE)
! 20 &g_Input  24 &goal_anim_state  28 LS(PULL_UP)  32 LS(CLIMB_STANCE)
! 36 M_TestClimbUpPos  40 the right width  44 the left width  48 &pos.y
! 52 LS(CLIMB_TO_CRAWL)  56 &required_anim_state  60 LS(CROUCH_IDLE)
! 64 &crouching  68 LS(CLIMBING)  72 LS(HANG)  76 M_TestClimbPos
! 80 M_CLIMB_HEIGHT  84 LS(CLIMB_DOWN)
! COLL_INFO: 72 radius
! r8 c  r9 item  r10 coll  r12 result_r  r13 result_l
! Frame: 0 shift_r  4 ledge_r  8 shift_l  12 ledge_l
    .macro SN off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro SN_CALL off
    SN      \off,r0
    jsr     @r0
    nop
    .endm
    .macro SN_GOAL off
    SN      \off,r2
    mov.l   @(24,r8),r1
    mov.w   r2,@r1
    .endm
    .text
    .align 2
    .global _dc_lara_col_stance_ladder
_dc_lara_col_stance_ladder:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    mov.l   r10,@-r15
    mov.l   r12,@-r15
    mov.l   r13,@-r15
    sts.l   pr,@-r15
    add     #-16,r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r10
    mov     #0,r0
    mov.l   r0,@r15
    mov.l   r0,@(4,r15)
    mov.l   r0,@(8,r15)
    mov.l   r0,@(12,r15)
    mov     r9,r4                   ! let go: off
    SN_CALL 8
    extu.b  r0,r0
    tst     r0,r0
    bf      sn_out
    mov     r9,r4                   ! at rest on it
    mov.l   @(16,r8),r5
    SN_CALL 12
    extu.b  r0,r0
    tst     r0,r0
    bt      sn_out
    mov.l   @(20,r8),r1
    mov.l   @r1,r0
    tst     #1,r0
    bt      sn_back
    mov.l   @(24,r8),r1             ! forward: not pulling up already
    mov.w   @r1,r1
    mov.l   @(28,r8),r2
    cmp/eq  r2,r1
    bt      sn_out
    SN_GOAL 32
    mov.l   @(40,r8),r6             ! the ladder above, right and left
    mov     r15,r1
    bsr     sn_up
    nop
    mov     r0,r12
    mov.l   @(44,r8),r6
    neg     r6,r6
    mov     r15,r1
    add     #8,r1
    bsr     sn_up
    nop
    mov     r0,r13
    tst     r12,r12
    bt      sn_out
    tst     r13,r13
    bt      sn_out
    cmp/pz  r12                     ! a ledge or crawl above
    bf      1f
    cmp/pz  r13
    bt      sn_upon
1:  mov.l   @(12,r15),r1            ! the sides level
    mov.l   @(4,r15),r2
    sub     r2,r1
    cmp/pz  r1
    bt      2f
    neg     r1,r1
2:  mov     #120,r2
    cmp/gt  r2,r1
    bt      sn_out
    mov     #-1,r1                  ! both a ledge: a pull up
    cmp/eq  r1,r12
    bf      3f
    cmp/eq  r1,r13
    bf      3f
    SN_GOAL 28
    mov.l   @(4,r15),r1
    mov.l   @(12,r15),r2
    add     r2,r1
    mov     r1,r2
    shll    r2
    movt    r2
    add     r2,r1
    shar    r1
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    sub     r3,r1
    bra     sn_y
    nop
3:  SN_GOAL 52                      ! into the crawl
    SN      60,r2
    SN      56,r1
    mov.w   r2,@r1
    mov     #1,r0
    SN      64,r1
    mov     #1,r0
    bra     sn_out
    mov.b   r0,@r1
sn_upon:
    mov.l   @r15,r2                 ! up, by the sides' shift
    mov.l   @(8,r15),r1             ! the shift: the left's
    tst     r2,r2
    bt      6f
    tst     r1,r1
    bf      4f
    bra     6f
    mov     r2,r1                   ! the left none: the right's
4:  mov     r2,r3                   ! both: the same side, the farther
    xor     r1,r3
    cmp/pz  r3
    bf      sn_out
    cmp/pl  r2
    bf      5f
    cmp/gt  r1,r2
    bf      6f
    bra     6f
    mov     r2,r1
5:  cmp/gt  r2,r1
    bf      6f
    mov     r2,r1
6:  mov     r1,r4                   ! (the shift kept from SN_GOAL)
    SN_GOAL 68
    bra     sn_y
    mov     r4,r1
sn_back:
    tst     #2,r0                   ! back: not hanging already
    bt      sn_out
    mov.l   @(24,r8),r1
    mov.w   @r1,r1
    SN      72,r2
    cmp/eq  r2,r1
    bt      sn_out
    SN_GOAL 32
    mov.l   @(48,r8),r1             ! the ladder below
    mov.l   @r1,r2
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    add     r3,r2
    mov.l   r2,@r1
    mov.l   @(40,r8),r6
    mov     r15,r1
    bsr     sn_down
    nop
    mov     r0,r12
    mov.l   @(44,r8),r6
    neg     r6,r6
    mov     r15,r1
    add     #8,r1
    bsr     sn_down
    nop
    mov     r0,r13
    mov.l   @(48,r8),r1
    mov.l   @r1,r2
    mov     #127,r3
    add     #127,r3
    add     #2,r3
    sub     r3,r2
    mov.l   r2,@r1
    tst     r12,r12
    bt      sn_out
    tst     r13,r13
    bt      sn_out
    mov.l   @r15,r2                 ! the shift: the left's
    mov.l   @(8,r15),r1
    tst     r2,r2
    bt      9f
    tst     r1,r1
    bt      9f
    mov     r2,r3                   ! both: the same side, the farther
    xor     r1,r3
    cmp/pz  r3
    bf      sn_out
    cmp/pz  r2
    bt      7f
    cmp/gt  r2,r1
    bf      9f
    bra     9f
    mov     r2,r1
7:  cmp/pl  r2
    bf      9f
    cmp/gt  r1,r2
    bf      9f
    mov     r2,r1
9:  mov     #1,r2                   ! both on it: down
    cmp/eq  r2,r12
    bf      10f
    cmp/eq  r2,r13
    bf      10f
    SN      84,r2
    mov.l   @(24,r8),r3
    mov.w   r2,@r3
    bra     sn_y
    nop
10: SN_GOAL 72                      ! else to hang off it
    bra     sn_out
    nop
sn_y:
    mov.l   @(48,r8),r3             ! pos.y += r1
    mov.l   @r3,r2
    add     r1,r2
    mov.l   r2,@r3
sn_out:
    add     #16,r15
    lds.l   @r15+,pr
    mov.l   @r15+,r13
    mov.l   @r15+,r12
    mov.l   @r15+,r10
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8

! M_TestClimbUpPos(item, radius, radius + r6 (signed), &shift r1, r1 + 4).
sn_up:
    sts.l   pr,@-r15
    mov     r10,r2
    add     #72,r2
    mov.l   @r2,r5
    cmp/pz  r6
    bt      1f
    sub     r5,r6                   ! left: -(radius + width)
    bra     2f
    nop
1:  add     r5,r6
2:  mov     r1,r7
    add     #4,r1
    mov.l   r1,@-r15
    mov     r9,r4
    SN_CALL 36
    add     #4,r15
    lds.l   @r15+,pr
    rts
    nop

! M_TestClimbPos(item, radius, side, -height, height, &shift r1).
sn_down:
    sts.l   pr,@-r15
    mov     r10,r2
    add     #72,r2
    mov.l   @r2,r5
    cmp/pz  r6
    bt      1f
    sub     r5,r6
    bra     2f
    nop
1:  add     r5,r6
2:  mov.l   r1,@-r15
    SN      80,r7
    mov.l   r7,@-r15
    neg     r7,r7
    mov     r9,r4
    SN_CALL 76
    add     #8,r15
    lds.l   @r15+,pr
    rts
    nop

! void dc_lara_extra_misc(const uint32_t *c);   lara/state/extra.c
! M_Breath (mode 0), M_TrainKill (1), M_JailWakeUp (2)
! A breath taken: standing again, out of the scripted animation, the hands
! free, the camera chasing (but a heavy one), the field of view back. Hit
! by the train: the camera fixed on it, no hit side, on the ground, dead,
! on the floor, the death counted near the end. Waking in the cell: at the
! end, a frame on, and (with cinematics) placed where her hips were.
! c: 0 item  4 the mode  8 Item_SwitchToAnim  12 LA(STAND_IDLE)
! 16 &goal_anim_state  20 &current_anim_state  24 LS(STOP)  28 &extra_anim
! 32 &gun_status  36 LGS_ARMLESS  40 &g_Camera.type  44 CAM_HEAVY
! 48 CAM_CHASE  52 Viewport_AlterFOV  56 FOV_MODE_GAME  60 &g_Camera.num
! 64 Camera_GetDynamicFixedObjectIdx  68 CAM_FIXED  72 &g_Camera.speed
! 76 &hit_direction  80 DIR_UNKNOWN  84 &gravity  88 Lara_Kill
! 92 floor(item)  96 Item_TestFrameEqual  100 &death_timer  104 Item_Animate
! 108 &enable_cinematics  112 hips(item)
! r8 c  r9 item
    .macro XM off, reg
    .if \off <= 60
    mov.l   @(\off,r8),\reg
    .else
    mov     #\off,r0
    mov.l   @(r0,r8),\reg
    .endif
    .endm
    .macro XM_CALL off
    XM      \off,r0
    jsr     @r0
    nop
    .endm
    .text
    .align 2
    .global _dc_lara_extra_misc
_dc_lara_extra_misc:
    mov.l   r8,@-r15
    mov.l   r9,@-r15
    sts.l   pr,@-r15
    mov     r4,r8
    mov.l   @r8,r9
    mov.l   @(4,r8),r0
    cmp/eq  #1,r0
    bt      xm_train
    cmp/eq  #2,r0
    bt      xm_jail
    mov     r9,r4                   ! a breath: standing again
    mov.l   @(12,r8),r5
    mov     #0,r6
    XM_CALL 8
    mov.l   @(24,r8),r2
    mov.l   @(16,r8),r1
    mov.w   r2,@r1
    mov.l   @(20,r8),r1
    mov.w   r2,@r1
    mov     #0,r0
    mov.l   @(28,r8),r1
    mov.b   r0,@r1
    mov.l   @(36,r8),r2
    mov.l   @(32,r8),r1
    mov.l   r2,@r1
    mov.l   @(40,r8),r1             ! the camera chasing, but a heavy one
    mov.l   @r1,r2
    mov.l   @(44,r8),r3
    cmp/eq  r3,r2
    bt      1f
    mov.l   @(48,r8),r2
    mov.l   r2,@r1
1:  mov     #-1,r4                  ! the field of view back
    mov.l   @(56,r8),r5
    XM_CALL 52
    bra     xm_out
    nop
xm_train:
    XM_CALL 64                      ! the camera fixed on it
    XM      60,r1
    mov     r0,r2
    mov.w   r2,@r1
    XM      68,r2
    mov.l   @(40,r8),r1
    mov.l   r2,@r1
    mov     #1,r2
    XM      72,r1
    mov.w   r2,@r1
    XM      80,r2                   ! no hit side
    XM      76,r1
    mov.w   r2,@r1
    mov     #0,r2                   ! on the ground, dead
    XM      84,r1
    mov.b   r2,@r1
    XM_CALL 88
    mov     r9,r4                   ! on the floor
    XM_CALL 92
    mov     r9,r4                   ! the death counted near the end
    mov     #-30,r5
    XM_CALL 96
    extu.b  r0,r0
    tst     r0,r0
    bt      xm_out
    mov     #1,r2
    XM      100,r1
    bra     xm_out
    mov.w   r2,@r1
xm_jail:
    mov     r9,r4                   ! at the end
    mov     #-2,r5
    XM_CALL 96
    extu.b  r0,r0
    tst     r0,r0
    bt      xm_out
    mov     r9,r4                   ! a frame on
    XM_CALL 104
    XM      108,r1                  ! with cinematics: at her hips
    mov.b   @r1,r0
    tst     r0,r0
    bt      xm_out
    mov     r9,r4
    XM_CALL 112
xm_out:
    lds.l   @r15+,pr
    mov.l   @r15+,r9
    rts
    mov.l   @r15+,r8
