// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// omega_computer.cu: direct runs, requests and main

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The omega computer: Omega inside Omega inside Omega.
//
// The machine is Tromp's binary lambda calculus, run on the empty input. It reads a closed term M, self-delimited in
// de Bruijn form. In that form 00 M is lambda M, 01 M N is M applied to N, and 1^k 0 is the variable bound k lambdas
// out. The machine applies M to the empty list, and it halts where M nil has a normal form. Omega_nil is the sum of
// 2^-|M| over the M that halt. The sim brackets it between two exact dyadics, as chaitin_omega brackets its Omega.
//
// Tromp's universal machine U is itself such a term, of 190 bits. The source is Tromp, the AIT repository,
// ait/uni.lam, with the improvements by 50_ft_lock and Sean Palmer. The bits are those that the size optimizer of
// Tromp's `blc blc` gives. The file uni.lam gives the text of uni and its size, 190 bits, and not its bits.
//
// A translation of that text that only inlines its lets, or puts them out as redexes, comes to 209 bits or more. The
// optimizer also reduces. Tromp's test below checks the bits here, and no published string does.
//
// Given the bits of a closed M and then the rest of its input, U reduces to M applied to the rest. A machine made of
// the machine is thus U that reads code(M). The nest d deep is U that reads d - 1 copies of its own code, then
// code(M).
//
//   depth 0: M nil,  depth d: U (code(U)^(d-1) code(M) nil)
//
// Every depth is beta-equal to M nil. By Church and Rosser each has the normal form of M nil or none: one Omega, run
// d machines deep.
//
// The nested runs go to a lazy machine. It calls by need, and it reads back under every lambda and into every
// argument of a variable. It reaches a normal form wherever one exists. The direct run goes to it and to the rewrite
// of chaitin_omega, and the two must agree.
//
// 1. U is 190 bits and closed, and Tromp's own test passes at every depth. U reads delimit (326 bits,
//    ait/delimit.lam) and then 1111000111001, and it gives the list 11010.
// 2. The direct run: every closed M through L bits, run on nil by the rewrite in normal order. Brent's watcher and
//    the growth proof of chaitin_omega decide the runs that never halt. The lazy machine gives the normal form of the
//    rewrite wherever both halt. No run of either halts where the other proves it never does.
// 3. At every depth, every M whose nested run halts has the normal form of the direct run, token for token. None
//    halts where a run at any depth proves it never does.
// 4. The bracket of each depth contains the one outside it. The outer machine finished every M that the inner machine
//    finishes. By Church and Rosser, a non-halt proven at any depth stays valid at every depth.
//
// The sim measures the bracket of each depth and the bits of Omega_nil that it proves. It also measures the steps of
// each depth against the one outside it.

#include "sim.h"

// the longest program read when the request names none, and the max it may name
#define OMEGA_COMPUTER_LENGTH_DEFAULT 20u

#define OMEGA_COMPUTER_LENGTH_MAX 40u

// the machines deep when the request names none, and the max it may name
#define OMEGA_COMPUTER_DEPTH_DEFAULT 3u

#define OMEGA_COMPUTER_DEPTH_MAX 8u

// the rewriting's budgets a run, chaitin_omega's defaults
#define OMEGA_COMPUTER_REWRITE_STEPS 2048u

#define OMEGA_COMPUTER_REWRITE_TOKENS 2048u

// the lazy machine's beta steps a run when the request names none
#define OMEGA_COMPUTER_STEPS_DEFAULT (1ULL << 25u)

// The lazy machine's beta steps a run for a program that the rewrite proves never halts. By Church and Rosser it halts
// at no depth, and the run only checks that it does not
#define OMEGA_COMPUTER_NEVER_STEPS (1ULL << 16u)

// The lazy machine's cells a run: thunks, environment cells and spine cells together. Each arena is one cell of the
// pool at this count, and a run that needs more outgrows the machine
#define OMEGA_COMPUTER_CELLS_MAX (1ULL << 25u)

// the cells that a run can take past its check of the cells left: the root, and the three cells of one readback
#define OMEGA_COMPUTER_CELLS_SPARE 4ULL

// the max tokens of a normal form that the lazy machine reads back
#define OMEGA_COMPUTER_TOKENS_MAX 65536u

// the room of a normal form that the lazy machine reads back: the max, and one spine past it
#define OMEGA_COMPUTER_NORMAL_MAX (2u * OMEGA_COMPUTER_TOKENS_MAX)

// the tokens of a term that the rewrite holds at once, at max. A step past it ends the run with the reason
#define OMEGA_COMPUTER_TERM_MAX (1u << 22u)

// the tokens of a program, its input or U that the sim builds, at max
#define OMEGA_COMPUTER_PROGRAM_MAX 16384u

// the bits that one run of the lazy machine reads, at max: U for each depth, the program's code and its input
#define OMEGA_COMPUTER_BITS_MAX 8192u

// the lazy machine's term nodes at max: the fixed nodes, the program, and three nodes for each bit of the input
#define OMEGA_COMPUTER_NODES_MAX (3u * OMEGA_COMPUTER_BITS_MAX + OMEGA_COMPUTER_PROGRAM_MAX)

// tokens of a term in the order of its code: a lambda, an application, or a variable's index from 1
#define OMEGA_COMPUTER_LAMBDA 0

#define OMEGA_COMPUTER_APPLY (-1)

// the lazy machine's term nodes
#define OMEGA_COMPUTER_NODE_VARIABLE 0

#define OMEGA_COMPUTER_NODE_LAMBDA 1

#define OMEGA_COMPUTER_NODE_APPLY 2

// a thunk's states: its term not yet evaluated, entered and under evaluation, or with its value stored
#define OMEGA_COMPUTER_UNEVALUATED 0

#define OMEGA_COMPUTER_ENTERED 1

#define OMEGA_COMPUTER_EVALUATED 2

typedef enum
{
    OMEGA_COMPUTER_HALTS = 0,
    OMEGA_COMPUTER_LOOPS = 1,
    OMEGA_COMPUTER_OPEN = 2,
    OMEGA_COMPUTER_GREW = 3,
    OMEGA_COMPUTER_DIVERGES = 4
} OmegaComputerFate;

// A term: `count` tokens at `token`, in a table of `room` tokens. A token past the room ends the run with the reason
typedef struct
{
    int *token;
    embed_word count;
    embed_word room;
} OmegaComputerTerm;

// A text of bits, '0' and '1': `count` bits at `bit`, in a table of `room` bytes. A bit past the room ends the run
// with the reason
typedef struct
{
    char *bit;
    embed_word count;
    embed_word room;
} OmegaComputerBits;

typedef struct
{
    int type;
    // the body, the function, or the variable's index from 1
    int left;
    // the argument
    int right;
} OmegaComputerNode;

typedef struct
{
    int term;
    // the environment's first cell, -1 where empty
    int environment;
    int state;
    // 1 where the value is a variable applied to a spine, 0 where it is a lambda
    int neutral;
    // the lambda's node, or the variable's level
    int value;
    // the lambda's environment, or the spine's last cell
    int value_cells;
} OmegaComputerThunk;

// a cell of an environment or a spine: a thunk and the next cell, -1 at the end
typedef struct
{
    int thunk;
    int next;
} OmegaComputerCell;

typedef struct
{
    int thunk;
    int depth;
} OmegaComputerWork;

// The lazy machine. Its nodes are a table at a fixed bound. Its arenas, its stack, its work and its arguments are
// each one cell of the persistent tier at the cap of the cells. The one machine runs every program of the sim
typedef struct
{
    OmegaComputerNode nodes[OMEGA_COMPUTER_NODES_MAX];
    embed_word node_count;
    embed_word fixed_nodes;
    int variable_node;
    int true_node;
    int false_node;
    int universal_node;
    OmegaComputerThunk *thunks;
    embed_word thunk_count;
    OmegaComputerCell *environments;
    embed_word environment_count;
    OmegaComputerCell *spines;
    embed_word spine_count;
    int *stack;
    embed_word stack_count;
    OmegaComputerWork *work;
    embed_word work_count;
    int *arguments;
    embed_word argument_count;
    unsigned long long steps;
    unsigned long long step_budget;
} OmegaComputerMachine;

typedef struct
{
    unsigned long long count[OMEGA_COMPUTER_LENGTH_MAX + 1u][OMEGA_COMPUTER_LENGTH_MAX + 2u];
} OmegaComputerCounts;

PLATFORM_NORETURN static void omega_computer_refused(const char *why);

static void *omega_computer_taken(unsigned long long count, unsigned long long size);

static void omega_computer_given(void *cell);

static void omega_computer_put(OmegaComputerTerm *term, int token);

