//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.mem.*;

public class FindMcfg extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        Address start = toAddr(0xc2388000L);
        Address end = toAddr(0xc2388000L + 0x6722e0L);
        String[] pats = { "SW_DEFAULT", "MCFG", "/ds/atcop/strings/bandpref" };
        for (String p : pats) {
            byte[] pb = p.getBytes("US-ASCII");
            Address hit = mem.findBytes(start, end, pb, null, true, monitor);
            int cnt = 0;
            while (hit != null && cnt < 6) {
                println("PAT " + p + " @ " + hit);
                long off = hit.getOffset() - 0x30;
                if (off < start.getOffset()) off = start.getOffset();
                MemoryBufferImpl buf = new MemoryBufferImpl(mem, toAddr(off));
                StringBuilder sb = new StringBuilder();
                for (int i = 0; i < 0x90; i += 4) {
                    try { sb.append(String.format("%08x ", buf.getInt(i)));
                          if (i % 16 == 12) sb.append("| "); } catch (Exception e) { break; }
                }
                println("  ctx(-0x30): " + sb);
                hit = mem.findBytes(hit.add(1), end, pb, null, true, monitor);
                cnt++;
            }
        }
    }
}
