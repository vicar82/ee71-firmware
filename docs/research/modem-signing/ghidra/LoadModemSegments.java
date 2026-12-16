//@category Loader
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.*;
import java.io.*;

public class LoadModemSegments extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String base = "/tmp/nonhlos/out/1271685307/modem/image";
        String[][] segs = {
            {"modem.b02","c0000000","R-X"},
            {"modem.b03","c0010000","RW-"},
            {"modem.b04","c0040000","R-X"},
            {"modem.b05","c0300000","R-X"},
            {"modem.b06","c0640000","RWX"},
            {"modem.b07","c0668000","R-X"},
            {"modem.b08","c0720000","R-X"},
            {"modem.b09","c091d000","R-X"},
            {"modem.b10","c1800000","RW-"},
            {"modem.b11","c1880000","RW-"},
            {"modem.b12","c1900000","R--"},
            {"modem.b13","c2388000","RW-"},
            {"modem.b15","c3fdc000","RW-"},
            {"modem.b16","c3ff0000","R--"},
            {"modem.b17","c4072000","R--"},
            {"modem.b18","c4a0a000","RW-"},
            {"modem.b19","c4a1e000","RWX"},
            {"modem.b20","c4b5f000","RW-"},
            {"modem.b21","b0000000","R-X"},
            {"modem.b22","b0001000","R-X"},
            {"modem.b23","b02a3000","R--"},
            {"modem.b24","b0333000","RW-"},
            {"modem.b26","b08a0000","RW-"},
            {"modem.b27","b08a1000","R--"}
        };
        Memory mem = currentProgram.getMemory();
        for (String[] s : segs) {
            File f = new File(base, s[0]);
            if (!f.exists()) { println("MISSING " + f); continue; }
            byte[] data = new byte[(int) f.length()];
            try (FileInputStream fis = new FileInputStream(f)) {
                if (fis.read(data) != data.length) println("SHORT " + f);
            }
            long va = Long.parseUnsignedLong(s[1], 16);
            Address a = toAddr(va);
            if (mem.getBlock(a) != null) { println("SKIP " + s[0]); continue; }
            MemoryBlock blk = mem.createInitializedBlock(s[0], a,
                new ByteArrayInputStream(data), data.length, monitor, false);
            blk.setRead(true);
            blk.setWrite(s[2].contains("W"));
            blk.setExecute(s[2].contains("X"));
            println("OK " + s[0] + " @0x" + s[1] + " sz=" + data.length);
        }
    }
}
