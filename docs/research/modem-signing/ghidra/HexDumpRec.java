//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.mem.*;

public class HexDumpRec extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        Address p = toAddr(0xc266c878L);
        MemoryBufferImpl b = new MemoryBufferImpl(mem, p);
        for (int row = 0; row < 12; row++) {
            StringBuilder hex = new StringBuilder();
            StringBuilder asc = new StringBuilder();
            for (int i = 0; i < 16; i++) {
                int v = b.getByte(row*16 + i) & 0xff;
                hex.append(String.format("%02x ", v));
                asc.append(v >= 0x20 && v < 0x7f ? (char)v : '.');
            }
            println(String.format("+%03x: %s %s", row*16, hex, asc));
        }
    }
}
