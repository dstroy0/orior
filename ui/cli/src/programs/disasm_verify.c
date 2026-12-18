// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// disasm_verify.c:
// `imp run disasm-verify <module.c> [--function <name>]... [--toolchain llvm|gcc|apple] [--target <triple>]`. It runs
// the loop of disasm_verify.h over one module through the named toolchain, LLVM's where none is. Its steps are those of
// disasm_verify_steps.c.
//
// The call finds each program as the toolchains window finds it. Ghidra's analyzer comes through the toolchain ghidra,
// and the compiler through its own toolchain. The lifter, the lister and the disassembler come from beside the
// compiler, by each name that the system gives them, the newest version first.
//
// The loop's files go under build/harness/disasm_verify/<module> of the tree: the IR, the symbols, the two
// disassemblies and Ghidra's project. The call deletes the project once it reads it.
#include "disasm_verify.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/runner/runner.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../../../../includes/executables/executables.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// the max names that the call looks for a program under
#define CLI_DISASM_NAMES 8u

// A toolchain that the loop reads a program through: its id as the command names it, and the toolchain and program of
// its compiler. Also whether the compiler is GNU's, whose lifter lists the functions in place of the IR. Then the names
// that the lifter of a module's object to its IR, and the lister of a program's symbols, go by. Also the disassembler's
// names, the newest version first where the system has versions, and the compiler that build.sh gets.
//
// Last, the words that tell Ghidra's analyzer how to load the program, so that its addresses are the disassembler's. A
// position-independent ELF loads at 0, where Ghidra would put it at its own base. A Mach-O loads at the base it names,
// with no words
typedef struct
{
    const char *id;
    const char *toolchain;
    const char *compiler;
    int gnu;
    const char *const lifter[CLI_DISASM_NAMES];
    const char *const lister[CLI_DISASM_NAMES];
    const char *const disassembler[CLI_DISASM_NAMES];
    const char *const loader[CLI_DISASM_NAMES];
} CliDisasmToolchain;

static const CliDisasmToolchain s_toolchains[] = {
    {"llvm",
     "llvm",
     "clang",
     0,
     {"llvm-dis", "llvm-dis-21", "llvm-dis-20", "llvm-dis-19", "llvm-dis-18", "llvm-dis-17", NULL},
     {"llvm-nm", "llvm-nm-21", "llvm-nm-20", "llvm-nm-19", "llvm-nm-18", "llvm-nm-17", NULL},
     {"llvm-objdump", "llvm-objdump-21", "llvm-objdump-20", "llvm-objdump-19", "llvm-objdump-18", "llvm-objdump-17",
      NULL},
     {"-loader", "ElfLoader", "-loader-imagebase", "0", NULL}},
    {"gcc",
     "gcc",
     "gcc",
     1,
     {"lto-dump", "lto-dump-15", "lto-dump-14", "lto-dump-13", NULL},
     {"nm", NULL},
     {"objdump", NULL},
     {"-loader", "ElfLoader", "-loader-imagebase", "0", NULL}},
    {"apple",
     "llvm",
     "clang",
     0,
     {"llvm-dis", NULL},
     {"llvm-nm", "nm", NULL},
     {"llvm-objdump", "objdump", NULL},
     {NULL}},
};

