# The clouds over a row of the map (rowClouds in MapDraw.h, there in C++ for the simulator). dxcard.py puts it on the card as a block of a picture, drawMap brings it in.
# So it takes no program memory. It may lie anywhere and knows no address of the game: what it needs comes in registers.
# a0 line: the row, a1 part: its clouds, a2 y: the row on the map picture, a3 &view.drift, what else it needs of view lies behind it
  .equ Cover, 140         # what clouds cover, in bytes from the row on
  .equ Shift, 3           # view.shift, view.clearEnd, view.clearing from view.drift on
  .equ End, 52
  .equ List, 56
  .equ High, 26           # so many rows up and down a clearing goes
  .option norelax
  addi sp, sp, -16
  sw ra, 0(sp)
  sw s0, 4(sp)
  sw s1, 8(sp)
  sw s2, 12(sp)
  addi a4, a0, Cover      # nothing covered yet
  addi a5, a0, Cover + 88
0:
  sw zero, 0(a4)
  sw zero, 4(a4)
  addi a4, a4, 8
  bne a4, a5, 0b
# where a clearing lies in this row, noted in the same words
  lw s2, End(a3)
  addi s1, a3, List
  lui t6, 0xFFFF0         # its rim: 2 of 4 dots go
  andi a5, a2, 4
  beqz a5, 1f
  not t6, t6
1:
  beq s1, s2, 5f
  lbu t1, 0(s1)           # where the unit's picture begins, 40 more, and its middle
  addi t1, t1, -28
  lbu a5, 1(s1)           # the row it begins in, its low 8 bits
  addi s1, s1, 2
  sub a5, a2, a5
  addi a5, a5, -13
  slli a5, a5, 24
  srai a5, a5, 24
  bgez a5, 2f
  neg a5, a5
2:
  li a4, High
  bgeu a5, a4, 1b
  la t5, 9f
  add t5, t5, a5
  mv t3, t6
  lbu a5, 0(t5)
  jal ra, 3f
  li t3, -1               # without the rim
  lbu a5, 0(t5)
  slli a5, a5, 1
  addi a5, a5, -38
  jal ra, 3f
  j 1b
3:                        # t3 into the words from t1 - a5 to t1 + a5 - 1
  blez a5, 44f
  sub a4, t1, a5
  add a5, a5, t1
  addi a5, a5, -1
  bgez a4, 31f
  li a4, 0
31:
  li t2, 175
  bge t2, a5, 32f
  mv a5, t2
32:
  li s0, -1
  slli t0, a4, 2
  sll s0, s0, t0          # the first word's
  srli a4, a4, 3
  srai t0, a5, 3
  sub t0, t0, a4          # how many more words
  bltz t0, 44f
  slli a4, a4, 2
  add a4, a4, a0
  slli a5, a5, 2
  addi a5, a5, 3
  not t4, a5              # the last word's
  and s0, s0, t3
  beqz t0, 34f
33:
  lw a5, Cover(a4)
  or a5, a5, s0
  sw a5, Cover(a4)
  addi a4, a4, 4
  mv s0, t3
  addi t0, t0, -1
  bnez t0, 33b
34:
  li a5, -1
  srl a5, a5, t4
  and s0, s0, a5
  lw a5, Cover(a4)
  or a5, a5, s0
  sw a5, Cover(a4)
44:
  ret
# the clouds
5:
  lbu a5, Shift(a3)
  andi a2, a2, 1
  srli a5, a5, 3
  slli a5, a5, 2
  add t5, a0, a5
  addi t5, t5, -4         # the first word on the screen
  addi t6, t5, 68         # and the last
  lbu a5, 0(a3)
  bnez a2, 51f            # the even rows' go the other way
  xori a5, a5, 14
51:
  srli a4, a5, 3
  slli a4, a4, 2
  add a0, a0, a4
  addi a0, a0, -8         # where the clouds begin
  andi a5, a5, 7
  add a5, a5, a2
  slli s1, a5, 2          # how far they go to the left in the words, and the rest to the right
  not s2, s1
  li t3, 0x0F0F0F0F
  li t4, 0x11111111
  lw a2, 0(a1)            # 2 bits for each 16 pixels
  addi a1, a1, 2
  li t1, 0                # what goes over from the 8 pixels before
6:
  li t0, 0
  bgez a2, 62f
  addi a1, a1, 2
  lhu t0, 0(a1)
  slli a5, a2, 1
  bltz a5, 61f
  addi a1, a1, 2          # a whole word: some are missing
  lhu a5, 0(a1)
  slli a5, a5, 16
  or t0, t0, a5
  j 62f
61:                       # half a word: all 8, 0 to 3 for the colors 1, 6, 9, 14
  slli a5, t0, 14
  or a5, a5, t0
  li a4, 0x33333333
  and a5, a5, a4
  slli a4, a5, 2
  and a5, a5, t4
  add a5, a5, a4
  add t0, a5, t4
62:
  slli a2, a2, 2
  and s0, t0, t3
  jal ra, 7f
  srli s0, t0, 4
  and s0, s0, t3
  jal ra, 7f
  bgeu t6, a0, 6b
  lw ra, 0(sp)
  lw s0, 4(sp)
  lw s1, 8(sp)
  lw s2, 12(sp)
  addi sp, sp, 16
  ret
7:                        # 4 dots into the word at a0
  sll a5, s0, s1
  or a5, a5, t1
  srli t1, s0, 1
  srl t1, t1, s2
  bltu a0, t5, 8f
  srli a4, a5, 1
  or a4, a4, a5
  and a4, a4, t4
  slli s0, a4, 4
  sub a4, s0, a4
  lw s0, Cover(a0)
  not s0, s0
  and a4, a4, s0
  sw a4, Cover(a0)
  lw s0, 0(a0)
  xor a5, a5, s0
  and a5, a5, a4
  xor a5, a5, s0
  sw a5, 0(a0)
8:
  addi a0, a0, 4
  ret
9:                        # half as wide as a clearing is, with its rim, for each row from its middle on
  .byte 30,30,30,30,30,29,29,29,29,28,28,27,27,26,25,25,24,23,22,20,19,18,16,14,12,8
