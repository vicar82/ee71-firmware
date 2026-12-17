    .text
    .globl cave
cave:
    { p0 = cmp.eq(r0, #0)
      if (p0.new) jump:nt ORIG }
    r6 = memw(r0 + #0)
    r5 = #0xafffffff
    { p0 = cmp.gtu(r6, r5)
      if (!p0.new) jump:nt ORIG }
    r5 = #0xd0000000
    { p0 = cmp.gtu(r5, r6)
      if (!p0.new) jump:nt ORIG }
    r4 = memw(r0 + #4)
    { p0 = cmp.eq(r4, #16134)
      if (p0.new) jump:nt MATCH }
    r4 = memw(r0 + #8)
    { p0 = cmp.eq(r4, #16134)
      if (!p0.new) jump:nt ORIG }
MATCH:
    r7 = lr
    r1 = r6
    r0 = #0xc38aeb30
    r2 = #0x39
    r5 = #0xc0cb2830
    callr r5
    jumpr r7
ORIG:
    .word 0xebf41c30
    .word 0xf5034010
    .word 0xf5014212
    r5 = #0xc0c9fdc0
    jumpr r5
