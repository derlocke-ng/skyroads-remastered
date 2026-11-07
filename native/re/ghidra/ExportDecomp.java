// Export every function of the current program as decompiled C, plus a call
// graph and the strings each function references. Run headless:
//
//   analyzeHeadless <projdir> <proj> -import SKYROADS.EXE \
//       -scriptPath native/re/ghidra -postScript ExportDecomp.java <outprefix>
//
// Produces <outprefix>.c, <outprefix>.calls, <outprefix>.strings
//@category SkyRoads

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

import java.io.FileWriter;
import java.io.PrintWriter;
import java.util.Set;

public class ExportDecomp extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        String prefix = args.length > 0 ? args[0] : "/tmp/decomp";

        DecompInterface ifc = new DecompInterface();
        ifc.setOptions(new DecompileOptions());
        ifc.toggleCCode(true);
        ifc.openProgram(currentProgram);

        try (PrintWriter c = new PrintWriter(new FileWriter(prefix + ".c"));
             PrintWriter calls = new PrintWriter(new FileWriter(prefix + ".calls"));
             PrintWriter strs = new PrintWriter(new FileWriter(prefix + ".strings"))) {

            // Strings with the functions that reference them.
            DataIterator di = currentProgram.getListing().getDefinedData(true);
            while (di.hasNext() && !monitor.isCancelled()) {
                Data d = di.next();
                if (!(d.getDataType().getName().toLowerCase().contains("string"))) continue;
                String val = StringDataInstance.getStringDataInstance(d).getStringValue();
                if (val == null) continue;
                StringBuilder refs = new StringBuilder();
                ReferenceIterator ri = currentProgram.getReferenceManager().getReferencesTo(d.getAddress());
                while (ri.hasNext()) {
                    Reference r = ri.next();
                    Function f = getFunctionContaining(r.getFromAddress());
                    refs.append(f != null ? f.getName() : r.getFromAddress().toString()).append(' ');
                }
                strs.println(d.getAddress() + "\t" + escape(val) + "\t" + refs.toString().trim());
            }

            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            int n = 0, failed = 0;
            while (it.hasNext() && !monitor.isCancelled()) {
                Function f = it.next();
                if (f.isExternal()) continue;
                Address ep = f.getEntryPoint();

                Set<Function> callees = f.getCalledFunctions(monitor);
                Set<Function> callers = f.getCallingFunctions(monitor);
                for (Function callee : callees) calls.println(f.getName() + " -> " + callee.getName());

                c.println("// ===================================================================");
                c.println("// " + f.getName() + " @ " + ep + "  size=" + f.getBody().getNumAddresses()
                        + "  callers=" + callers.size() + "  callees=" + callees.size());
                StringBuilder cb = new StringBuilder("// called by:");
                for (Function cf : callers) cb.append(' ').append(cf.getName());
                c.println(cb);

                if (f.isThunk()) {
                    c.println("// thunk -> " + f.getThunkedFunction(true).getName());
                    c.println();
                    continue;
                }
                DecompileResults r = ifc.decompileFunction(f, 120, monitor);
                if (r != null && r.decompileCompleted()) {
                    c.println(r.getDecompiledFunction().getC());
                } else {
                    failed++;
                    c.println("// DECOMPILE FAILED: " + (r == null ? "null" : r.getErrorMessage()));
                }
                c.println();
                n++;
            }
            println("exported " + n + " functions (" + failed + " failed) to " + prefix + ".c");
        } finally {
            ifc.dispose();
        }
    }

    private static String escape(String s) {
        return s.replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r").replace("\t", "\\t");
    }
}