// The command holds the names of the module's functions and their symbols in one cell of the call. Its size fits the
// functions that the lift counted, with the symbols after the names
typedef struct
{
    const char *module;
    const char *top;
    char (*names)[CLI_NAME_MAX_LEN];
    const char (*symbols)[CLI_NAME_MAX_LEN];
    const char *program;
    const char *disassembler;
    const char *analyzer;
    const char *folder;
    const char *llvm_path;
    const char *ghidra_path;
    const CliDisasmToolchain *toolchain;
    char *name;
    const char *relative;
    VerbaLinea *line;
    const char *name_read;
    const CliDisasmReadState *llvm;
    const CliDisasmReadState *ghidra;
    int same;
    unsigned int at;
    unsigned int ghidra_at;
    const char *id;
    VerbaLinea *err_msg;
    const char *const *words;
    unsigned int count;
    const char **toolchain_out;
    const char **target_out;
    const char **required;
    unsigned int requested;
    unsigned int *requested_out;
    unsigned int functions;
    const char *objdump_text;
    unsigned long long objdump_size;
    const char *ghidra_text;
    unsigned long long ghidra_size;
    CliDisasmReadState *one;
    CliDisasmReadState *other;
} DisasmVerifyCtx;
// the module's path within the tree: `module` past the tree's top and its separator where it begins with them. Else it
// is `module` as given, which the call takes as within the tree already
EMBED_INLINE const char *verify_relative(const DisasmVerifyCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->top, .cap = CLI_PATH_MAX_LEN});
    const int within =
        cellul.starts(&(CatenaFinitaCfg){.src = args->module, .other = args->top, .cap = CLI_PATH_MAX_LEN}) &&
        ((args->module[length] == '/') || (args->module[length] == '\\'));
    return within ? args->module + length + 1ULL : args->module;
}

// the command line's name as bin_names.tsv at the tree's top gives it, its row "cli", into `name`: 1, or 0 where the
// sheet has no such row
EMBED_INLINE int verify_cli_by_name(const DisasmVerifyCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, args->top);
    mmgr_line_put(&line, "/bin_names.tsv");
    if (!mmgr_line_finish(&line))
    {
        return 0;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                 .size_pointer = &size, .owner = g_cli_programs_owner);
    if (text == NULL)
    {
        return 0;
    }
    int found = 0;
    for (unsigned long long at = 0ULL; !found && (at < size);)
    {
        unsigned long long end = at;
        end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = (const char *)text,
                         .at = end, .size = size, .set = "\n");
        const int row =
            ((end - at) > 4ULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = (const char *)text + at, .other = "cli\t", .cap = end - at});
        if (row)
        {
            // the row's second column alone: up to the next tab, or the line's end without its carriage return
            const unsigned long long value = at + 4ULL;
            unsigned long long value_end = value;
            value_end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = (const char *)text,
                                   .at = value_end, .size = end, .set = "\t\r");
            const unsigned long long length = value_end - value;
            found = length < CLI_NAME_MAX_LEN;
            if (found)
            {
                memor.cpy(&(MemoriaCfg){.dst = args->name, .src = text + value, .bytes = length});
                args->name[length] = '\0';
            }
        }
        at = end + 1ULL;
    }
    g_platform_guard->buf_release((void *)(embed_word)text, g_cli_programs_owner);
    return found;
}

int cli_disasm_path(const CliDisasmVerifyCfg *args)
{
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    for (unsigned int each = 0u; args->parts[each] != NULL; each += 1u)
    {
        mmgr_line_put(&line, args->parts[each]);
    }
    return mmgr_line_finish(&line) != 0;
}

// the module's object's name as build.sh names it, the path within the tree with each separator as two underscores
EMBED_INLINE void verify_object_by_name(const DisasmVerifyCtx *args)
{
    EMBED_CALL(cli_text_set_table.append_replace, CliTextSetCfg, .out = args->line, .text = args->relative,
               .set = "/\\", .with = "__");
}

