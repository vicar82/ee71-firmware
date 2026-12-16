//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;

public class DisasmFunc extends GhidraScript {
    @Override
    protected void run() throws Exception {
        FunctionManager fm = currentProgram.getFunctionManager();
        for (long base : new long[]{0xb00f1820L, 0xb0114d00L}) {
            Function f = fm.getFunctionAt(toAddr(base));
            if (f == null) { println("NOT FOUND " + Long.toHexString(base)); continue; }
            println("==== DISASM " + f.getName() + " body " + f.getBody().getMinAddress() + ".." + f.getBody().getMaxAddress() + " ====");
            InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody().getMinAddress(), true);
            int n = 0;
            while (it.hasNext() && n < 120) {
                Instruction ins = it.next();
                if (!f.getBody().contains(ins.getAddress())) break;
                println(ins.getAddress() + ":  " + ins);
                n++;
            }
        }
    }
}
