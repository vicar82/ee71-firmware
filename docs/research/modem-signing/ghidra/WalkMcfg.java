//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.mem.*;

public class WalkMcfg extends GhidraScript {
    int u16(MemoryBufferImpl b, int o) throws Exception { return b.getShort(o) & 0xffff; }
    int u32(MemoryBufferImpl b, int o) throws Exception { return b.getInt(o); }
    @Override
    protected void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        Address p = toAddr(0xc266c878L);
        MemoryBufferImpl b = new MemoryBufferImpl(mem, p);
        for (int rec = 0; rec < 40; rec++) {
            byte[] magic = new byte[4];
            b.getBytes(magic, 0);
            String m = new String(magic, "US-ASCII");
            if (!m.equals("MCFG")) { println(String.format("stop @%s magic=%s", p, m)); break; }
            int f1 = u16(b, 4), f2 = u16(b, 6);
            int id = u32(b, 8);
            int len1 = u32(b, 12);
            int len2 = u32(b, 16);
            // тип (SW_DEFAULT / HW_DEFAULT) обычно строкой после заголовка
            byte[] tb = new byte[12];
            b.getBytes(tb, 20);
            String type = new String(tb, "US-ASCII").replaceAll("[^\\x20-\\x7e]", ".").trim();
            println(String.format("rec@%s ver=%d/%d id=0x%x len1=0x%x len2=0x%x type=%s",
                p, f1, f2, id, len1, len2, type));
            // путь и payload — дамп 0x60 после заголовка
            StringBuilder sb = new StringBuilder();
            for (int i = 20; i < 0x80; i += 4) {
                int v = b.getInt(i);
                for (int s = 0; s < 4; s++) {
                    int c = (v >> (8*s)) & 0xff;
                    sb.append(c >= 0x20 && c < 0x7f ? (char)c : '.');
                }
            }
            println("   raw: " + sb);
            // шаг: 24 (заголовок+тип) + выравнивание; попробуем len2 как размер записи
            long step = 20 + 12 + ((len2 + 3) & ~3);
            p = p.add(step);
            b = new MemoryBufferImpl(mem, p);
        }
    }
}