static int omega_computer_same(const OmegaComputerTerm *left, const OmegaComputerTerm *right);

static void omega_computer_appended(OmegaComputerTerm *term, const int *from, embed_word count);

static void omega_computer_bits_put(OmegaComputerBits *bits, const char *text, embed_word count);

static unsigned long long omega_computer_count(const OmegaComputerCounts *counts, unsigned int length,
                                               unsigned int depth);

static void omega_computer_count_all(OmegaComputerCounts *counts, unsigned int max);

static void omega_computer_unrank(const OmegaComputerCounts *counts, unsigned int length, unsigned int depth,
                                  unsigned long long index, OmegaComputerTerm *term);

static int omega_computer_parse(const char *code, embed_word length, embed_word *at, int depth,
                                OmegaComputerTerm *term);

static void omega_computer_code(const OmegaComputerTerm *term, OmegaComputerBits *code);

static void omega_computer_list_tokens(const char *bits, embed_word count, OmegaComputerTerm *term);

static int omega_computer_step(const OmegaComputerTerm *term, OmegaComputerTerm *next);

static unsigned int omega_computer_spine(const OmegaComputerTerm *term, embed_word *ends);

#define OMEGA_COMPUTER_NOT_HEAD 0xFFFFFFFFu

static unsigned int omega_computer_head_redex(const OmegaComputerTerm *term);

static int omega_computer_grows_forever(const OmegaComputerTerm *stored, const embed_word *stored_ends,
                                        unsigned int stored_range, const OmegaComputerTerm *term, unsigned int least,
                                        embed_word *ends);

static void omega_computer_rewrite_open(void);

static void omega_computer_rewrite_close(void);

static OmegaComputerFate omega_computer_rewrite(const OmegaComputerTerm *start, unsigned int steps, unsigned int tokens,
                                                unsigned long long *taken, OmegaComputerTerm *result);

static void omega_computer_machine_open(OmegaComputerMachine *machine, const OmegaComputerTerm *universal);

static void omega_computer_machine_close(OmegaComputerMachine *machine);

static OmegaComputerFate omega_computer_run(OmegaComputerMachine *machine, const OmegaComputerTerm *program,
                                            const char *input, embed_word input_count, unsigned int depth,
                                            const char *universal_code, embed_word universal_count,
                                            OmegaComputerTerm *normal);

// normal order under a step and a size budget, watched by Brent's cycle finder and the growth proof
static embed_word s_omega_computer_peak = 0u;

// Tromp's universal machine, 190 bits: (\1 (\(\\(\\1 (\\2 (1 4) (5 1 (1 1 1)))) (\3 (\2 (3 (\\3 (\\2 3 (1 4))))
// (4 (\4 (\3 1 (2 1))))))) (1 1)) (\1 (2 2))) (\1 1)
static const char s_omega_computer_universal[] =
    "0100010110000100000100000110000001011100110111100101111110100101101010000111100001011100111100000011110000001011"
    "101110011011110011111000011111000010111101001110100110100001100111011000011010";

// Tromp's delimit, 326 bits: reads a Levenshtein code and returns the number it codes as bits
static const char s_omega_computer_delimit[] =
    "0101000110100000000110000101100111100000100101111101111000010101100000000110000111110000001011111101100101111110"
    "1100101111010011101011110001000000101110010101000110100000000001011000010101111110111110000001010111101111101111"
    "110000101100000010111111101011011100000011111100001011011110111001111010000001011000001101100010000010";

// Tromp's test for uni.lam: this after delimit, and the list it must give
static const char s_omega_computer_delimit_input[] = "1111000111001";

static const char s_omega_computer_delimit_output[] = "11010";

// The pool: the arenas, the stack, the work and the arguments of the lazy machine at the cap of its cells, 1792 MiB.
// Also the rewriting's tables at OMEGA_COMPUTER_TERM_MAX, 112 MiB, and room for the sim's own cells
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 31u;
}

// the bits of a text that ends in a terminator, without the terminator
#define OMEGA_COMPUTER_TEXT_BITS(text_) (EMBED_SIZEOF(text_) - 1u)

// The direct run by the rewrite: the program applied to its input's list. `normal` names the last term, in the
// rewrite's tables until the next rewrite
static OmegaComputerFate omega_computer_direct(const OmegaComputerTerm *program, const char *input,
                                               embed_word input_count, unsigned int steps, unsigned int tokens,
                                               OmegaComputerTerm *normal, unsigned long long *taken)
{
    static int s_start_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
    OmegaComputerTerm start = {s_start_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
    omega_computer_put(&start, OMEGA_COMPUTER_APPLY);
    omega_computer_appended(&start, program->token, program->count);
    omega_computer_list_tokens(input, input_count, &start);
    return omega_computer_rewrite(&start, steps, tokens, taken, normal);
}

static void omega_computer_binary(VerbaLinea *line, unsigned long long numerator, unsigned int bits)
{
    mmgr_line_put(line, "0.");
    for (unsigned int bit = bits; bit > 0u; bit -= 1u)
    {
        mmgr_line_ch(line, (((numerator >> (bit - 1u)) & 1ULL) != 0ULL) ? '1' : '0');
    }
}

// the leading bits a value strictly between low and high over 2^bits is proven to have
static unsigned int omega_computer_proven(unsigned long long low, unsigned long long high, unsigned int bits)
{
    unsigned int proven = 0u;
    for (unsigned int place = 1u; place <= bits; place += 1u)
    {
        const unsigned int shift = bits - place;
        const unsigned long long floor_low = low >> shift;
        // the value is below high. Its first `place` bits are at max ceil(high / 2^shift) - 1
        const unsigned long long top = ((high + ((1ULL << shift) - 1ULL)) >> shift) - 1ULL;
        if (floor_low != top)
        {
            break;
        }
        proven = place;
    }
    return proven;
}

static int omega_computer_request(const char *text, unsigned long long least, unsigned long long max,
                                  unsigned long long *value)
{
    unsigned long long read = 0ULL;
    if ((text == EMBED_NULL) || (text[0] == '\0'))
    {
        return 0;
    }
    const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "0123456789");
    if (text[digits] != '\0')
    {
        return 0;
    }
    // each digit is a step of the value: the value times 10, and the digit added
    for (embed_word at = 0u; at < digits; at += 1u)
    {
        if (read > max)
        {
            return 0;
        }
        // one decimal digit, 0 to 9
        read = (read * 10ULL) + (unsigned long long)(text[at] - '0');
    }
    if ((read < least) || (read > max))
    {
        return 0;
    }
    *value = read;
    return 1;
}

