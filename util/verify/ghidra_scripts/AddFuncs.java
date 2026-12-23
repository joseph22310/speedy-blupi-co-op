// Create functions at addresses the auto-analysis missed (callbacks only referenced as data)
// and export their decompiled C in the same format as ExportAll.
// Args: <output directory> <hex address> [<hex address> ...]
import java.io.File;
import java.io.PrintWriter;

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class AddFuncs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File outDir = new File(args[0]);
        outDir.mkdirs();
        DecompInterface ifc = new DecompInterface();
        ifc.openProgram(currentProgram);
        PrintWriter list = new PrintWriter(new File(outDir, "extra_functions.tsv"), "UTF-8");
        PrintWriter c = new PrintWriter(new File(outDir, "extra_decompiled.c"), "UTF-8");
        for (int i = 1; i < args.length; i++) {
            Address a = toAddr(Long.parseLong(args[i], 16));
            if (getInstructionAt(a) == null) {
                new DisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
            }
            Function f = getFunctionAt(a);
            if (f == null) {
                f = createFunction(a, null);
            }
            if (f == null) {
                println("could not create function at " + a);
                continue;
            }
            list.printf("%s\t%d\t%s\t%s%n", f.getEntryPoint(), f.getBody().getNumAddresses(), f.getName(),
                    f.getCallingConventionName());
            DecompileResults res = ifc.decompileFunction(f, 180, monitor);
            c.printf("%n// ===== FUNC %s %s size=%d =====%n", f.getEntryPoint(), f.getName(),
                    f.getBody().getNumAddresses());
            if (res != null && res.decompileCompleted()) {
                c.print(res.getDecompiledFunction().getC());
            } else {
                c.printf("// decompile failed: %s%n", res == null ? "null" : res.getErrorMessage());
            }
        }
        list.close();
        c.close();
    }
}