// one function's row written to the output: its name, how many instructions each reader gave, and the verdict. The
// verdict is same, or where the readings differ, with each reader's index, address and mnemonic there
EMBED_INLINE void verify_row(const DisasmVerifyCtx *args)
{
    char out_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {out_text, sizeof(out_text), 0ULL};
    mmgr_line_put(&line, args->name_read);
    mmgr_line_ch(&line, '\t');
    mmgr_line_decimal(&line, args->llvm->count, 1u);
    mmgr_line_ch(&line, '\t');
    mmgr_line_decimal(&line, args->ghidra->count, 1u);
    mmgr_line_ch(&line, '\t');
    if (args->same)
    {
        mmgr_line_put(&line, "same");
    }
    else if (args->ghidra->count == 0u)
    {
        mmgr_line_put(&line, cli_message("disasm-verify.ghidra-found-no-function"));
    }
    else
    {
        cli_message_put(&(CliMessageCfg){.id = "disasm-verify.differ",
                                         .out = &line,
                                         .number_names = (const char *const[]){"at"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(args->at)},
                                         .number_count = 1u});
        if (args->at < args->llvm->count)
        {
            mmgr_line_put(&line, ": 0x");
            mmgr_line_hex(&line, args->llvm->instruction[args->at].address, 1u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, args->llvm->instruction[args->at].mnemonic);
        }
        if (args->ghidra_at < args->ghidra->count)
        {
            mmgr_line_put(&line, " against ");
            mmgr_line_decimal(&line, args->ghidra_at, 1u);
            mmgr_line_put(&line, ": 0x");
            mmgr_line_hex(&line, args->ghidra->instruction[args->ghidra_at].address, 1u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, args->ghidra->instruction[args->ghidra_at].mnemonic);
        }
    }
    // A row holds a name of at most CLI_NAME_MAX_LEN bytes, three counts and two instructions, far below the line's
    // room. The coverage report drops the test of the room, which never fails
    EMBED_CALL(cli_command_line_text_size_internal.out_line, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
               CliCommandLineTextSizeCtx, .text = out_text, .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// the toolchain `id` names, LLVM's where it names none: its row, or NULL with which given
EMBED_INLINE const CliDisasmToolchain *verify_toolchain(const DisasmVerifyCtx *args)
{
    for (unsigned int each = 0u; each < (sizeof(s_toolchains) / sizeof(s_toolchains[0])); each += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->id, .other = s_toolchains[each].id, .cap = CLI_NAME_MAX_LEN}))
        {
            return &s_toolchains[each];
        }
    }
    cli_message_put(&(CliMessageCfg){.id = "disasm-verify.disasm-verify-reads-through",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"id"},
                                     .values = (const char *const[]){args->id},
                                     .count = 1u});
    return NULL;
}

// the command's `count` words read. The toolchain and the target that their flags name go into `toolchain_out` and
// `target_out`. Each function that a --function names goes into `required`, up to CLI_DISASM_FUNCTIONS of them, with
// their count into `requested_out`. The call returns the module, the last word that no flag takes, or NULL where every
// word is a flag's
EMBED_INLINE const char *verify_words_read(const DisasmVerifyCtx *args)
{
    const char *module = NULL;
    for (unsigned int each = 0u; each < args->count; each += 1u)
    {
        const int function =
            cellul.eq(&(CatenaFinitaCfg){.src = args->words[each], .other = "--function", .cap = CLI_NAME_MAX_LEN});
        const int toolchain =
            cellul.eq(&(CatenaFinitaCfg){.src = args->words[each], .other = "--toolchain", .cap = CLI_NAME_MAX_LEN});
        const int triple =
            cellul.eq(&(CatenaFinitaCfg){.src = args->words[each], .other = "--target", .cap = CLI_NAME_MAX_LEN});
        if ((function || toolchain || triple) && ((each + 1u) < args->count))
        {
            each += 1u;
            if (function && (*args->requested_out < CLI_DISASM_FUNCTIONS))
            {
                args->required[*args->requested_out] = args->words[each];
                *args->requested_out += 1u;
            }
            *args->toolchain_out = toolchain ? args->words[each] : *args->toolchain_out;
            *args->target_out = triple ? args->words[each] : *args->target_out;
        }
        else
        {
            module = args->words[each];
        }
    }
    return module;
}

// the module's `functions` names in `names`, narrowed, in their order, to those of the `requested` names in `required`.
// Every one stays where none is. The call returns how many stay
EMBED_INLINE unsigned int verify_requested_only(const DisasmVerifyCtx *args)
{
    unsigned int named_count = 0u;
    for (unsigned int each = 0u; each < args->functions; each += 1u)
    {
        int all_requested = args->requested == 0u;
        unsigned int one = 0u;
        while (!all_requested && (one < args->requested))
        {
            all_requested = cellul.eq(
                &(CatenaFinitaCfg){.src = args->names[each], .other = args->required[one], .cap = CLI_NAME_MAX_LEN});
            one += 1u;
        }
        if (all_requested)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = args->names[named_count], .src = args->names[each], .bytes = CLI_NAME_MAX_LEN});
            named_count += 1u;
        }
    }
    return named_count;
}