// the tables of the sim's terms, each at a fixed bound
static int s_universal_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
static int s_delimit_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
static int s_expected_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
static int s_identity_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
static int s_nested_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
static int s_program_tokens[OMEGA_COMPUTER_PROGRAM_MAX];
static int s_normal_tokens[OMEGA_COMPUTER_DEPTH_MAX + 1u][OMEGA_COMPUTER_NORMAL_MAX];
static char s_code_bits[OMEGA_COMPUTER_BITS_MAX];
static OmegaComputerMachine s_machine;

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    unsigned long long length = OMEGA_COMPUTER_LENGTH_DEFAULT;
    unsigned long long deepest = OMEGA_COMPUTER_DEPTH_DEFAULT;
    unsigned long long budget = OMEGA_COMPUTER_STEPS_DEFAULT;
    const int understood =
        ((count < 2) || omega_computer_request(arguments[1], 2ULL, OMEGA_COMPUTER_LENGTH_MAX, &length)) &&
        ((count < 3) || omega_computer_request(arguments[2], 1ULL, OMEGA_COMPUTER_DEPTH_MAX, &deepest)) &&
        ((count < 4) || omega_computer_request(arguments[3], 1ULL, 1ULL << 40u, &budget)) && (count <= 4);
    if (understood == 0)
    {
        mmgr_line_put(&results.line, "  usage: omega_computer [L, 2 to 40] [depth, 1 to 8] [steps a run]\n");
        sim_check(&results, 0, "the request names its length, its depth and its steps");
        return sim_close(&results, "omega computer");
    }
    // the request's values are at max 40 and 8
    const unsigned int max = (unsigned int)length;
    const unsigned int depths = (unsigned int)deepest;

    // 1. U, and Tromp's test at every depth
    const char *const universal_code = s_omega_computer_universal;
    const embed_word universal_count = OMEGA_COMPUTER_TEXT_BITS(s_omega_computer_universal);
    OmegaComputerTerm universal = {s_universal_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
    embed_word universal_at = 0u;
    const int universal_closed = omega_computer_parse(universal_code, universal_count, &universal_at, 0, &universal) &&
                                 (universal_at == universal_count);
    OmegaComputerTerm delimit = {s_delimit_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
    embed_word delimit_at = 0u;
    const embed_word delimit_count = OMEGA_COMPUTER_TEXT_BITS(s_omega_computer_delimit);
    const int delimit_closed =
        omega_computer_parse(s_omega_computer_delimit, delimit_count, &delimit_at, 0, &delimit) &&
        (delimit_at == delimit_count);
    const embed_word input_count = OMEGA_COMPUTER_TEXT_BITS(s_omega_computer_delimit_input);
    mmgr_line_put(&results.line, "  U, Tromp's universal machine: ");
    mmgr_line_decimal(&results.line, universal_count, 1u);
    mmgr_line_put(&results.line, " bits, ");
    mmgr_line_decimal(&results.line, universal.count, 1u);
    mmgr_line_put(&results.line, " tokens; delimit: ");
    mmgr_line_decimal(&results.line, delimit_count, 1u);
    mmgr_line_put(&results.line, " bits\n");
    OmegaComputerBits code = {s_code_bits, 0u, EMBED_SIZEOF(s_code_bits)};
    omega_computer_code(&universal, &code);
    const int reads_back =
        (code.count == universal_count) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = code.bit, .other = universal_code, .bytes = universal_count) == 0);
    sim_check(&results, universal_closed && (universal_count == 190u) && reads_back,
              "U is one closed term of 190 bits, and its code reads back to itself");
    sim_flush(&results);
    omega_computer_rewrite_open();
    OmegaComputerMachine *const machine = &s_machine;
    omega_computer_machine_open(machine, &universal);
    machine->step_budget = budget;
    OmegaComputerTerm expected = {s_expected_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
    omega_computer_list_tokens(s_omega_computer_delimit_output,
                               OMEGA_COMPUTER_TEXT_BITS(s_omega_computer_delimit_output), &expected);
    OmegaComputerTerm normals[OMEGA_COMPUTER_DEPTH_MAX + 1u];
    for (unsigned int depth = 0u; depth <= OMEGA_COMPUTER_DEPTH_MAX; depth += 1u)
    {
        normals[depth].token = s_normal_tokens[depth];
        normals[depth].count = 0u;
        normals[depth].room = OMEGA_COMPUTER_NORMAL_MAX;
    }
    OmegaComputerTerm *const normal = &normals[0];
    int tromp_ok = delimit_closed;
    mmgr_line_put(&results.line, "  Tromp's test, delimit then 1111000111001: depth, fate, beta steps, and the list\n");
    for (unsigned int depth = 0u; depth <= depths; depth += 1u)
    {
        const OmegaComputerFate fate = omega_computer_run(machine, &delimit, s_omega_computer_delimit_input,
                                                          input_count, depth, universal_code, universal_count, normal);
        const int ok = (fate == OMEGA_COMPUTER_HALTS) && omega_computer_same(normal, &expected);
        tromp_ok = tromp_ok && ok;
        mmgr_line_put(&results.line, "    ");
        mmgr_line_decimal(&results.line, depth, 1u);
        mmgr_line_put(&results.line, (fate == OMEGA_COMPUTER_HALTS) ? "  halts  " : "  does not halt  ");
        mmgr_line_decimal(&results.line, machine->steps, 1u);
        mmgr_line_put(&results.line, "  cells ");
        mmgr_line_decimal(&results.line, machine->thunk_count + machine->environment_count + machine->spine_count, 1u);
        mmgr_line_put(&results.line, (ok != 0) ? "  11010\n" : "  NOT 11010\n");
        sim_flush(&results);
    }
    OmegaComputerTerm rewritten;
    unsigned long long rewrite_taken = 0ULL;
    const OmegaComputerFate delimit_direct = omega_computer_direct(
        &delimit, s_omega_computer_delimit_input, input_count, 1u << 20u, 1u << 19u, &rewritten, &rewrite_taken);
    tromp_ok = tromp_ok && (delimit_direct == OMEGA_COMPUTER_HALTS) && omega_computer_same(&rewritten, &expected);
    mmgr_line_put(&results.line, "    the rewriting, directly: fate ");
    mmgr_line_decimal(&results.line, (unsigned long long)delimit_direct, 1u);
    mmgr_line_put(&results.line, ", ");
    mmgr_line_decimal(&results.line, rewrite_taken, 1u);
    mmgr_line_put(&results.line, " steps, ");
    mmgr_line_decimal(&results.line, rewritten.count, 1u);
    mmgr_line_put(&results.line, " tokens\n");
    sim_check(
        &results, tromp_ok,
        "U reading delimit and 1111000111001 gives the list 11010 at every depth, and the rewriting gives it directly");
    // diagnostic: the rewrite in normal order of U nested, its steps and its largest live term
    {
        OmegaComputerTerm identity = {s_identity_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
        omega_computer_put(&identity, OMEGA_COMPUTER_LAMBDA);
        omega_computer_put(&identity, 1);
        const OmegaComputerTerm *const tried[2] = {&identity, &delimit};
        const char *const inputs[2] = {"", s_omega_computer_delimit_input};
        const embed_word input_counts[2] = {0u, input_count};
        for (unsigned int which = 0u; which < 2u; which += 1u)
        {
            for (unsigned int depth = 1u; depth <= 2u; depth += 1u)
            {
                OmegaComputerBits bits = {s_code_bits, 0u, EMBED_SIZEOF(s_code_bits)};
                for (unsigned int copy = 1u; copy < depth; copy += 1u)
                {
                    omega_computer_bits_put(&bits, universal_code, universal_count);
                }
                omega_computer_code(tried[which], &bits);
                omega_computer_bits_put(&bits, inputs[which], input_counts[which]);
                OmegaComputerTerm nested = {s_nested_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
                omega_computer_put(&nested, OMEGA_COMPUTER_APPLY);
                omega_computer_appended(&nested, universal.token, universal.count);
                omega_computer_list_tokens(bits.bit, bits.count, &nested);
                const embed_word start = nested.count;
                unsigned long long nested_taken = 0ULL;
                OmegaComputerTerm nested_last;
                const OmegaComputerFate nested_fate =
                    omega_computer_rewrite(&nested, 1u << 18u, 1u << 17u, &nested_taken, &nested_last);
                mmgr_line_put(&results.line, "    rewriting ");
                mmgr_line_put(&results.line, (which == 0u) ? "identity" : "delimit");
                mmgr_line_put(&results.line, " depth ");
                mmgr_line_decimal(&results.line, depth, 1u);
                mmgr_line_put(&results.line, ": fate ");
                mmgr_line_decimal(&results.line, (unsigned long long)nested_fate, 1u);
                mmgr_line_put(&results.line, ", steps ");
                mmgr_line_decimal(&results.line, nested_taken, 1u);
                mmgr_line_put(&results.line, ", start ");
                mmgr_line_decimal(&results.line, start, 1u);
                mmgr_line_put(&results.line, " tokens, peak ");
                mmgr_line_decimal(&results.line, s_omega_computer_peak, 1u);
                mmgr_line_put(&results.line, " tokens\n");
                sim_flush(&results);
            }
        }
    }

    // 2 to 4. every closed M through L bits, run on nil at every depth
    OmegaComputerCounts counts;
    omega_computer_count_all(&counts, max);
    unsigned long long halted[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    unsigned long long looped[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    unsigned long long open[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    unsigned long long grew[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    unsigned long long halted_mass[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    unsigned long long steps_total[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    unsigned long long proven_mass = 0ULL;
    unsigned long long programs = 0ULL;
    unsigned long long direct_halted = 0ULL;
    unsigned long long direct_proven = 0ULL;
    unsigned long long agree_direct = 0ULL;
    unsigned long long lazy_missed = 0ULL;
    unsigned long long settled_everywhere = 0ULL;
    unsigned long long contradictions = 0ULL;
    unsigned long long unnested = 0ULL;
    unsigned long long depth_steps[OMEGA_COMPUTER_DEPTH_MAX + 1u] = {0ULL};
    OmegaComputerFate fates[OMEGA_COMPUTER_DEPTH_MAX + 1u];
    for (unsigned int depth = 0u; depth <= OMEGA_COMPUTER_DEPTH_MAX; depth += 1u)
    {
        fates[depth] = OMEGA_COMPUTER_OPEN;
        normals[depth].count = 0u;
    }
    OmegaComputerTerm program = {s_program_tokens, 0u, OMEGA_COMPUTER_PROGRAM_MAX};
    for (unsigned int bits = 2u; bits <= max; bits += 1u)
    {
        const unsigned long long terms = omega_computer_count(&counts, bits, 0u);
        const unsigned long long mass = 1ULL << (max - bits);
        for (unsigned long long index = 0ULL; index < terms; index += 1ULL)
        {
            program.count = 0u;
            omega_computer_unrank(&counts, bits, 0u, index, &program);
            programs += 1ULL;
            unsigned long long taken = 0ULL;
            OmegaComputerTerm direct_normal;
            const OmegaComputerFate direct = omega_computer_direct(
                &program, "", 0u, OMEGA_COMPUTER_REWRITE_STEPS, OMEGA_COMPUTER_REWRITE_TOKENS, &direct_normal, &taken);
            const int proven_by_rewriting = (direct == OMEGA_COMPUTER_LOOPS) || (direct == OMEGA_COMPUTER_DIVERGES);
            machine->step_budget =
                (proven_by_rewriting && (budget > OMEGA_COMPUTER_NEVER_STEPS)) ? OMEGA_COMPUTER_NEVER_STEPS : budget;
            for (unsigned int depth = 0u; depth <= depths; depth += 1u)
            {
                fates[depth] = omega_computer_run(machine, &program, "", 0u, depth, universal_code, universal_count,
                                                  &normals[depth]);
                depth_steps[depth] = machine->steps;
            }
            // the direct run halts where the rewrite or the lazy machine at depth 0 halts, and never halts where
            // either proves it
            const int rewrite_halts = direct == OMEGA_COMPUTER_HALTS;
            const int rewrite_never = (direct == OMEGA_COMPUTER_LOOPS) || (direct == OMEGA_COMPUTER_DIVERGES);
            const OmegaComputerTerm *const reference = rewrite_halts ? &direct_normal : &normals[0];
            const int reference_halts = rewrite_halts || (fates[0] == OMEGA_COMPUTER_HALTS);
            int never = rewrite_never;
            for (unsigned int depth = 0u; depth <= depths; depth += 1u)
            {
                never = never || (fates[depth] == OMEGA_COMPUTER_LOOPS);
            }
            if (rewrite_halts && (fates[0] == OMEGA_COMPUTER_HALTS))
            {
                const int agree = omega_computer_same(&direct_normal, &normals[0]);
                agree_direct += (agree != 0) ? 1ULL : 0ULL;
                contradictions += (agree != 0) ? 0ULL : 1ULL;
            }
            lazy_missed += (rewrite_halts && (fates[0] != OMEGA_COMPUTER_HALTS)) ? 1ULL : 0ULL;
            direct_halted += (reference_halts != 0) ? 1ULL : 0ULL;
            direct_proven += (never != 0) ? 1ULL : 0ULL;
            contradictions += ((reference_halts != 0) && (never != 0)) ? 1ULL : 0ULL;
            proven_mass += (never != 0) ? mass : 0ULL;
            int everywhere = reference_halts;
            for (unsigned int depth = 0u; depth <= depths; depth += 1u)
            {
                const int halts = (depth == 0u) ? reference_halts : (fates[depth] == OMEGA_COMPUTER_HALTS);
                if (halts != 0)
                {
                    halted[depth] += 1ULL;
                    halted_mass[depth] += mass;
                    // a halt at any depth has the direct run's normal form, and no run proves it never halts
                    if ((depth > 0u) &&
                        (((reference_halts != 0) && (omega_computer_same(&normals[depth], reference) == 0)) ||
                         (never != 0)))
                    {
                        contradictions += 1ULL;
                    }
                    // every M the inner machine finishes, the outer machine finished
                    if (depth > 0u)
                    {
                        const int outer = (depth == 1u) ? reference_halts : (fates[depth - 1u] == OMEGA_COMPUTER_HALTS);
                        unnested += (outer != 0) ? 0ULL : 1ULL;
                    }
                }
                else
                {
                    everywhere = 0;
                    const OmegaComputerFate fate = (depth == 0u) ? (rewrite_never ? direct : fates[0]) : fates[depth];
                    looped[depth] +=
                        ((fate == OMEGA_COMPUTER_LOOPS) || (fate == OMEGA_COMPUTER_DIVERGES)) ? 1ULL : 0ULL;
                    open[depth] += (fate == OMEGA_COMPUTER_OPEN) ? 1ULL : 0ULL;
                    grew[depth] += (fate == OMEGA_COMPUTER_GREW) ? 1ULL : 0ULL;
                }
            }
            if (everywhere != 0)
            {
                settled_everywhere += 1ULL;
                for (unsigned int depth = 0u; depth <= depths; depth += 1u)
                {
                    steps_total[depth] += depth_steps[depth];
                }
            }
        }
    }
    omega_computer_machine_close(machine);
    omega_computer_rewrite_close();

    // the mass of every code through L bits, closed or not, over 2^L; what it leaves of 1 bounds every longer code
    unsigned long long all_codes[OMEGA_COMPUTER_LENGTH_MAX + 1u] = {0ULL};
    unsigned long long counted = 0ULL;
    unsigned long long closed_mass = 0ULL;
    for (unsigned int bits = 2u; bits <= max; bits += 1u)
    {
        unsigned long long codes = 1ULL + all_codes[bits - 2u];
        for (unsigned int left = 2u; (left + 4u) <= bits; left += 1u)
        {
            codes += all_codes[left] * all_codes[bits - 2u - left];
        }
        all_codes[bits] = codes;
        counted += codes << (max - bits);
        closed_mass += omega_computer_count(&counts, bits, 0u) << (max - bits);
    }
    const unsigned long long total = 1ULL << max;
    // the upper bound: everything but the proven non-halts and the codes through L with a free variable
    const unsigned long long upper = total - proven_mass - (counted - closed_mass);

    mmgr_line_put(&results.line, "  ");
    mmgr_line_decimal(&results.line, programs, 1u);
    mmgr_line_put(&results.line, " closed programs through ");
    mmgr_line_decimal(&results.line, max, 1u);
    mmgr_line_put(&results.line, " bits, run on nil; the direct run halts ");
    mmgr_line_decimal(&results.line, direct_halted, 1u);
    mmgr_line_put(&results.line, " and proves ");
    mmgr_line_decimal(&results.line, direct_proven, 1u);
    mmgr_line_put(&results.line, " never halt; the rewriting and the lazy machine agree on ");
    mmgr_line_decimal(&results.line, agree_direct, 1u);
    mmgr_line_put(&results.line, " normal forms\n  depth  halted  proven never  out of steps  outgrew  Omega_nil at "
                                 "least  proven bits  steps (settled everywhere)\n");
    unsigned long long previous_mass = 0ULL;
    int nested = 1;
    for (unsigned int depth = 0u; depth <= depths; depth += 1u)
    {
        nested = nested && ((depth == 0u) || (halted_mass[depth] <= previous_mass));
        previous_mass = halted_mass[depth];
        mmgr_line_put(&results.line, "    ");
        mmgr_line_decimal(&results.line, depth, 1u);
        mmgr_line_put(&results.line, "  ");
        mmgr_line_decimal(&results.line, halted[depth], 1u);
        mmgr_line_put(&results.line, "  ");
        mmgr_line_decimal(&results.line, looped[depth], 1u);
        mmgr_line_put(&results.line, "  ");
        mmgr_line_decimal(&results.line, open[depth], 1u);
        mmgr_line_put(&results.line, "  ");
        mmgr_line_decimal(&results.line, grew[depth], 1u);
        mmgr_line_put(&results.line, "  ");
        omega_computer_binary(&results.line, halted_mass[depth], max);
        mmgr_line_put(&results.line, "  ");
        mmgr_line_decimal(&results.line, omega_computer_proven(halted_mass[depth], upper, max), 1u);
        mmgr_line_put(&results.line, "  ");
        mmgr_line_decimal(&results.line, steps_total[depth], 1u);
        if (depth > 0u)
        {
            mmgr_line_put(&results.line, " (x");
            sim_fraction_print(&results.line, steps_total[depth],
                               (steps_total[depth - 1u] == 0ULL) ? 1ULL : steps_total[depth - 1u], 2u);
            mmgr_line_ch(&results.line, ')');
        }
        mmgr_line_ch(&results.line, '\n');
        sim_flush(&results);
    }
    mmgr_line_put(&results.line, "  Omega_nil at max ");
    omega_computer_binary(&results.line, upper, max);
    mmgr_line_put(&results.line, " at every depth; ");
    mmgr_line_decimal(&results.line, settled_everywhere, 1u);
    mmgr_line_put(&results.line, " programs halt at every depth\n");
    sim_check(&results, contradictions == 0ULL,
              "every normal form at every depth is the direct run's, token for token, and no run halts that any run "
              "proves never halts");
    sim_check(&results, (unnested == 0ULL) && nested,
              "each depth's bracket contains the one outside it: every program the inner machine finishes, the outer "
              "finished");
    sim_check(&results, (lazy_missed == 0ULL) && (agree_direct > 0ULL),
              "the lazy machine reaches every normal form the rewriting reaches, run directly");
    return sim_close(&results, "omega computer");
}

// Cells and terms: the count of terms, a term from its rank, the parse of a term, and its
// reduction

// the run ended with `why`, as a table passes its bound or the pool gives no cell
static void omega_computer_refused(const char *why)
{
    static const char s_head[] = "omega_computer: ";
    platform_terminal_write(1, s_head, (unsigned long long)(EMBED_SIZEOF(s_head) - 1u));
    platform_terminal_write(
        1, why,
        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = why, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    platform_terminal_write(1, "\n", 1ULL);
    platform_process_ended(2);
}

// A cell of `count` elements of `size` bytes on the persistent tier. The run ends where the pool gives no cell
// [RETURNS OWNERSHIP]
static void *omega_computer_taken(unsigned long long count, unsigned long long size)
{
    void *const cell =
        platform_cell_taken(count * size, (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (cell == EMBED_NULL)
    {
        omega_computer_refused("the pool gave no cell");
    }
    return cell;
}

// a cell that omega_computer_taken gave, given back [TAKES OWNERSHIP]
static void omega_computer_given(void *cell)
{
    platform_cell_released(cell, (unsigned int)platform_place_g_program_owner);
}

static void omega_computer_put(OmegaComputerTerm *term, int token)
{
    if (term->count == term->room)
    {
        omega_computer_refused("a term passes its room");
    }
    term->token[term->count] = token;
    term->count += 1u;
}

// 1 where the two terms are the same tokens
static int omega_computer_same(const OmegaComputerTerm *left, const OmegaComputerTerm *right)
{
    return (left->count == right->count) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->token, .other = right->token,
                       .bytes = left->count * EMBED_SIZEOF(int)) == 0);
}

// `count` bits of `text` put at the end of the bits
static void omega_computer_bits_put(OmegaComputerBits *bits, const char *text, embed_word count)
{
    if (count > (bits->room - bits->count))
    {
        omega_computer_refused("a text of bits passes its room");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bits->bit[bits->count], .src = text, .bytes = count);
    bits->count += count;
}

// the closed-under-k count of n-bit codes; k past n - 1 counts as n - 1
static unsigned long long omega_computer_count(const OmegaComputerCounts *counts, unsigned int length,
                                               unsigned int depth)
{
    if (length < 2u)
    {
        return 0ULL;
    }
    const unsigned int range = (depth < (length - 1u)) ? depth : (length - 1u);
    return counts->count[length][range];
}

static void omega_computer_count_all(OmegaComputerCounts *counts, unsigned int max)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts->count, .bytes = EMBED_SIZEOF(counts->count), .val = 0);
    for (unsigned int length = 2u; length <= max; length += 1u)
    {
        for (unsigned int depth = 0u; depth < length; depth += 1u)
        {
            unsigned long long total = ((length - 1u) <= depth) ? 1ULL : 0ULL;
            total += omega_computer_count(counts, length - 2u, depth + 1u);
            for (unsigned int left = 2u; (left + 4u) <= length; left += 1u)
            {
                total +=
                    omega_computer_count(counts, left, depth) * omega_computer_count(counts, length - 2u - left, depth);
            }
            counts->count[length][depth] = total;
        }
    }
}

// the term of `length` bits closed under `depth` at `index` in the count's order: the variable, then the lambda, then
// the applications by the left part's length
static void omega_computer_unrank(const OmegaComputerCounts *counts, unsigned int length, unsigned int depth,
                                  unsigned long long index, OmegaComputerTerm *term)
{
    if ((length - 1u) <= depth)
    {
        if (index == 0ULL)
        {
            // an index below the length, which is at max 40
            omega_computer_put(term, (int)(length - 1u));
            return;
        }
        index -= 1ULL;
    }
    const unsigned long long bodies = omega_computer_count(counts, length - 2u, depth + 1u);
    if (index < bodies)
    {
        omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
        omega_computer_unrank(counts, length - 2u, depth + 1u, index, term);
        return;
    }
    index -= bodies;
    for (unsigned int left = 2u; (left + 4u) <= length; left += 1u)
    {
        const unsigned long long lefts = omega_computer_count(counts, left, depth);
        const unsigned long long rights = omega_computer_count(counts, length - 2u - left, depth);
        if (index < (lefts * rights))
        {
            omega_computer_put(term, OMEGA_COMPUTER_APPLY);
            omega_computer_unrank(counts, left, depth, index / rights, term);
            omega_computer_unrank(counts, length - 2u - left, depth, index % rights, term);
            return;
        }
        index -= lefts * rights;
    }
}

// the `length` bits of a code read into tokens from `at`; 1 where it is one term with every variable bound
static int omega_computer_parse(const char *code, embed_word length, embed_word *at, int depth, OmegaComputerTerm *term)
{
    if ((*at + 2u) > length)
    {
        return 0;
    }
    if (code[*at] == '0')
    {
        const int lambda = code[*at + 1u] == '0';
        *at += 2u;
        if (lambda != 0)
        {
            omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
            return omega_computer_parse(code, length, at, depth + 1, term);
        }
        omega_computer_put(term, OMEGA_COMPUTER_APPLY);
        return omega_computer_parse(code, length, at, depth, term) &&
               omega_computer_parse(code, length, at, depth, term);
    }
    const embed_word ones =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &code[*at], .cap = length - *at, .other = "1");
    *at += ones;
    if (*at >= length)
    {
        return 0;
    }
    *at += 1u;
    // a run of ones within a code of at max OMEGA_COMPUTER_BITS_MAX bits. An int stores its count
    const int index = (int)ones;
    omega_computer_put(term, index);
    return (index <= depth) ? 1 : 0;
}

// the term's code put at the end of `code`
static void omega_computer_code(const OmegaComputerTerm *term, OmegaComputerBits *code)
{
    for (embed_word at = 0u; at < term->count; at += 1u)
    {
        const int token = term->token[at];
        if (token == OMEGA_COMPUTER_LAMBDA)
        {
            omega_computer_bits_put(code, "00", 2u);
        }
        else if (token == OMEGA_COMPUTER_APPLY)
        {
            omega_computer_bits_put(code, "01", 2u);
        }
        else
        {
            // an index from 1, at max the lambdas above it
            const embed_word ones = (embed_word)token;
            if ((ones + 1u) > (code->room - code->count))
            {
                omega_computer_refused("a text of bits passes its room");
            }
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &code->bit[code->count], .bytes = ones, .val = '1');
            code->count += ones;
            omega_computer_bits_put(code, "0", 1u);
        }
    }
}

// The bits as Tromp's list: cons b rest = \z. z b rest. A 0 is the true \x\y. x, a 1 is the false \x\y. y, and nil
// is the false
static void omega_computer_list_tokens(const char *bits, embed_word count, OmegaComputerTerm *term)
{
    for (embed_word at = 0u; at < count; at += 1u)
    {
        omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
        omega_computer_put(term, OMEGA_COMPUTER_APPLY);
        omega_computer_put(term, OMEGA_COMPUTER_APPLY);
        omega_computer_put(term, 1);
        omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
        omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
        omega_computer_put(term, (bits[at] == '0') ? 2 : 1);
    }
    omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
    omega_computer_put(term, OMEGA_COMPUTER_LAMBDA);
    omega_computer_put(term, 1);
}

// The rewrite, as chaitin_omega's: one past the subterm that starts at `at`. Each token is a step of the count of the
// subterms that the walk still needs
static embed_word omega_computer_end(const int *term, embed_word at)
{
    long need = 1;
    while (need > 0)
    {
        const int token = term[at];
        at += 1u;
        need += (token == OMEGA_COMPUTER_APPLY) ? 1 : ((token == OMEGA_COMPUTER_LAMBDA) ? 0 : -1);
    }
    return at;
}

// the argument copied under `lifted` more lambdas: a variable bound outside it moves out by that many
static embed_word omega_computer_lift(const int *term, embed_word at, int bound, int lifted, OmegaComputerTerm *out)
{
    const int token = term[at];
    if (token == OMEGA_COMPUTER_LAMBDA)
    {
        omega_computer_put(out, OMEGA_COMPUTER_LAMBDA);
        return omega_computer_lift(term, at + 1u, bound + 1, lifted, out);
    }
    if (token == OMEGA_COMPUTER_APPLY)
    {
        omega_computer_put(out, OMEGA_COMPUTER_APPLY);
        const embed_word right = omega_computer_lift(term, at + 1u, bound, lifted, out);
        return omega_computer_lift(term, right, bound, lifted, out);
    }
    omega_computer_put(out, (token > bound) ? (token + lifted) : token);
    return at + 1u;
}

// the body with the argument put for the variable its lambda binds, and every variable bound past that lambda moved
// in by one
static embed_word omega_computer_substitute(const int *term, embed_word at, int depth, embed_word argument,
                                            OmegaComputerTerm *out)
{
    const int token = term[at];
    if (token == OMEGA_COMPUTER_LAMBDA)
    {
        omega_computer_put(out, OMEGA_COMPUTER_LAMBDA);
        return omega_computer_substitute(term, at + 1u, depth + 1, argument, out);
    }
    if (token == OMEGA_COMPUTER_APPLY)
    {
        omega_computer_put(out, OMEGA_COMPUTER_APPLY);
        const embed_word right = omega_computer_substitute(term, at + 1u, depth, argument, out);
        return omega_computer_substitute(term, right, depth, argument, out);
    }
    if (token == (depth + 1))
    {
        (void)omega_computer_lift(term, argument, 0, depth, out);
    }
    else
    {
        omega_computer_put(out, (token > (depth + 1)) ? (token - 1) : token);
    }
    return at + 1u;
}

// the `count` tokens from `from` put at the end of the term
static void omega_computer_appended(OmegaComputerTerm *term, const int *from, embed_word count)
{
    if (count > (term->room - term->count))
    {
        omega_computer_refused("a term passes its room");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &term->token[term->count], .src = from,
               .bytes = count * EMBED_SIZEOF(int));
    term->count += count;
}

// One normal order step. The leftmost outermost redex is the first application whose left part is a lambda, in the
// order of the code. The answer is 0 at a normal form
static int omega_computer_step(const OmegaComputerTerm *term, OmegaComputerTerm *next)
{
    for (embed_word at = 0u; (at + 1u) < term->count; at += 1u)
    {
        if ((term->token[at] == OMEGA_COMPUTER_APPLY) && (term->token[at + 1u] == OMEGA_COMPUTER_LAMBDA))
        {
            const embed_word argument = omega_computer_end(term->token, at + 1u);
            const embed_word after = omega_computer_end(term->token, argument);
            next->count = 0u;
            omega_computer_appended(next, term->token, at);
            (void)omega_computer_substitute(term->token, at + 2u, 0, argument, next);
            omega_computer_appended(next, &term->token[after], term->count - after);
            return 1;
        }
    }
    return 0;
}

// the leading applications of the term
static unsigned int omega_computer_applications(const OmegaComputerTerm *term)
{
    unsigned int range = 0u;
    while ((range < term->count) && (term->token[range] == OMEGA_COMPUTER_APPLY))
    {
        range += 1u;
    }
    return range;
}

// A term's spine: k leading applications, then the head, then its k arguments. The spine subterm at position a runs
// from token a to ends[a], and `ends` holds k + 1 of them. The answer is k.
static unsigned int omega_computer_spine(const OmegaComputerTerm *term, embed_word *ends)
{
    const unsigned int range = omega_computer_applications(term);
    embed_word end = omega_computer_end(term->token, range);
    ends[range] = end;
    for (unsigned int position = range; position > 0u; position -= 1u)
    {
        end = omega_computer_end(term->token, end);
        ends[position - 1u] = end;
    }
    return range;
}

// the spine position of the head redex, where the term is an application spine over a lambda
static unsigned int omega_computer_head_redex(const OmegaComputerTerm *term)
{
    const unsigned int range = omega_computer_applications(term);
    return ((range > 0u) && (range < term->count) && (term->token[range] == OMEGA_COMPUTER_LAMBDA))
               ? (range - 1u)
               : OMEGA_COMPUTER_NOT_HEAD;
}

// proven growth without end (chaitin_omega's omega_grows_forever): a spine subterm reduced only by head steps comes
// back deeper on the spine. It has no head normal form and neither has the term
static int omega_computer_grows_forever(const OmegaComputerTerm *stored, const embed_word *stored_ends,
                                        unsigned int stored_range, const OmegaComputerTerm *term, unsigned int least,
                                        embed_word *ends)
{
    const unsigned int range = omega_computer_spine(term, ends);
    const unsigned int deepest = (least < stored_range) ? least : stored_range;
    for (unsigned int from = 0u; from <= deepest; from += 1u)
    {
        const embed_word size = stored_ends[from] - from;
        for (unsigned int to = from + 1u; to <= range; to += 1u)
        {
            if (((ends[to] - to) == size) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &stored->token[from], .other = &term->token[to],
                            .bytes = size * EMBED_SIZEOF(int)) == 0))
            {
                return 1;
            }
        }
    }
    return 0;
}

// The rewrite of a term, the machine and the run

// The rewrite's tables: two terms that take turns as the term and its next step, and the term that Brent's watcher
// stores. Also the ends of the two spines. Each is one cell of the persistent tier at OMEGA_COMPUTER_TERM_MAX, as the
// sim runs thousands of rewrites
static OmegaComputerTerm s_rewrite_terms[2];
static OmegaComputerTerm s_rewrite_stored;
static embed_word *s_rewrite_ends;
static embed_word *s_rewrite_stored_ends;

static void omega_computer_term_taken(OmegaComputerTerm *term)
{
    term->token = (int *)omega_computer_taken(OMEGA_COMPUTER_TERM_MAX, EMBED_SIZEOF(int));
    term->count = 0u;
    term->room = OMEGA_COMPUTER_TERM_MAX;
}

static void omega_computer_rewrite_open(void)
{
    omega_computer_term_taken(&s_rewrite_terms[0]);
    omega_computer_term_taken(&s_rewrite_terms[1]);
    omega_computer_term_taken(&s_rewrite_stored);
    s_rewrite_ends = (embed_word *)omega_computer_taken(OMEGA_COMPUTER_TERM_MAX + 1u, EMBED_SIZEOF(embed_word));
    s_rewrite_stored_ends = (embed_word *)omega_computer_taken(OMEGA_COMPUTER_TERM_MAX + 1u, EMBED_SIZEOF(embed_word));
}

static void omega_computer_rewrite_close(void)
{
    omega_computer_given(s_rewrite_stored_ends);
    omega_computer_given(s_rewrite_ends);
    omega_computer_given(s_rewrite_stored.token);
    omega_computer_given(s_rewrite_terms[1].token);
    omega_computer_given(s_rewrite_terms[0].token);
}

// the stored term made a copy of the term
static void omega_computer_stored(const OmegaComputerTerm *term)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rewrite_stored.token, .src = term->token,
               .bytes = term->count * EMBED_SIZEOF(int));
    s_rewrite_stored.count = term->count;
}

// Normal order from `start` under a step and a size budget, watched by Brent's cycle finder and the growth proof.
// `result` names the last term, in the rewriting's tables until the next rewrite, and on a halt it is the normal form
static OmegaComputerFate omega_computer_rewrite(const OmegaComputerTerm *start, unsigned int steps, unsigned int tokens,
                                                unsigned long long *taken, OmegaComputerTerm *result)
{
    OmegaComputerTerm *term = &s_rewrite_terms[0];
    OmegaComputerTerm *next = &s_rewrite_terms[1];
    term->count = 0u;
    if (start->count > term->room)
    {
        omega_computer_refused("a term passes its room");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = term->token, .src = start->token,
               .bytes = start->count * EMBED_SIZEOF(int));
    term->count = start->count;
    s_omega_computer_peak = term->count;
    omega_computer_stored(term);
    unsigned int stored_range = omega_computer_spine(&s_rewrite_stored, s_rewrite_stored_ends);
    unsigned int least = OMEGA_COMPUTER_NOT_HEAD - 1u;
    unsigned int power = 1u;
    unsigned int since = 0u;
    *taken = steps;
    OmegaComputerFate fate = OMEGA_COMPUTER_OPEN;
    unsigned int step = 0u;
    for (; step < steps; step += 1u)
    {
        const unsigned int redex = omega_computer_head_redex(term);
        if (omega_computer_step(term, next) == 0)
        {
            *taken = step;
            fate = OMEGA_COMPUTER_HALTS;
            break;
        }
        least = ((redex == OMEGA_COMPUTER_NOT_HEAD) || (least == OMEGA_COMPUTER_NOT_HEAD))
                    ? OMEGA_COMPUTER_NOT_HEAD
                    : ((redex < least) ? redex : least);
        OmegaComputerTerm *const swapped = term;
        term = next;
        next = swapped;
        s_omega_computer_peak = (term->count > s_omega_computer_peak) ? term->count : s_omega_computer_peak;
        if (omega_computer_same(term, &s_rewrite_stored) != 0)
        {
            fate = OMEGA_COMPUTER_LOOPS;
            break;
        }
        if ((least != OMEGA_COMPUTER_NOT_HEAD) &&
            (omega_computer_grows_forever(&s_rewrite_stored, s_rewrite_stored_ends, stored_range, term, least,
                                          s_rewrite_ends) != 0))
        {
            fate = OMEGA_COMPUTER_DIVERGES;
            break;
        }
        if (term->count > (embed_word)tokens)
        {
            fate = OMEGA_COMPUTER_GREW;
            break;
        }
        since += 1u;
        if (since == power)
        {
            omega_computer_stored(term);
            stored_range = omega_computer_spine(&s_rewrite_stored, s_rewrite_stored_ends);
            least = OMEGA_COMPUTER_NOT_HEAD - 1u;
            power *= 2u;
            since = 0u;
        }
    }
    if (step == steps)
    {
        fate = (omega_computer_step(term, next) == 0) ? OMEGA_COMPUTER_HALTS : OMEGA_COMPUTER_OPEN;
    }
    *result = *term;
    return fate;
}

// The lazy machine: a node appended to the term arena
static int omega_computer_node(OmegaComputerMachine *machine, int type, int left, int right)
{
    if (machine->node_count == OMEGA_COMPUTER_NODES_MAX)
    {
        omega_computer_refused("the lazy machine's nodes pass their table");
    }
    OmegaComputerNode *const node = &machine->nodes[machine->node_count];
    node->type = type;
    node->left = left;
    node->right = right;
    machine->node_count += 1u;
    // the arena holds at max OMEGA_COMPUTER_NODES_MAX nodes, far below 2^31
    return (int)(machine->node_count - 1u);
}

// the tokens from `at` as nodes; returns the root and leaves `at` one past the term
static int omega_computer_compile(OmegaComputerMachine *machine, const OmegaComputerTerm *term, embed_word *at)
{
    const int token = term->token[*at];
    *at += 1u;
    if (token == OMEGA_COMPUTER_LAMBDA)
    {
        const int body = omega_computer_compile(machine, term, at);
        return omega_computer_node(machine, OMEGA_COMPUTER_NODE_LAMBDA, body, 0);
    }
    if (token == OMEGA_COMPUTER_APPLY)
    {
        const int function = omega_computer_compile(machine, term, at);
        const int argument = omega_computer_compile(machine, term, at);
        return omega_computer_node(machine, OMEGA_COMPUTER_NODE_APPLY, function, argument);
    }
    return omega_computer_node(machine, OMEGA_COMPUTER_NODE_VARIABLE, token, 0);
}

// the bits as Tromp's list, built from its end. The list shares the true, the false and the variable nodes
static int omega_computer_list(OmegaComputerMachine *machine, const char *bits, embed_word count)
{
    int rest = machine->false_node;
    for (embed_word at = count; at > 0u; at -= 1u)
    {
        const int bit = (bits[at - 1u] == '0') ? machine->true_node : machine->false_node;
        const int applied = omega_computer_node(machine, OMEGA_COMPUTER_NODE_APPLY, machine->variable_node, bit);
        const int pair = omega_computer_node(machine, OMEGA_COMPUTER_NODE_APPLY, applied, rest);
        rest = omega_computer_node(machine, OMEGA_COMPUTER_NODE_LAMBDA, pair, 0);
    }
    return rest;
}

static void omega_computer_machine_open(OmegaComputerMachine *machine, const OmegaComputerTerm *universal)
{
    const unsigned long long arena = OMEGA_COMPUTER_CELLS_MAX + OMEGA_COMPUTER_CELLS_SPARE;
    machine->thunks = (OmegaComputerThunk *)omega_computer_taken(arena, EMBED_SIZEOF(OmegaComputerThunk));
    machine->environments = (OmegaComputerCell *)omega_computer_taken(arena, EMBED_SIZEOF(OmegaComputerCell));
    machine->spines = (OmegaComputerCell *)omega_computer_taken(arena, EMBED_SIZEOF(OmegaComputerCell));
    machine->stack = (int *)omega_computer_taken(OMEGA_COMPUTER_CELLS_MAX, EMBED_SIZEOF(int));
    machine->work =
        (OmegaComputerWork *)omega_computer_taken(OMEGA_COMPUTER_CELLS_MAX, EMBED_SIZEOF(OmegaComputerWork));
    machine->arguments = (int *)omega_computer_taken(OMEGA_COMPUTER_CELLS_MAX, EMBED_SIZEOF(int));
    machine->thunk_count = 0u;
    machine->environment_count = 0u;
    machine->spine_count = 0u;
    machine->stack_count = 0u;
    machine->work_count = 0u;
    machine->argument_count = 0u;
    machine->node_count = 0u;
    machine->variable_node = omega_computer_node(machine, OMEGA_COMPUTER_NODE_VARIABLE, 1, 0);
    const int second = omega_computer_node(machine, OMEGA_COMPUTER_NODE_VARIABLE, 2, 0);
    machine->true_node = omega_computer_node(machine, OMEGA_COMPUTER_NODE_LAMBDA,
                                             omega_computer_node(machine, OMEGA_COMPUTER_NODE_LAMBDA, second, 0), 0);
    machine->false_node =
        omega_computer_node(machine, OMEGA_COMPUTER_NODE_LAMBDA,
                            omega_computer_node(machine, OMEGA_COMPUTER_NODE_LAMBDA, machine->variable_node, 0), 0);
    embed_word at = 0u;
    machine->universal_node = omega_computer_compile(machine, universal, &at);
    machine->fixed_nodes = machine->node_count;
}

static void omega_computer_machine_close(OmegaComputerMachine *machine)
{
    omega_computer_given(machine->arguments);
    omega_computer_given(machine->work);
    omega_computer_given(machine->stack);
    omega_computer_given(machine->spines);
    omega_computer_given(machine->environments);
    omega_computer_given(machine->thunks);
}

static int omega_computer_cells_left(const OmegaComputerMachine *machine)
{
    return (machine->thunk_count + machine->environment_count + machine->spine_count) <
           (embed_word)OMEGA_COMPUTER_CELLS_MAX;
}

static int omega_computer_thunk(OmegaComputerMachine *machine, int term, int environment)
{
    OmegaComputerThunk *const thunk = &machine->thunks[machine->thunk_count];
    thunk->term = term;
    thunk->environment = environment;
    thunk->state = OMEGA_COMPUTER_UNEVALUATED;
    thunk->neutral = 0;
    thunk->value = 0;
    thunk->value_cells = -1;
    machine->thunk_count += 1u;
    // the cells stay below OMEGA_COMPUTER_CELLS_MAX + OMEGA_COMPUTER_CELLS_SPARE, 2^25 + 4
    return (int)(machine->thunk_count - 1u);
}

static int omega_computer_cell(OmegaComputerCell *cells, embed_word *count, int thunk, int next)
{
    cells[*count].thunk = thunk;
    cells[*count].next = next;
    *count += 1u;
    // the cells stay below OMEGA_COMPUTER_CELLS_MAX + OMEGA_COMPUTER_CELLS_SPARE, 2^25 + 4
    return (int)(*count - 1u);
}

// a value pushed on a table of the machine that holds OMEGA_COMPUTER_CELLS_MAX of them
static void omega_computer_pushed(int *table, embed_word *count, int value)
{
    if (*count == (embed_word)OMEGA_COMPUTER_CELLS_MAX)
    {
        omega_computer_refused("a table of the lazy machine passes its bound");
    }
    table[*count] = value;
    *count += 1u;
}

// the thunk the variable `index` (from 1) names in the environment
static int omega_computer_lookup(const OmegaComputerMachine *machine, int environment, int index)
{
    int cell = environment;
    for (int step = 1; step < index; step += 1)
    {
        cell = machine->environments[(embed_word)cell].next;
    }
    return machine->environments[(embed_word)cell].thunk;
}

// The thunk to its weak head normal form, by Krivine's machine with Sestoft's update frames. The stack stores
// arguments (a thunk, shifted up one) and updates (a thunk, shifted up one, with the low bit set).
//
// A lambda that meets an argument is a beta step. A lambda that meets an update becomes the value of that thunk. A
// variable whose thunk has its value continues as that value. The machine enters a thunk that it did not evaluate
// under an update. A thunk that the machine already entered needs itself to make its own value. It never has one, and
// nor has the term.
static OmegaComputerFate omega_computer_whnf(OmegaComputerMachine *machine, int root)
{
    if (machine->thunks[(embed_word)root].state == OMEGA_COMPUTER_EVALUATED)
    {
        return OMEGA_COMPUTER_HALTS;
    }
    if (machine->thunks[(embed_word)root].state == OMEGA_COMPUTER_ENTERED)
    {
        return OMEGA_COMPUTER_LOOPS;
    }
    int *const stack = machine->stack;
    machine->stack_count = 0u;
    omega_computer_pushed(stack, &machine->stack_count, (root << 1) | 1);
    machine->thunks[(embed_word)root].state = OMEGA_COMPUTER_ENTERED;
    int term = machine->thunks[(embed_word)root].term;
    int environment = machine->thunks[(embed_word)root].environment;
    for (;;)
    {
        const OmegaComputerNode node = machine->nodes[(embed_word)term];
        if (node.type == OMEGA_COMPUTER_NODE_APPLY)
        {
            if (omega_computer_cells_left(machine) == 0)
            {
                return OMEGA_COMPUTER_GREW;
            }
            const OmegaComputerNode argument = machine->nodes[(embed_word)node.right];
            // a variable argument shares the thunk it names. No chain of thunks forms
            const int thunk = (argument.type == OMEGA_COMPUTER_NODE_VARIABLE)
                                  ? omega_computer_lookup(machine, environment, argument.left)
                                  : omega_computer_thunk(machine, node.right, environment);
            omega_computer_pushed(stack, &machine->stack_count, thunk << 1);
            term = node.left;
            continue;
        }
        if (node.type == OMEGA_COMPUTER_NODE_LAMBDA)
        {
            const int top = stack[machine->stack_count - 1u];
            if ((top & 1) == 0)
            {
                if (machine->steps >= machine->step_budget)
                {
                    return OMEGA_COMPUTER_OPEN;
                }
                if (omega_computer_cells_left(machine) == 0)
                {
                    return OMEGA_COMPUTER_GREW;
                }
                machine->stack_count -= 1u;
                environment =
                    omega_computer_cell(machine->environments, &machine->environment_count, top >> 1, environment);
                term = node.left;
                machine->steps += 1ULL;
                continue;
            }
            OmegaComputerThunk *const updated = &machine->thunks[(embed_word)(top >> 1)];
            updated->state = OMEGA_COMPUTER_EVALUATED;
            updated->neutral = 0;
            updated->value = term;
            updated->value_cells = environment;
            machine->stack_count -= 1u;
            if (machine->stack_count == 0u)
            {
                return OMEGA_COMPUTER_HALTS;
            }
            continue;
        }
        const int named = omega_computer_lookup(machine, environment, node.left);
        const OmegaComputerThunk thunk = machine->thunks[(embed_word)named];
        if (thunk.state == OMEGA_COMPUTER_UNEVALUATED)
        {
            machine->thunks[(embed_word)named].state = OMEGA_COMPUTER_ENTERED;
            omega_computer_pushed(stack, &machine->stack_count, (named << 1) | 1);
            term = thunk.term;
            environment = thunk.environment;
            continue;
        }
        if (thunk.state == OMEGA_COMPUTER_ENTERED)
        {
            return OMEGA_COMPUTER_LOOPS;
        }
        if (thunk.neutral == 0)
        {
            term = thunk.value;
            environment = thunk.value_cells;
            continue;
        }
        // a variable applied: every argument on the stack joins its spine, and every update takes the spine so far
        int spine = thunk.value_cells;
        while (machine->stack_count != 0u)
        {
            const int entry = stack[machine->stack_count - 1u];
            machine->stack_count -= 1u;
            if ((entry & 1) == 0)
            {
                if (omega_computer_cells_left(machine) == 0)
                {
                    return OMEGA_COMPUTER_GREW;
                }
                spine = omega_computer_cell(machine->spines, &machine->spine_count, entry >> 1, spine);
                continue;
            }
            OmegaComputerThunk *const updated = &machine->thunks[(embed_word)(entry >> 1)];
            updated->state = OMEGA_COMPUTER_EVALUATED;
            updated->neutral = 1;
            updated->value = thunk.value;
            updated->value_cells = spine;
        }
        return OMEGA_COMPUTER_HALTS;
    }
}

// an item pushed on the machine's work, which holds OMEGA_COMPUTER_CELLS_MAX of them
static void omega_computer_work_pushed(OmegaComputerMachine *machine, int thunk, int depth)
{
    if (machine->work_count == (embed_word)OMEGA_COMPUTER_CELLS_MAX)
    {
        omega_computer_refused("the lazy machine's work passes its table");
    }
    machine->work[machine->work_count].thunk = thunk;
    machine->work[machine->work_count].depth = depth;
    machine->work_count += 1u;
}

// The normal form of the thunk, read back as tokens. To read back a lambda, the machine puts a fresh variable for its
// own and reads its body a lambda deeper. A variable applied to its spine reads back as the variable, then each
// argument in turn. The index of the variable comes from the depth and the level of its lambda. The machine first
// takes every thunk that it reads to its weak head normal form, which normal order needs too. This reaches the normal
// form wherever one exists.
static OmegaComputerFate omega_computer_normal(OmegaComputerMachine *machine, int root, OmegaComputerTerm *out)
{
    out->count = 0u;
    machine->work_count = 0u;
    omega_computer_work_pushed(machine, root, 0);
    while (machine->work_count != 0u)
    {
        const OmegaComputerWork item = machine->work[machine->work_count - 1u];
        machine->work_count -= 1u;
        const OmegaComputerFate fate = omega_computer_whnf(machine, item.thunk);
        if (fate != OMEGA_COMPUTER_HALTS)
        {
            return fate;
        }
        if (out->count > (embed_word)OMEGA_COMPUTER_TOKENS_MAX)
        {
            return OMEGA_COMPUTER_GREW;
        }
        const OmegaComputerThunk thunk = machine->thunks[(embed_word)item.thunk];
        if (omega_computer_cells_left(machine) == 0)
        {
            return OMEGA_COMPUTER_GREW;
        }
        if (thunk.neutral == 0)
        {
            omega_computer_put(out, OMEGA_COMPUTER_LAMBDA);
            const int fresh = omega_computer_thunk(machine, 0, -1);
            machine->thunks[(embed_word)fresh].state = OMEGA_COMPUTER_EVALUATED;
            machine->thunks[(embed_word)fresh].neutral = 1;
            machine->thunks[(embed_word)fresh].value = item.depth;
            machine->thunks[(embed_word)fresh].value_cells = -1;
            const int environment =
                omega_computer_cell(machine->environments, &machine->environment_count, fresh, thunk.value_cells);
            omega_computer_work_pushed(
                machine, omega_computer_thunk(machine, machine->nodes[(embed_word)thunk.value].left, environment),
                item.depth + 1);
            continue;
        }
        machine->argument_count = 0u;
        for (int cell = thunk.value_cells; cell >= 0; cell = machine->spines[(embed_word)cell].next)
        {
            omega_computer_pushed(machine->arguments, &machine->argument_count,
                                  machine->spines[(embed_word)cell].thunk);
        }
        // the spine stores its last argument first
        for (embed_word at = 0u; at < machine->argument_count; at += 1u)
        {
            omega_computer_put(out, OMEGA_COMPUTER_APPLY);
        }
        omega_computer_put(out, item.depth - thunk.value);
        for (embed_word at = 0u; at < machine->argument_count; at += 1u)
        {
            omega_computer_work_pushed(machine, machine->arguments[at], item.depth);
        }
    }
    return OMEGA_COMPUTER_HALTS;
}

// The bits that one run of the lazy machine reads: U for each depth past the first, the program's code and its input
static char s_run_bits[OMEGA_COMPUTER_BITS_MAX];

// One run of the lazy machine: the program on its input bits `depth` machines deep, the direct run at depth 0
static OmegaComputerFate omega_computer_run(OmegaComputerMachine *machine, const OmegaComputerTerm *program,
                                            const char *input, embed_word input_count, unsigned int depth,
                                            const char *universal_code, embed_word universal_count,
                                            OmegaComputerTerm *normal)
{
    machine->node_count = machine->fixed_nodes;
    machine->thunk_count = 0u;
    machine->environment_count = 0u;
    machine->spine_count = 0u;
    machine->steps = 0ULL;
    int root = 0;
    if (depth == 0u)
    {
        embed_word at = 0u;
        const int function = omega_computer_compile(machine, program, &at);
        root = omega_computer_node(machine, OMEGA_COMPUTER_NODE_APPLY, function,
                                   omega_computer_list(machine, input, input_count));
    }
    else
    {
        OmegaComputerBits bits = {s_run_bits, 0u, EMBED_SIZEOF(s_run_bits)};
        for (unsigned int copy = 1u; copy < depth; copy += 1u)
        {
            omega_computer_bits_put(&bits, universal_code, universal_count);
        }
        omega_computer_code(program, &bits);
        omega_computer_bits_put(&bits, input, input_count);
        root = omega_computer_node(machine, OMEGA_COMPUTER_NODE_APPLY, machine->universal_node,
                                   omega_computer_list(machine, bits.bit, bits.count));
    }
    return omega_computer_normal(machine, omega_computer_thunk(machine, root, -1), normal);
}
