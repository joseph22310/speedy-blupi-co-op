// Export function list and decompiled C for every function.
// Args: <output directory>
import java.io.File;
import java.io.PrintWriter;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

public class ExportAll extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File outDir = new File(args[0]);
        outDir.mkdirs();
        DecompInterface ifc = new DecompInterface();
        ifc.openProgram(currentProgram);
        PrintWriter list = new PrintWriter(new File(outDir, "functions.tsv"), "UTF-8");
        PrintWriter c = new PrintWriter(new File(outDir, "decompiled.c"), "UTF-8");
        FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
        int n = 0;
        while (it.hasNext() && !monitor.isCancelled()) {
            Function f = it.next();
            if (f.isExternal() || f.isThunk()) {
                list.printf("%s\t%d\t%s\tTHUNK%n", f.getEntryPoint(), f.getBody().getNumAddresses(), f.getName());
                continue;
            }
            list.printf("%s\t%d\t%s\t%s%n", f.getEntryPoint(), f.getBody().getNumAddresses(), f.getName(),
                    f.getCallingConventionName());
            DecompileResults res = ifc.decompileFunction(f, 120, monitor);
            c.printf("%n// ===== FUNC %s %s size=%d =====%n", f.getEntryPoint(), f.getName(),
                    f.getBody().getNumAddresses());
            if (res != null && res.decompileCompleted()) {
                c.print(res.getDecompiledFunction().getC());
            } else {
                c.printf("// decompile failed: %s%n", res == null ? "null" : res.getErrorMessage());
            }
            n++;
        }
        list.close();
        c.close();
        println("exported " + n + " functions to " + outDir);
    }
}