// each of the `functions` with a symbol in `symbols`, read from the disassembler's text and from Ghidra's into `one`
// and `other`. The call compares the two readings, and writes the function's row. 1 where any function's readings
// differ, else 0
EMBED_INLINE int verify_readings_compared(const DisasmVerifyCtx *args)
{
    int code = 0;
    for (unsigned int each = 0u; each < args->functions; each += 1u)
    {
        if (args->symbols[each][0] != '\0')
        {
            (void)EMBED_CALL(cli_disasm_verify_size.disasm_objdump_read, CliDisasmVerifySizeCfg,
                             .text = args->objdump_text, .size = args->objdump_size, .symbol = args->symbols[each],
                             .read_state = args->one);
            (void)EMBED_CALL(cli_disasm_verify_size.disasm_ghidra_read, CliDisasmVerifySizeCfg,
                             .text = args->ghidra_text, .size = args->ghidra_size, .symbol = args->symbols[each],
                             .read_state = args->other);
            unsigned int at = 0u;
            unsigned int other_at = 0u;
            const int same = EMBED_CALL(cli_disasm_verify_one.disasm_same, CliDisasmVerifyOneCfg, .one = args->one,
                                        .other = args->other, .at = &at, .other_at = &other_at);
            EMBED_CALL(verify_row, DisasmVerifyCtx, .name_read = args->symbols[each], .llvm = args->one,
                       .ghidra = args->other, .same = same, .at = at, .ghidra_at = other_at);
            code = same ? code : 1;
        }
    }
    return code;
}

// the readings of the `functions` whose `symbols` the program holds. The call reads the disassembler's text and
// Ghidra's for each function, compares them, and writes the rows. 0 where every function reads the same, 1 where any
// differs, or CLI_NO_CODE with why where the call could not make a reading
EMBED_INLINE int verify_readings_run(const DisasmVerifyCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    CliRunResult *const disassembled =
        EMBED_CALL(cli_disasm_verify_count_err_msg.disasm_disassemble, CliDisasmVerifyCountErrMsgCfg,
                   .disassembler = args->disassembler, .program = args->program, .symbols = args->symbols,
                   .count = args->functions, .into = args->llvm_path, .err_msg = err_msg);
    unsigned long long ghidra_size = 0ULL;
    const unsigned char *const ghidra =
        (disassembled != NULL)
            ? EMBED_CALL(cli_disasm_verify_count.disasm_ghidra, CliDisasmVerifyCountCfg, .analyzer = args->analyzer,
                         .loader = args->toolchain->loader, .top = args->top, .folder = args->folder,
                         .program = args->program, .symbols = args->symbols, .count = args->functions,
                         .into = args->ghidra_path, .size_pointer = &ghidra_size, .err_msg = err_msg)
            : NULL;
    CliDisasmReadState one = {g_platform_guard->temporary_buf_alloc(
                                  CLI_DISASM_INSTRUCTIONS * sizeof(CliDisasmInstruction), g_cli_programs_owner),
                              0u, 0};
    CliDisasmReadState other = {g_platform_guard->temporary_buf_alloc(
                                    CLI_DISASM_INSTRUCTIONS * sizeof(CliDisasmInstruction), g_cli_programs_owner),
                                0u, 0};
    int code = CLI_NO_CODE;
    if ((ghidra == NULL) || (one.instruction == NULL) || (other.instruction == NULL))
    {
        (void)mmgr_line_finish(err_msg);
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = (ghidra == NULL) ? err_msg->out : cli_message("disasm-verify.no-memory"));
    }
    else
    {
        code = EMBED_CALL(verify_readings_compared, DisasmVerifyCtx, .functions = args->functions,
                          .symbols = args->symbols, .objdump_text = disassembled->out,
                          .objdump_size = disassembled->out_size, .ghidra_text = (const char *)ghidra,
                          .ghidra_size = ghidra_size, .one = &one, .other = &other);
    }
    g_platform_guard->buf_release(one.instruction, g_cli_programs_owner);
    g_platform_guard->buf_release(other.instruction, g_cli_programs_owner);
    g_platform_guard->buf_release((void *)(embed_word)ghidra, g_cli_programs_owner);
    if (disassembled != NULL)
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = disassembled);
    }
    return code;
}

