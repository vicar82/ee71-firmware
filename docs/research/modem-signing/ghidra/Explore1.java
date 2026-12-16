//@category Explore
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.data.StringDataType;

public class Explore1 extends GhidraScript {
    @Override
    protected void run() throws Exception {
        // 1. сколько функций размечено
        FunctionManager fm = currentProgram.getFunctionManager();
        println("FUNCTIONS: " + fm.getFunctionCount());
        // 2. строка dsatcmdp.c
        Address anchor = toAddr(0xc1d492acL);
        println("anchor block: " + currentProgram.getMemory().getBlock(anchor));
        ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(anchor);
        int n = 0;
        for (Reference r : refs) {
            Address from = r.getFromAddress();
            Function f = fm.getFunctionContaining(from);
            println(String.format("XREF @%s in func %s (entry %s)",
                from, f != null ? f.getName() : "?", f != null ? f.getEntryPoint() : "-"));
            if (++n >= 20) break;
        }
        if (n == 0) println("no xrefs to anchor (string may be unreferenced in dead code)");
    }
}
