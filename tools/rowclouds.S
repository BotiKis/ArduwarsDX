# The clouds over a row of the map (rowClouds in MapDraw.h, there in C++ for the simulator). dxcard.py puts it on the card as a block of a picture, drawMap brings it in.
# So it takes no program memory. It may lie anywhere and knows no address of the game: what it needs comes in registers.
# a0 line: the row, a1 last: a bit for each layer that is there, a2 odd: the row's last bit, -1: only past them, a3 &view.drift, view.shift 4 bytes behind it, a4 partComes, a5 partOver
  .option norelax
  addi sp, sp, -48
  sw ra, 0(sp)
  sw s0, 4(sp)
  sw s1, 8(sp)
  sw s2, 12(sp)
  sw s3, 16(sp)
  sw s4, 20(sp)
  sw s5, 24(sp)
  sw s6, 28(sp)
  sw s7, 32(sp)
  sw s8, 36(sp)
  sw s9, 40(sp)
  sw s10, 44(sp)
  mv s3, a0
  mv s4, a1
  slli s5, a2, 2
  mv s6, a3
  mv s7, a4
  mv s8, a5
  lbu t0, 4(a3)
  srli t0, t0, 3
  slli t0, t0, 2
  add s10, a0, t0
  addi s10, s10, -4       # the first word on the screen
  bltz s5, 10f
  addi t0, a0, 140        # nothing covered yet
  addi t1, a0, 228
0:
  sw zero, 0(t0)
  addi t0, t0, 4
  bne t0, t1, 0b
10:                       # a layer
  andi t0, s4, 1
  beqz t0, 12f
  jalr s7
  mv s9, a0
  bltz s5, 8f
  addi a2, a0, 2          # its words
  lbu t0, 0(s6)
  srli t1, t0, 3
  slli t1, t1, 2
  add a0, s3, t1
  addi a0, a0, -8         # its first word in the row
  andi a1, t0, 7          # how far it goes to the left in its words, and the rest to the right
  slli a1, a1, 2
  add a1, a1, s5
  li a5, 31
  sub a5, a5, a1
  li t5, 0x0F0F0F0F
  li a7, 0x11111111
  li t6, 0x33333333
  sll ra, t5, s5          # what a full word covers: all even places, or all odd ones
  not s1, ra
  lw a4, 0(s9)            # 2 bits for each 16 pixels
  addi t4, s10, 68        # the last word on the screen
  li t1, 0                # what goes over from the 8 pixels before
  li t2, 0                # those before are all there
1:
  bltz a4, 2f
  slli a4, a4, 2
  li t2, 0
  beqz t1, 9f
  li t0, 0
  j 4f
2:
  addi a2, a2, 2
  lhu t0, 0(a2)
  slli a4, a4, 1
  bltz a4, 3f
  slli a4, a4, 1          # a whole word: some are missing
  addi a2, a2, 2
  lhu t2, 0(a2)
  slli t2, t2, 16
  or t0, t0, t2
  li t2, 0
  j 4f
3:
  slli a4, a4, 1          # half a word: all 8, 0 to 3 for the colors 1, 6, 9, 14
  slli t3, t0, 14
  or t0, t0, t3
  and t0, t0, t6
  slli t3, t0, 2
  and t0, t0, a7
  add t0, t0, t3
  add t0, t0, a7
  beqz t2, 5f
  bltu a0, s10, 6f
  and a6, t0, t5          # all here and all before: no need to look which ones
  srli t0, t0, 4
  and t0, t0, t5
  sll s0, a6, a1
  or s0, s0, t1
  lw t3, 0(a0)
  and t3, t3, s1
  or t3, t3, s0
  sw t3, 0(a0)
  sw ra, 140(a0)
  srli a6, a6, 1
  srl a6, a6, a5
  sll s0, t0, a1
  or s0, s0, a6
  lw t3, 4(a0)
  and t3, t3, s1
  or t3, t3, s0
  sw t3, 4(a0)
  sw ra, 144(a0)
  j 66f
5:
  li t2, 1
4:
  bltu a0, s10, 6f
  and a6, t0, t5
  sll s0, a6, a1
  or s0, s0, t1
  jal t1, 7f
  srli a6, a6, 1
  srl a6, a6, a5
  srli s0, t0, 4
  and s0, s0, t5
  sll s0, s0, a1
  or s0, s0, a6
  addi a0, a0, 4
  jal t1, 7f
  addi a0, a0, -4
6:
  srli t0, t0, 4
  and t0, t0, t5
66:
  srli t0, t0, 1
  srl t1, t0, a5
9:
  addi a0, a0, 8
  bgeu t4, a0, 1b
8:                        # behind it
  lbu t0, 0(s9)
  slli t0, t0, 2
  add a0, s9, t0
  jalr s8
12:
  addi s6, s6, 1
  srli s4, s4, 1
  bnez s4, 10b
  lw ra, 0(sp)
  lw s0, 4(sp)
  lw s1, 8(sp)
  lw s2, 12(sp)
  lw s3, 16(sp)
  lw s4, 20(sp)
  lw s5, 24(sp)
  lw s6, 28(sp)
  lw s7, 32(sp)
  lw s8, 36(sp)
  lw s9, 40(sp)
  lw s10, 44(sp)
  addi sp, sp, 48
  ret
7:                        # s0 over the word at a0
  srli t3, s0, 1
  or t3, t3, s0
  and t3, t3, a7
  slli s2, t3, 4
  sub t3, s2, t3
  lw s2, 0(a0)
  xor s0, s0, s2
  and s0, s0, t3
  xor s0, s0, s2
  sw s0, 0(a0)
  lw s0, 140(a0)
  or s0, s0, t3
  sw s0, 140(a0)
  jr t1