int cli_disasm_verify_words(const CliDisasmVerifyWordsCfg *args)
{
    char err_buf[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {err_buf, sizeof(err_buf), 0ULL};
    const char *toolchain_id = "llvm";
    const char *target = "x86_64-unknown-linux-gnu";
    const char *required[CLI_DISASM_FUNCTIONS];
    unsigned int requested_count = 0u;
    const char *const module = EMBED_CALL(verify_words_read, DisasmVerifyCtx, .words = args->words,
                                          .count = args->count, .toolchain_out = &toolchain_id, .target_out = &target,
                                          .required = required, .requested_out = &requested_count);
    if (module == NULL)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx, .text = cli_message("disasm-verify.usage"));
        return CLI_NO_CODE;
    }
    const CliDisasmToolchain *const toolchain =
        EMBED_CALL(verify_toolchain, DisasmVerifyCtx, .id = toolchain_id, .err_msg = &err_msg);
    char top[CLI_PATH_MAX_LEN];
    char cli_name[CLI_NAME_MAX_LEN];
    if ((toolchain == NULL) || !EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = top) ||
        !EMBED_CALL(verify_cli_by_name, DisasmVerifyCtx, .top = top, .name = cli_name))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = (err_msg.at > 0ULL) ? err_buf : cli_message("disasm-verify.no-project"));
        return CLI_NO_CODE;
    }
    const char *const relative = EMBED_CALL(verify_relative, DisasmVerifyCtx, .module = module, .top = top);
    char compiler[CLI_PATH_MAX_LEN];
    char analyzer[CLI_PATH_MAX_LEN];
    char lifter[CLI_PATH_MAX_LEN];
    char lister[CLI_PATH_MAX_LEN];
    char disassembler[CLI_PATH_MAX_LEN];
    cli_disasm_steps_begin();
    if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = toolchain->toolchain,
                    .name = toolchain->compiler, .path = compiler, .err_msg = &err_msg) ||
        !EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "ghidra", .name = "analyzeHeadless",
                    .path = analyzer, .err_msg = &err_msg) ||
        !EMBED_CALL(cli_disasm_verify_path.disasm_adjacent, CliDisasmVerifyPathCfg, .compiler = compiler,
                    .names_characters = toolchain->lifter, .path = lifter, .err_msg = &err_msg) ||
        !EMBED_CALL(cli_disasm_verify_path.disasm_adjacent, CliDisasmVerifyPathCfg, .compiler = compiler,
                    .names_characters = toolchain->lister, .path = lister, .err_msg = &err_msg) ||
        !EMBED_CALL(cli_disasm_verify_path.disasm_adjacent, CliDisasmVerifyPathCfg, .compiler = compiler,
                    .names_characters = toolchain->disassembler, .path = disassembler, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx, .text = err_buf);
        return CLI_NO_CODE;
    }
    char folder[CLI_PATH_MAX_LEN];
    char object[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    char ir[CLI_PATH_MAX_LEN];
    char llvm_text[CLI_PATH_MAX_LEN];
    char ghidra_text[CLI_PATH_MAX_LEN];
    VerbaLinea object_line = {object, sizeof(object), 0ULL};
    mmgr_line_put(&object_line, top);
    mmgr_line_put(&object_line, "/build/cli/");
    mmgr_line_put(&object_line, target);
    mmgr_line_put(&object_line, "/objects/");
    EMBED_CALL(verify_object_by_name, DisasmVerifyCtx, .relative = relative, .line = &object_line);
    mmgr_line_put(&object_line, ".o");
    VerbaLinea folder_line = {folder, sizeof(folder), 0ULL};
    mmgr_line_put(&folder_line, top);
    mmgr_line_put(&folder_line, "/build/harness/disasm_verify/");
    EMBED_CALL(verify_object_by_name, DisasmVerifyCtx, .relative = relative, .line = &folder_line);
    if (!mmgr_line_finish(&object_line) || !mmgr_line_finish(&folder_line) ||
        !EMBED_CALL(cli_words_err_msg_internal.private_folder_init, CliWordsErrMsgCtx, .folder = folder) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = program,
                    .parts = (const char *const[]){top, "/build/cli/", target, "/", cli_name, NULL}) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = ir,
                    .parts = (const char *const[]){folder, "/module.ll", NULL}) ||
        // "/llvm.txt" is a byte shorter than "/module.ll" in the same folder, and the path before it fit. The coverage
        // report drops the arm of this one, which always fits
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = llvm_text,
                    .parts = (const char *const[]){folder, "/llvm.txt", NULL}) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = ghidra_text,
                    .parts = (const char *const[]){folder, "/ghidra.txt", NULL}))
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("disasm-verify.paths-loop-too-long"));
        return CLI_NO_CODE;
    }
    const int built = EMBED_CALL(cli_disasm_verify_compiler.disasm_build, CliDisasmVerifyCompilerCfg, .top = top,
                                 .target = target, .compiler = compiler, .err_msg = &err_msg);
    // the module lifted once, its functions counted from the IR file, then read into a cell sized to the count
    const int lifted =
        built && EMBED_CALL(cli_disasm_verify_ir.disasm_lifted, CliDisasmVerifyIrCfg, .gnu = toolchain->gnu,
                            .lifter = lifter, .object = object, .ir = ir, .err_msg = &err_msg);
    const unsigned int counted = lifted
                                     ? EMBED_CALL(cli_disasm_verify_ir.disasm_functions, CliDisasmVerifyIrCfg,
                                                  .gnu = toolchain->gnu, .ir = ir, .names = NULL, .err_msg = &err_msg)
                                     : 0u;
    if (counted == 0u)
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx, .text = err_buf);
        return CLI_NO_CODE;
    }
    // the functions' names and their symbols in one cell of the call, the symbols after the names
    char (*const names)[CLI_NAME_MAX_LEN] =
        g_platform_guard->temporary_buf_alloc(2ULL * counted * CLI_NAME_MAX_LEN, g_cli_programs_owner);
    if (names == NULL)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("disasm-verify.not-enough-memory-function"));
        return CLI_NO_CODE;
    }
    char (*const symbols)[CLI_NAME_MAX_LEN] = names + counted;
    unsigned int functions =
        EMBED_CALL(cli_disasm_verify_ir.disasm_functions, CliDisasmVerifyIrCfg, .gnu = toolchain->gnu, .ir = ir,
                   .names = names, .capacity = counted, .err_msg = &err_msg);
    functions = EMBED_CALL(verify_requested_only, DisasmVerifyCtx, .names = names, .functions = functions,
                           .required = required, .requested = requested_count);
    int code = CLI_NO_CODE;
    if ((EMBED_CALL(cli_disasm_verify_count_err_msg_lister.disasm_symbols, CliDisasmVerifyCountErrMsgListerCfg,
                    .lister = lister, .program = program, .names_callback = names, .symbols_callback = symbols,
                    .count = functions, .err_msg = &err_msg) == 0u) ||
        !EMBED_CALL(cli_disasm_verify_count_err_msg.disasm_execute, CliDisasmVerifyCountErrMsgCfg, .program = program,
                    .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = mmgr_line_ok(&err_msg) && (err_msg.at > 0ULL) ? err_buf
                                                                         : cli_message("disasm-verify.no-functions"));
    }
    else
    {
        code = EMBED_CALL(verify_readings_run, DisasmVerifyCtx, .functions = functions, .symbols = symbols,
                          .program = program, .disassembler = disassembler, .analyzer = analyzer, .top = top,
                          .folder = folder, .llvm_path = llvm_text, .ghidra_path = ghidra_text, .toolchain = toolchain,
                          .err_msg = &err_msg);
    }
    g_platform_guard->buf_release(names, g_cli_programs_owner);
    return code;
}
