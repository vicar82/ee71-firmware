    .text
    .globl cave
cave:
    // r6 = struct ptr (save early), R0-R3 untouched until MATCH
    r6 = r0
    // candidate A: fname ptr at +0
    r4 = memw(r6 + #0)
    r5 = #0xafffffff
    { p0 = cmp.gtu(r4, r5)
      if (!p0.new) jump:nt TRY_B }
    r5 = #0xd0000000
    { p0 = cmp.gtu(r5, r4)
      if (!p0.new) jump:nt TRY_B }
    // deref fname+4 == "_ml1" ?
    r4 = memw(r4 + #4)
    r5 = #0x316c6d5f
    { p0 = cmp.eq(r4, r5)
      if (p0.new) jump:nt MATCH }
    r4 = memw(r6 + #0)
    r4 = memw(r4 + #0)
    r5 = #0x746c6672
    { p0 = cmp.eq(r4, r5)
      if (p0.new) jump:nt MATCH }
TRY_B:
    r4 = memw(r6 + #4)
    r5 = #0xafffffff
    { p0 = cmp.gtu(r4, r5)
      if (!p0.new) jump:nt ORIG }
    r5 = #0xd0000000
    { p0 = cmp.gtu(r5, r4)
      if (!p0.new) jump:nt ORIG }
    r4 = memw(r4 + #4)
    r5 = #0x316c6d5f
    { p0 = cmp.eq(r4, r5)
      if (p0.new) jump:nt MATCH }
    r4 = memw(r6 + #4)
    r4 = memw(r4 + #0)
    r5 = #0x746c6672
    { p0 = cmp.eq(r4, r5)
      if (!p0.new) jump:nt ORIG }
MATCH:
    r7 = lr
    // log 1: "@%08x" with LR
    r1 = #0xc17fec24   // str1 (cave+0x110)
    r3 = r7
    r0 = #0xc38aeb30
    r2 = #0x16134
    r5 = #0xc0cb2830
    callr r5
    // log 2: "@%s" with assert fmt text
    r1 = #0xc17fec2a   // str2 (cave+0x118)
    r3 = memw(r6 + #0)
    r0 = #0xc38aeb30
    r2 = #0x16134
    r5 = #0xc0cb2830
    callr r5
    jumpr r7
ORIG:
    .word 0xebf41c30
    .word 0xf5034010
    .word 0xf5014212
    r5 = #0xc0c9fdc0
    jumpr r5
