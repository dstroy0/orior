// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

// Ghidra's headless analyzer runs this over a program that it imported with no analysis of its own.
// The script runs the analysis here with only the analyzers that the read needs: those that find
// functions and disassemble their flow. The rest stay off, because the analyzers that read DWARF,
// model the stack, find constant references and recover parameters take minutes. They give nothing
// to a read of instructions.
//
// For each function that the file of the first argument names, one a line, the script writes
// "== name" to the file of the second argument. Then it writes one line for each unit of the
// function. The script picks the function whose entry carries the name, as its name or as a label
// at it. That way it finds a local that link-time optimization renamed by either name.
//
// The units of a function are each address from its entry up to the next entry, as the
// disassembler reads a symbol. The gaps that its flow left in the body, and the bytes after it, are
// among them. An instruction that Ghidra disassembled is "address length MNEMONIC". Its flow never
// reached a run of bytes that Ghidra left undefined or took as data. Such a run is raw, at max
// BYTES_A_RUN bytes a line: "address length ? hexbytes". The reader reads those bytes itself.
//
// A function that Ghidra did not find shows as "== name" alone.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import java.io.FileWriter;
import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.List;

public class FunctionsDisassembled extends GhidraScript {
    private static final int BYTES_A_RUN = 16;

    private static final String[] ANALYZERS_OFF = {
        "DWARF", "Stack", "x86 Constant Reference Analyzer", "Decompiler Parameter ID", "Call Convention ID",
        "Embedded Media", "Demangler GNU", "Variadic Function Signature Override", "Apply Data Archives",
        "Scalar Operand References", "Create Address Tables", "Data Reference", "ASCII Strings",
    };

    private Function named(String name) {
        FunctionManager functions = currentProgram.getFunctionManager();
        SymbolIterator symbols = currentProgram.getSymbolTable().getSymbols(name);
        while (symbols.hasNext()) {
            Symbol symbol = symbols.next();
            Function function = functions.getFunctionAt(symbol.getAddress());
            if (function != null) {
                return function;
            }
        }
        return null;
    }

    private void unitsWritten(PrintWriter out, Address from, Address to) throws Exception {
        Listing listing = currentProgram.getListing();
        Address at = from;
        while (at != null && at.compareTo(to) <= 0) {
            Instruction instruction = listing.getInstructionAt(at);
            if (instruction != null) {
                out.println(at.getOffset() + " " + instruction.getLength() + " " + instruction.getMnemonicString());
                at = at.add(instruction.getLength());
                continue;
            }
            StringBuilder raw = new StringBuilder();
            int length = 0;
            Address run = at;
            while (at != null && at.compareTo(to) <= 0 && listing.getInstructionAt(at) == null && length < BYTES_A_RUN) {
                raw.append(String.format("%02x", currentProgram.getMemory().getByte(at) & 0xff));
                length += 1;
                at = at.next();
            }
            out.println(run.getOffset() + " " + length + " ? " + raw);
        }
    }

    @Override
    public void run() throws Exception {
        for (String analyzer : ANALYZERS_OFF) {
            setAnalysisOption(currentProgram, analyzer, "false");
        }
        analyzeAll(currentProgram);
        String[] arguments = getScriptArgs();
        List<String> wanted = Files.readAllLines(Paths.get(arguments[0]));
        FunctionManager functions = currentProgram.getFunctionManager();
        try (PrintWriter out = new PrintWriter(new FileWriter(arguments[1]))) {
            for (String name : wanted) {
                functionWritten(out, functions, name);
            }
        }
    }

    // The line "== name" and the units of the function, or nothing where the line of the file is empty.
    private void functionWritten(PrintWriter out, FunctionManager functions, String name) throws Exception {
        if (name.isEmpty()) {
            return;
        }
        out.println("== " + name);
        Function function = named(name);
        if (function == null) {
            return;
        }
        Address entry = function.getEntryPoint();
        unitsWritten(out, entry, lastAddress(functions, function));
    }

    // The address before the entry of the next function, or the last address of the body where no function follows.
    private Address lastAddress(FunctionManager functions, Function function) {
        Address entry = function.getEntryPoint();
        FunctionIterator following = functions.getFunctions(entry.next(), true);
        while (following.hasNext()) {
            Address next = following.next().getEntryPoint();
            if (next.compareTo(entry) > 0) {
                return next.previous();
            }
        }
        return function.getBody().getMaxAddress();
    }
}
