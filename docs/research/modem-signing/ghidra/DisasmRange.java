//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;

public class DisasmRange extends GhidraScript {
    @Override
    protected void run() throws Exception {
        long[][] ranges = {
            {0xb00f1e40L, 0xb00f2060L},
        };
        for (long[] r : ranges) {
            println(String.format("==== RANGE %x..%x ====", r[0], r[1]));
            InstructionIterator it = currentProgram.getListing().getInstructions(toAddr(r[0]), true);
            while (it.hasNext()) {
                Instruction ins = it.next();
                if (ins.getAddress().getOffset() > r[1]) break;
                println(ins.getAddress() + ":  " + ins);
            }
        }
    }
}
