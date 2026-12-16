//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.address.AddressRangeImpl;
import ghidra.program.model.mem.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.scalar.Scalar;

public class FindMagic extends ghidra.app.script.GhidraScript {
    @Override
    protected void run() throws Exception {
        long MAGIC = 0x4746434dL; // "MCFG"
        Memory mem = currentProgram.getMemory();
        FunctionManager fm = currentProgram.getFunctionManager();
        int hits = 0;
        for (MemoryBlock blk : mem.getBlocks()) {
            if (!blk.isExecute() || blk.isInitialized() == false) continue;
            println("scan " + blk.getName() + " @0x" + blk.getStart());
            InstructionIterator it = currentProgram.getListing().getInstructions(blk.getStart(), true);
            while (it.hasNext() && hits < 60) {
                Instruction ins = it.next();
                if (ins.getAddress().getOffset() > blk.getEnd().getOffset()) break;
                for (int i = 0; i < ins.getNumOperands(); i++) {
                    Object op = ins.getOpObjects(i);
                    // проще: строковое представление операнда
                }
                String os = ins.toString();
                // фильтр по строке быстрее, чем перебор scalar'ов
                for (String tok : os.split("[,\\s]+")) {
                    String t = tok.replaceAll("^[^0-9a-fA-F]*", "");
                    if (t.startsWith("0x") || t.startsWith("0X")) t = t.substring(2);
                    if (t.isEmpty()) continue;
                    long v;
                    try { v = Long.parseLong(t, 16); }
                    catch (Exception e) { continue; }
                    if (v == MAGIC || v == (MAGIC & 0xffff) || v == (MAGIC >> 16)) {
                        Function f = fm.getFunctionContaining(ins.getAddress());
                        println(String.format("HIT %s @ %s func=%s", tok, ins.getAddress(),
                            f != null ? f.getName() : "?"));
                        hits++;
                    }
                }
            }
        }
        println("TOTAL HITS: " + hits);
    }
}
