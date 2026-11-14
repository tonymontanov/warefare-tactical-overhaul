// W6: headless helper for reading the game's DLLs in Ghidra.
//
// Script arguments: <output file> <item> [<item> ...]
//   <hex address>      decompile the function containing this address
//   xref:<hex address> list code references to this address (with the containing function)
//   str:<text>         find defined strings containing <text>, with their references
//   vt:<hex address>:<n>  dump n pointers of a virtual method table
//   insn:<regex>       instructions whose text matches the regex (use "." for spaces), with the function
//
// Run:  analyzeHeadless <projectDir> wto -process game.dll -noanalysis -scriptPath <this dir> -postScript Decomp.java out.txt 100352B0
//@category WTO

import java.io.PrintWriter;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class Decomp extends GhidraScript {

    private PrintWriter out;
    private DecompInterface ifc;

    private String where(Address a) {
        Function f = getFunctionContaining(a);
        return a + (f == null ? " (no function)" : " in " + f.getName() + " @ " + f.getEntryPoint());
    }

    private void xrefs(Address a, String indent) {
        for (Reference r : getReferencesTo(a)) {
            out.println(indent + r.getReferenceType() + " from " + where(r.getFromAddress()));
        }
    }

    private void decompile(Address a) {
        Function f = getFunctionContaining(a);
        if (f == null) {
            f = createFunction(a, null);
        }
        if (f == null) {
            out.println("// no function at " + a);
            return;
        }
        out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint() + "  size " + f.getBody().getNumAddresses());
        DecompileResults res = ifc.decompileFunction(f, 120, monitor);
        if (res.decompileCompleted()) {
            out.println(res.getDecompiledFunction().getC());
        } else {
            out.println("// decompile failed: " + res.getErrorMessage());
        }
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        out = new PrintWriter(args[0], "UTF-8");
        ifc = new DecompInterface();
        ifc.openProgram(currentProgram);
        try {
            for (int i = 1; i < args.length; i++) {
                String item = args[i];
                if (item.startsWith("xref:")) {
                    Address a = toAddr(item.substring(5));
                    out.println("// ----- references to " + a);
                    xrefs(a, "//   ");
                } else if (item.startsWith("str:")) {
                    String text = item.substring(4);
                    out.println("// ----- strings containing \"" + text + "\"");
                    DataIterator it = currentProgram.getListing().getDefinedData(true);
                    while (it.hasNext()) {
                        Data d = it.next();
                        if (!StringDataInstance.isString(d)) {
                            continue;
                        }
                        String s = StringDataInstance.getStringDataInstance(d).getStringValue();
                        if (s != null && s.contains(text)) {
                            out.println("//  " + d.getAddress() + "  \"" + s + "\"");
                            xrefs(d.getAddress(), "//      ");
                        }
                    }
                } else if (item.startsWith("vt:")) {
                    String[] p = item.split(":");
                    Address a = toAddr(p[1]);
                    int n = Integer.parseInt(p[2]);
                    out.println("// ----- vtable at " + a);
                    for (int k = 0; k < n; k++) {
                        Address slot = a.add(4L * k);
                        long v = getInt(slot) & 0xFFFFFFFFL;
                        Function f = getFunctionAt(toAddr(v));
                        out.println(String.format("//  [%2d] +0x%02X  %08X  %s", k, 4 * k, v, f == null ? "" : f.getName()));
                    }
                } else if (item.startsWith("insn:")) {
                    // insn:<regex>  instructions whose text matches the regex, e.g. "insn:PUSH 0x2b$"
                    // or "insn:CMP dword ptr \[E.X \+ 0xe8\],0x0$", with the containing function
                    java.util.regex.Pattern re = java.util.regex.Pattern.compile(item.substring(5));
                    out.println("// ----- instructions matching " + re);
                    ghidra.program.model.listing.InstructionIterator it =
                        currentProgram.getListing().getInstructions(true);
                    int n = 0;
                    while (it.hasNext() && n < 400) {
                        ghidra.program.model.listing.Instruction ins = it.next();
                        if (re.matcher(ins.toString()).find()) {
                            out.println("//   " + ins.getAddress() + "  " + ins + "  in " + where(ins.getAddress()));
                            n++;
                        }
                    }
                } else {
                    decompile(toAddr(item));
                }
                out.println();
            }
        } finally {
            ifc.dispose();
            out.close();
        }
    }
}
