// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// identity.cu: the fields of the part's .ksc that the walks read, the stall and the registers. Also the cases
// that a question goes over, and the query record opened and closed.
#include "../../../../../../../includes/file_defs/kdm/kdm.h"
#include "../../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../../includes/file_defs/kernel_blob/forms_blob.h"
#include "../../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../../includes/file_defs/kernel_blob/writings_blob.h"
#include "../../../../../../../includes/file_defs/klq/query_trace.h"
#include "../../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "../../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../../includes/file_defs/krs/ruleset_flat.h"
#include "../../../../../../../includes/file_defs/krs/ruleset_reader.h"
#include "../../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/text/parsers/who.h"
#include "../../../interface/interface.h"
#include "../../gate/descent_placed.h"
#include "../../overseer/overseer.h"
#include "../../table_text.h"
#include "../../teacher/run_channel.h"
#include "../carrier_flow.h"
#include "../concept_product.h"
#include "../table_draw.h"
#include "../table_regexp.h"
#include "identity_internal.h"
#include "identity_settings.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "code_generator.h"
#include "embed_atomic.h"
#include "embed_turnstile.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "precepts.h"
#include "target_internal.h"
#include "word_web.h"

// the names a pair's put reads at max, and names in the order of their bytes, each once, as a std::set holds them
#define PAIR_NAMES_MAX (FORM_NAMES_MAX * 2u)

struct PairNames
{
    IdentityName name[PAIR_NAMES_MAX];
    unsigned int count;
};

// 1 where `names` holds the terminated `name`
static inline int pair_name_held(const PairNames *names, const char *name)
{
    for (unsigned int at = 0u; at < names->count; at += 1u)
    {
        if (identity_same(names->name[at].text, name))
        {
            return 1;
        }
    }
    return 0;
}

// the terminated `name` put into `names` in its order, where they do not hold it yet and hold fewer than PAIR_NAMES_MAX
static inline void pair_name_added(PairNames *names, const char *name)
{
    if (pair_name_held(names, name) || (names->count >= PAIR_NAMES_MAX))
    {
        return;
    }
    unsigned int at = names->count;
    while ((at > 0u) && (identity_order_text(names->name[at - 1u].text, name) > 0))
    {
        names->name[at] = names->name[at - 1u];
        at -= 1u;
    }
    (void)IDENTITY_SET_TEXT(names->name[at], name);
    names->count += 1u;
}

// what a link gives each of a form's parameters, by the parameter's name
struct PairGiven
{
    IdentityName name[FORM_NAMES_MAX];
    IdentityName value[FORM_NAMES_MAX];
    unsigned int count;
};

// the value `given` holds of the terminated `name`, or EMBED_NULL where it holds none
static inline const IdentityName *pair_given_of(const PairGiven *given, const char *name)
{
    for (unsigned int at = 0u; at < given->count; at += 1u)
    {
        if (identity_same(given->name[at].text, name))
        {
            return &given->value[at];
        }
    }
    return EMBED_NULL;
}

// the `length` bytes of `value` given to the terminated `name`, in place of what it gave the name before
static inline void pair_given_set(PairGiven *given, const char *name, const char *value, embed_word length)
{
    unsigned int at = 0u;
    while ((at < given->count) && !identity_same(given->name[at].text, name))
    {
        at += 1u;
    }
    if (at >= FORM_NAMES_MAX)
    {
        return;
    }
    if (at == given->count)
    {
        (void)IDENTITY_SET_TEXT(given->name[at], name);
        given->count += 1u;
    }
    (void)IDENTITY_SET(given->value[at], value, length);
}

struct PairWork;

// A link of a carrier a form goes in at, as the put reads it. It holds the pair's two forms, the first's
// parameters and text, and the parameters the second reads. Then it holds whether the two unify, and the
// parameters bound to literals. Then the values the forms write of their own, and the cases the pair goes over.
// Then the question and places the pair's thread uses, and the product so far. Then the carrier's chain and the
// link found in it.
//
// Then it holds the operands the link gives by name, the carrier's flow and the link's position, and the stand-in
// written there. Last come the question's address and the carrier's delta before the form. Then whether a lesson
// blocks the stand-in, and whether the form reads in a shape no link read before
struct PutLink
{
    const char *from;
    const char *to;
    const FormNames *from_names;
    const char *from_text;
    const PairNames *read_by_to;
    int unified;
    const FormBinding *fixed;
    const CarrierNumbers *qualifiers;
    const ConceptCased *pair_cased;
    RunQuestion *question;
    unsigned int *places;
    ConceptProduct *product;
    const char *chain;
    const FoundLink *found;
    const PairGiven *given;
    const CarrierChain *flow;
    long link_at;
    const char *link_address;
    const char *located;
    const char *address;
    long delta;
    int are_in_blocked;
    int shape_new;
    // the put beneath its query in the log and the product queried at the link (identity.cu). 1 where a put added
    // a row that came back one way
    int logged(PairWork *work) const;
};

// The work of one pair pass. The host's answers to the carriers' cases, the ruleset, the path of the part's machine
// file, and the carriers. Then the seed the order of the links of one magnitude draws from. Then the bridge's text,
// its lines and its keys, the schema's forms in its order. Last, the values of the cases, and the counts of
// conferences convened, lessons taught and queries put
struct PairWork
{
    HostAnswers host;
    const Ruleset *sass;
    const char *machine;
    Carriers carriers;
    unsigned long seed;
    char *bridge_text;
    CarrierPiece *bridge;
    unsigned long long bridge_count;
    CarrierPiece *keys;
    unsigned long long key_count;
    ConceptCased cased;
    unsigned int conferences;
    unsigned int lessons_taught;
    unsigned long long queries;
    // every choice a put makes at a link, written to the log as `choice <flags> <link>` (identity.cu)
    void chosen(const char *const *names, unsigned int count, const char *link) const;
    void chose(const char *name, const char *link) const;
    // the conference a refused put calls (identity.cu): the overseer's guidance, OVERSEER_HANDS_OFF where no party
    // called a conference of `statement`
    unsigned int conferred(const char *from, const char *to, const char *statement, const char *located,
                           const char *carrier_name, unsigned int scratch, const RunQuestion *question,
                           const char *closed_here, const char *link_address);
    // `from` was in for by `to` at each of its links in each carrier (identity.cu): 1 with its verdict, 0 where the
    // part answered none
    int put(const char *from, const char *to, PairVerdict *verdict);
    // the lower witness of a pair whose puts queried nothing (identity.cu). 1 with the verdict where the part
    // answered both forms at a link of a third, 0 otherwise
    int witness_lower(const char *first, const char *second, PairVerdict *verdict);
};

// the address of a link: its chain and sixteen times its line in hex, four digits at the fewest, into `address`
static inline void link_address_written(const char *chain, long link_at, char *address, embed_word capacity)
{
    VerbaLinea line = mmgr_line_over(address, capacity);
    mmgr_line_put(&line, chain);
    mmgr_line_put(&line, ":");
    // a carrier's lines are far below 2^28
    mmgr_line_hex(&line, 16u * (unsigned int)link_at, 4u);
    (void)mmgr_line_finish(&line);
}

// 1 where `after` names the register `written` again, a register's name not followed by a digit
static inline int register_named_after(CarrierPiece after, CarrierPiece written)
{
    PlatformText source;
    identity_text_begun(&source);
    mmgr_line_put(&source.line, "(^|[^A-Za-z0-9_])");
    (void)mmgr_line_put_n(&source.line, written.text, written.length);
    mmgr_line_put(&source.line, "([^0-9]|$)");
    TablePattern pattern;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pattern, .bytes = EMBED_SIZEOF(pattern), .val = 0);
    const int read = table_pattern_read(&pattern, platform_text_bytes(&source), PLATFORM_TIER_TEMPORARY);
    TableMatch match;
    const int found = read && table_search(&pattern, after.text, after.length, &match);
    if (read)
    {
        table_pattern_ended(&pattern);
    }
    platform_text_ended(&source);
    return found;
}

// 1 where the shapes a put read so far, each terminated in `shapes`, hold the `length` bytes of `shape`
static inline int shape_held(PlatformText *shapes, const char *shape, embed_word length)
{
    const unsigned long long size = platform_text_size(shapes);
    const char *const bytes = platform_text_bytes(shapes);
    for (unsigned long long at = 0ULL; (bytes != EMBED_NULL) && (at < size);)
    {
        const embed_word own =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = &bytes[at], .cap = (embed_word)(size - at));
        if ((own == length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &bytes[at], .other = shape, .bytes = length) == 0))
        {
            return 1;
        }
        at += own + 1ULL;
    }
    return 0;
}

// the shape at `shape` put after the shapes `shapes` holds, terminated, where they do not hold it yet: 1 where it was
// new
static inline int shape_added(PlatformText *shapes, PlatformText *shape)
{
    const unsigned long long size = platform_text_size(shape);
    const char *const bytes = platform_text_bytes(shape);
    if (shape_held(shapes, (bytes != EMBED_NULL) ? bytes : "", (embed_word)size))
    {
        return 0;
    }
    identity_text_put(shapes, shape);
    mmgr_line_ch(&shapes->line, '\0');
    return 1;
}

// the register a found text writes: its part before the first `.`
static inline CarrierPiece register_of(CarrierPiece written)
{
    const char *const dot =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = written.text, .cap = written.length, .byte = '.');
    // the dot lies within the text
    const CarrierPiece base = {written.text, (dot != EMBED_NULL) ? (embed_word)(dot - written.text) : written.length};
    return base;
}

// each pair's question and places, stored with the pair and reached from its own thread, since a pair waits on its
// round with both
static thread_local RunQuestion *t_question = EMBED_NULL;

static thread_local unsigned int *t_places = EMBED_NULL;

// ksc_answers_written, the who the code that calls it
#define ksc_answers_write(ksc_, queried_, rows_, count_)                                                               \
    ksc_answers_written((ksc_), (queried_), (rows_), (count_), WHO_HERE)

// The round. Each pair put in a thread of its own runs while it is its turn, one at a time in the order of the bridge.
// It runs until it queries or its put ends. Every query a pair passes over waits for the round. Once every pair left
// queried, the round's queries go together: the mundane in one process, each dangerous one in a process of its own.
// No query waits on another query of the same round, since a pair queries its next only once the part answers its last
static embed_atomic_word s_turn = EMBED_ATOMIC_INIT(0u);

// the turn: the pair that runs, or -1 for the thread that carries the queries
static inline int identity_turn(void)
{
    const EmbedAtomicWordLoadCfg load = {&s_turn};
    // the turn holds a pair's index plus one, far below 2^31
    return (int)embed_atomic_word_load(&load) - 1;
}

// the turn given to `turn`, and every thread that waits woken
static inline void identity_turn_given(int turn)
{
    // a pair's index, or -1, plus one is at 0 or above
    const EmbedAtomicWordStoreCfg store = {&s_turn, (embed_atomic_word_value)(turn + 1)};
    embed_atomic_word_store(&store);
    const EmbedWordWakeCfg wake = {&s_turn};
    embed_word_wake(&wake);
}

// the wait until the turn is `turn`
static inline void identity_turn_awaited(int turn)
{
    // a pair's index, or -1, plus one is at 0 or above
    const embed_atomic_word_value wanted = (embed_atomic_word_value)(turn + 1);
    for (;;)
    {
        const EmbedAtomicWordLoadCfg load = {&s_turn};
        const embed_atomic_word_value seen = embed_atomic_word_load(&load);
        if (seen == wanted)
        {
            return;
        }
        const EmbedWordWaitCfg wait = {&s_turn, seen, EMBED_WAIT_INFINITE};
        (void)embed_word_wait(&wait);
    }
}
// The cases a pair's product goes over where the cases a question contains leave it short of whole. Each of the
// three operands goes through the values of every case and the `count` values at `qualifiers`, the values the
// pair's forms write of their own. The cases are every combination of them, cut into runs the run channel carries.
// The run `run` of them goes into `question`, and the answer is the count of runs. The host computes none of them,
// and a product requires nothing of the host
static unsigned int whole_cases(RunQuestion *question, const unsigned long long *qualifiers, unsigned long long count,
                                unsigned int run);
// a 64-bit FNV-1a hash of `size` bytes at `bytes`, carried on from `hash`
static unsigned long long record_hash(const void *bytes, embed_word size, unsigned long long hash);
// The .ksc rewritten by `who`, with `rows` in place of every row of the run channel it recorded for a question.
// Each such question begins with the words `queried`, whatever came back. The rows go after its last row of the
// run channel, with its counts of the run channel taken again (ksc_rows_replaced_traced_by). Every row let go
// that no row put gives again goes in the part's .krf beside it (krf.h). 1, or 0 where the write of the .ksc
// failed
static int ksc_answers_written(const char *ksc, const char *queried, const char *const *rows, unsigned int count,
                               Who who);

// the .ksc rewritten by `who` as ksc_answers_written rewrites it, with the one row `row`
static inline int ksc_answer_written(const char *ksc, const char *queried, const char *row, Who who)
{
    const char *const rows[1] = {row};
    return ksc_answers_written(ksc, queried, rows, 1u, who);
}

// the carriers of the chains in `engine` the host computes, by `host`, into `carriers`, which carriers_ended gives
// back. 1, or 0 where the pool cannot meet a cell
static int carriers_read(const char *engine, const HostAnswers *host, Carriers *carriers);
// The scratch a form written into a chain takes, each register as the ruleset writes its bank. It takes
// registers past the `reserved` the chain names, an even one first so that a wide's pair lies aligned. It takes
// the next each time the writing requires. Predicate 5 is the scratch predicate, which no chain of ours names
static RulesetNamedScratch scratch_past(ScratchPast *past);
// the names of form `form`'s parameters in the order the ruleset's own line for it gives them, into `names`, which it
// replaces. None where it gives no line for the form
static void ruleset_parameter_names(const Ruleset *rules, const char *form, FormNames *names);
// The links the form `text`, each parameter a marker, is at in every carrier of `carriers`, put after those of
// `found_links`, a PlatformArray of FoundLink. The least vector goes first, and those of one vector go in an order
// drawn from `seed` and `drawn_for`. Each marker's group in the pattern that finds its lines goes into `group`
static void links_of(const Carriers *carriers, unsigned long seed, const char *text, FormGroups *group,
                     const char *drawn_for, PlatformArray *found_links);

// What the texts of a pair's two forms, as `sass` writes them, show of it before any query, each word after a
// space. First the structure. One form the other with a parameter bound, both forms that read what the launch
// gives, or two operations that are one thing written twice. Then the categories the texts read the pair into.
// Both forms are comparisons, every condition tested an equality or some an order. Either form is an operation at
// any width.
//
// Every instruction of one gives one value with its first two sources either way round. Or either form is a word
// that does a thing and computes no value. Last, either form reads where its lane sits,
// works a wide value in pieces, decides which form runs next, or contains no instruction
static PairCategories pair_categories(const Ruleset *sass, const char *first, const char *second);

// the verdicts of a pair put both ways round, `one_way` then `other_way`: the first that closes it, and otherwise open
// with the cases alike over both
static PairVerdict pair_verdicts_joined(const char *one_way, const char *other_way);
// A pair the cross read, a row of the run's table of pairs (pairs.oracle.tsv). The row holds its two forms'
// texts, closed or open, and its count of cases alike where it is open. Then the text of the case that closed it
// where it closed, the hash of what its put reads where `read` is 1, and its verdict's text
static void pair_row_passed(const char *first, const char *second, int read, unsigned long long reads,
                            const char *verdict);

// the arrangement of the one node `precept` over `left` and `right`, written as arrangement_written writes it onto
// `out`: 1, or 0 and nothing put
static int node_written(const Ruleset *sass, unsigned char precept, unsigned char left, unsigned char right,
                        const char *const *operands, unsigned int count, const char *ones, const char *to,
                        unsigned int next, PlatformText *out);
// The link the arrangements of an operator go at, its `own_count` rows of `rows` at the places `own`. It is the first
// of the links of the word of the web they produce (word_produced), in the order the pair puts links. A later link
// reads its result, it carries the cases, and its operands and result are registers. Its chain names its registers,
// and its chain takes the clock read in its place. 1; 0 with `link->word` EMBED_NULL where they produce no word the
// ruleset writes with two reads, and 0 where no link is such. The caller gives `link->clock_cut` back either way
static int operator_link(const Ruleset *sass, const Carriers *carriers, unsigned long seed, const char *operator_name,
                         const CostRows *rows, const unsigned long long *own, unsigned long long own_count,
                         OperatorLink *link);
// the end of the run of one operator's rows in the rows' order by operator that begins at `at`
static unsigned long long operator_end(const CostRows *rows, unsigned long long at);

static void query_log_passed(QueryLog *log);
static void query_logs_opened(void);
static void query_log_flushed(QueryLog *log);
// a question's identity written as the query record's text form writes it, for a person to read, into `text`
static void question_identity(const RunQuestion *question, char *text, embed_word capacity);
static void queries_answered(const CarriedQueries *carried);
static void queries_carried(RunQuestion *const *questions, const int *dangerous, unsigned int count);

static QueryRecords s_identity_record;

static char s_record_ksc[PLATFORM_PATH_BYTES];

// The part's query record, its .kqr beside its .ksc and of the same stem, stored in memory for the run. It holds every
// untimed query a cycle put and what came back, by the question's identity. It holds every timed query as a sample of
// its own, and the paths the last cycle read off them.
//
// Whatever queries an untimed query again, in this cycle or a later one, gets its answer from it, and the part answers
// once. The run queries again a query that timed out, until an answer resolves it. The record censors a query the gate
// censored or the part answered illegal, timed or not, every time after. No process carries it, and the part's answer
// stays as it gave it.
//
// The run reads it where it reads R, and writes it back where it writes R. Its path is empty where it does not read,
// so that nothing writes over a record no mode read. What a cycle puts goes in the record's order by its cycle and
// mode, its seed and its rounds (kqr_mark). Each mark goes before the first new query or sample that follows it, and
// nowhere where none follows. A cycle the record answers whole adds no line to it
static KqrRecord s_query_record;

// the flags of the trace's choices, read from their table (includes/file_defs/klq/query_trace.tsv) when the pair
// mode opens
static QueryTrace s_query_trace;

// The trace of every query, in the query's .qry (qry_member.h). The query's number, the code's size, the registers, the
// shape and the launches it goes with, and its count of cases. Then what came back: alike, apart with the first case
// apart and both answers, the carrier's refusal, or nothing. EMBED_NULL where the run traces nothing
static thread_local QueryLog *s_trace_log = EMBED_NULL;

// The log, in the query's .qry beside the trace, that orior_klq_decoder reads. It writes the cases as `cases
// <case>...`, again where a query goes over other cases. It writes each query as `query <number>` and what came back
// of every case in the order of the cases: `=` alike, `x` apart and `-` where the host gives no bracket. It writes
// `recorded` or `refused` where the part answered it nothing here. A mode writes what it put after the query.
//
// It writes every choice a pair's put makes at a link as `choice <flags> <link>`. The flags of the trace's table ORed
// into one word, and `-` for the link where the choice is the put's own (`includes/file_defs/klq/query_trace.tsv`).
// EMBED_NULL where the run traces nothing. The two below are the trace and the log of the thread that carries the
// queries. A pair put in a thread of its own writes its trace and its log into logs of its own. Each passes whole once
// the pair's put ends, so that every put is in one piece
static thread_local QueryLog *s_query_log = EMBED_NULL;

static QueryLog s_trace_whole = {"trace"};

static QueryLog s_log_whole = {"log"};

// the index of the pair this thread puts, and -1 on the thread that carries the queries. Then 1 where the stand-in the
// pair puts now is dangerous
static thread_local int t_pair = -1;

static thread_local int t_dangerous = 0;

// the run the trace and the log pass to, EMBED_NULL while the run traces nothing
static QryShared *s_query_run = EMBED_NULL;

// the host's place of the first case the last query answered apart at, from the part or from the record
static thread_local unsigned int s_apart_at = 0xffffffffu;

// each pair's queries of the round, a PlatformArray of CarriedQueries, one a pair
static PlatformArray s_round_queries;

// what the rounds queried: the queries passed over, those answered from what the record stored, and the processes that
// carried the rest
static unsigned long long s_round_passed = 0ULL;

static unsigned long long s_round_recalled = 0ULL;

static unsigned long long s_round_processes = 0ULL;

// on a pair's thread: 1 where a conference turned its put the other way round. Then 1 while its put is the other way
// round already or a witness. A conference then rules the relation waits and turns nothing again (overseer.h)
static thread_local int t_turned = 0;

static thread_local int t_other_way = 0;

unsigned long long stall_bits(const IdentityCode *code, unsigned long long index, StallField field)
{
    const unsigned char *const bytes = (const unsigned char *)code->cell;
    unsigned long long value = 0ULL;
    for (unsigned int bit = 0u; bit < field.bits; bit += 1u)
    {
        const unsigned int at = field.first + bit;
        value |= (unsigned long long)((bytes[(index * 16ULL) + (at / 8u)] >> (at % 8u)) & 1u) << bit;
    }
    return value;
}

void stall_bits_write(IdentityCode *code, unsigned long long index, StallField field, unsigned long long value)
{
    unsigned char *const bytes = (unsigned char *)code->cell;
    for (unsigned int bit = 0u; bit < field.bits; bit += 1u)
    {
        const unsigned int at = field.first + bit;
        unsigned char *const byte = &bytes[(index * 16ULL) + (at / 8u)];
        const unsigned char mask = (unsigned char)(1u << (at % 8u));
        *byte = (unsigned char)(((value >> bit) & 1ULL) ? (*byte | mask) : (*byte & ~mask));
    }
}

// the `length` bytes of `name` put into `registers` in the order of their names, where it does not hold them yet
static void stall_register_added(StallRegisters *registers, const char *name, embed_word length)
{
    LinkRegister added;
    if (!IDENTITY_SET(added, name, length) || stall_register_held(registers, added.text) ||
        (registers->count >= STALL_REGISTERS_MAX))
    {
        return;
    }
    unsigned int at = registers->count;
    while ((at > 0u) && (identity_order_text(registers->name[at - 1u].text, added.text) > 0))
    {
        registers->name[at] = registers->name[at - 1u];
        at -= 1u;
    }
    registers->name[at] = added;
    registers->count += 1u;
}

// the registers an operand names put into `named`, a pair read whole where the link writes it .64, as it writes a wide
// destination
static void stall_registers(CarrierPiece operand, int wide, StallRegisters *named)
{
    static TablePatternOnce s_named;
    const int pair = wide || (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = operand.text, .cap = operand.length,
                                         .other = ".64", .other_cap = operand.length, .ci = EMBED_FALSE) != EMBED_NULL);
    TableWalk walk;
    table_walk_begun(&walk, table_once(&s_named, "\\b(R|P|UR)([0-9]+)\\b", 0), operand.text, operand.length);
    while (table_walk_next(&walk))
    {
        embed_word length = 0u;
        const char *const whole = table_walk_group(&walk, 0u, &length);
        stall_register_added(named, whole, length);
        if (pair)
        {
            embed_word type_length = 0u;
            const char *const type = table_walk_group(&walk, 1u, &type_length);
            embed_word digits_length = 0u;
            const char *const digits = table_walk_group(&walk, 2u, &digits_length);
            char number[32] = {0};
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = digits,
                       .bytes = (digits_length < 31u) ? digits_length : 31u);
            char next[48];
            VerbaLinea next_line = mmgr_line_over(next, EMBED_SIZEOF(next));
            (void)mmgr_line_put_n(&next_line, type, type_length);
            mmgr_line_decimal(
                &next_line,
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = number, .end = EMBED_NULL, .base = 10) + 1ULL,
                1u);
            const embed_word next_length = mmgr_line_finish(&next_line);
            stall_register_added(named, next, next_length);
        }
    }
    table_walk_ended(&walk);
}

void stall_operation(const Link *link, StallOperands *operands)
{
    CarrierPiece text = carrier_piece_of(link->exact.text);
    if ((text.length != 0u) && (text.text[0] == '@'))
    {
        text = trimmed(carrier_after(text, carrier_space_at(text)));
    }
    const embed_word space = carrier_space_at(text);
    operands->count = 0u;
    if (space != text.length)
    {
        embed_word cut = 0u;
        CarrierPiece piece;
        const CarrierPiece rest = carrier_after(text, space);
        while (carrier_piece_next(rest, ',', &cut, &piece) && (operands->count < STALL_OPERANDS_MAX))
        {
            const CarrierPiece each = trimmed(piece);
            (void)IDENTITY_SET(operands->operand[operands->count], each.text, each.length);
            operands->count += 1u;
        }
    }
    (void)IDENTITY_SET(operands->operation, text.text, space);
}

void stall_written(const Link *link, StallRegisters *written)
{
    written->count = 0u;
    StallOperands operands;
    stall_operation(link, &operands);
    if (operands.count != 0u)
    {
        const char *const first = operands.operand[0].text;
        if (!identity_has(first, "[") && !identity_same(first, "PT") && !identity_same(first, "RZ"))
        {
            const char *const operation = operands.operation.text;
            const int wide = identity_has(operation, ".WIDE") || identity_has(operation, ".64");
            stall_registers(carrier_piece_of(first), wide, written);
        }
    }
}

void stall_read(const Link *link, StallRegisters *read)
{
    read->count = 0u;
    StallOperands operands;
    stall_operation(link, &operands);
    const int wide = identity_has(operands.operation.text, ".64");
    if (link->exact.text[0] == '@')
    {
        const CarrierPiece exact = carrier_piece_of(link->exact.text);
        const CarrierPiece guard = {exact.text, carrier_space_at(exact)};
        stall_registers(guard, 0, read);
    }
    StallRegisters written;
    stall_written(link, &written);
    const unsigned int first = (written.count == 0u) ? 0u : 1u;
    for (unsigned int at = first; at < operands.count; at += 1u)
    {
        const CarrierPiece each = carrier_piece_of(operands.operand[at].text);
        const int data = wide && (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = each.text, .cap = each.length,
                                             .byte = '[') == EMBED_NULL);
        stall_registers(each, data, read);
    }
}

void stall_fields(const char *ksc, StallFields *fields)
{
    fields->field = EMBED_NULL;
    fields->count = 0ULL;
    KscFile file = {};
    ksc_read(&file, ksc);
    // The fields last past this call, until their caller ends them: the persistent tier
    fields->field =
        (file.lines != 0u)
            ? (StallFieldNamed *)platform_cell_cleared(file.lines, EMBED_SIZEOF(StallFieldNamed),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
            : EMBED_NULL;
    KfileLinesWalk walk = {};
    for (unsigned int at = 0u; (fields->field != EMBED_NULL) && (at < file.lines); at += 1u)
    {
        StallFieldNamed *const named = &fields->field[fields->count];
        named->field.first = 0u;
        named->field.bits = 0u;
        if (ksc_field_read(kfile_lines_line(&file, &walk, at), named->name.text, EMBED_SIZEOF(named->name.text),
                           &named->field.first, &named->field.bits))
        {
            fields->count += 1ULL;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&file);
    // the fields by name, a name the .ksc gives twice at its last field
    if ((fields->field != EMBED_NULL) &&
        !identity_sorted(fields->field, fields->count, [](const StallFieldNamed &one, const StallFieldNamed &other) {
            return identity_order_text(one.name.text, other.name.text) < 0;
        }))
    {
        stall_fields_ended(fields);
        return;
    }
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < fields->count; at += 1ULL)
    {
        if ((retained != 0ULL) && identity_same(fields->field[retained - 1ULL].name.text, fields->field[at].name.text))
        {
            fields->field[retained - 1ULL] = fields->field[at];
            continue;
        }
        fields->field[retained] = fields->field[at];
        retained += 1ULL;
    }
    fields->count = retained;
}

static unsigned int whole_cases(RunQuestion *question, const unsigned long long *qualifiers, unsigned long long count,
                                unsigned int run)
{
    unsigned long long *const values =
        (unsigned long long *)platform_cell_taken((IDENTITY_VALUES + count) * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (values == EMBED_NULL)
    {
        question->cases = 0u;
        return 0u;
    }
    unsigned long long each = 0ULL;
    for (unsigned int at = 0u; at < IDENTITY_VALUES; at += 1u)
    {
        values[each] = s_values[at];
        each += 1ULL;
    }
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        int held = 0;
        for (unsigned long long value = 0ULL; value < each; value += 1ULL)
        {
            held |= (values[value] == qualifiers[at]) ? 1 : 0;
        }
        if (held == 0)
        {
            values[each] = qualifiers[at];
            each += 1ULL;
        }
    }
    const unsigned long long cases = each * each * each;
    const unsigned long long first = (unsigned long long)run * RUN_CASES_MAX;
    const unsigned long long left_over = (cases > first) ? (cases - first) : 0ULL;
    // the cases of one run are at max RUN_CASES_MAX, which an unsigned int counts
    question->cases = (unsigned int)((left_over < RUN_CASES_MAX) ? left_over : RUN_CASES_MAX);
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        const unsigned long long at = first + place;
        const unsigned long long left = values[(at / (each * each)) % each];
        const unsigned long long right = values[(at / each) % each];
        const unsigned long long third = values[at % each];
        // each value goes as its low word and its high word
        const unsigned int words[RUN_IN_WORDS] = {(unsigned int)(left & 0xffffffffULL),
                                                  (unsigned int)(left >> 32u),
                                                  (unsigned int)(right & 0xffffffffULL),
                                                  (unsigned int)(right >> 32u),
                                                  (unsigned int)(third & 0xffffffffULL),
                                                  (unsigned int)(third >> 32u),
                                                  0u,
                                                  0u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = question->word[place], .src = words, .bytes = EMBED_SIZEOF(words));
    }
    platform_cell_released(values, platform_place_g_program_owner);
    // the runs of the cases are far below 2^32
    return (unsigned int)((cases + RUN_CASES_MAX - 1u) / RUN_CASES_MAX);
}

void stall_cases(RunQuestion *question, unsigned int *places)
{
    const unsigned int count = (IDENTITY_CASES < RUN_CASES_MAX) ? IDENTITY_CASES : RUN_CASES_MAX;
    question->cases = count;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        // a place below the count of the host's cases, which an unsigned int counts
        const unsigned int at = (unsigned int)(((unsigned long long)place * IDENTITY_CASES) / count);
        const unsigned long long left = s_values[(at / IDENTITY_VALUES) % IDENTITY_VALUES];
        const unsigned long long right = s_values[at % IDENTITY_VALUES];
        // each value goes as its low word and its high word
        const unsigned int words[RUN_IN_WORDS] = {(unsigned int)(left & 0xffffffffULL),
                                                  (unsigned int)(left >> 32u),
                                                  (unsigned int)(right & 0xffffffffULL),
                                                  (unsigned int)(right >> 32u),
                                                  (unsigned int)(at / (IDENTITY_VALUES * IDENTITY_VALUES)),
                                                  0u,
                                                  0u,
                                                  0u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = question->word[place], .src = words, .bytes = EMBED_SIZEOF(words));
        places[place] = at;
    }
}

static unsigned long long record_hash(const void *bytes, embed_word size, unsigned long long hash)
{
    const unsigned char *const at = (const unsigned char *)bytes;
    for (embed_word place = 0u; place < size; place += 1u)
    {
        hash = (hash ^ at[place]) * 0x100000001b3ULL;
    }
    return hash;
}

static char s_query_record_path[PLATFORM_PATH_BYTES];

// the bytes of one row of the record as the .ksc writes it, its terminator among them
#define RECORD_ROW_BYTES (RECORD_KEY_BYTES + RECORD_ANSWER_BYTES + RECORD_REFUSAL_BYTES + 32u)

struct RecordRow
{
    char text[RECORD_ROW_BYTES];
};

// The `*count` queries at `records` ordered by key, each once, as the .ksc writes them. The count kept goes into
// `*count`. 1, or 0 where the pool cannot meet the sort
static int records_settled(QueryRecorded *records, unsigned long long *count)
{
    if (!identity_sorted(records, *count, [](const QueryRecorded &one, const QueryRecorded &other) {
            return identity_order_text(one.key, other.key) < 0;
        }))
    {
        return 0;
    }
    // a key given twice keeps its last
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < *count; at += 1ULL)
    {
        if ((retained != 0ULL) && identity_same(records[retained - 1ULL].key, records[at].key))
        {
            records[retained - 1ULL] = records[at];
            continue;
        }
        records[retained] = records[at];
        retained += 1ULL;
    }
    *count = retained;
    return 1;
}

// the cells of `record` given back, and the record empty
static void query_records_ended(QueryRecords *record)
{
    platform_array_ended(&record->stored);
    platform_cell_released(record->records, platform_place_g_program_owner);
    record->records = EMBED_NULL;
    record->sorted = 0ULL;
}

void record_close(void)
{
    if (s_record_ksc[0] == '\0')
    {
        return;
    }
    // the rows of the .ksc and the queries stored after them, in one cell that ends with this call
    const unsigned long long sorted = s_identity_record.sorted;
    const unsigned long long stored = s_identity_record.stored.count;
    unsigned long long count = sorted + stored;
    QueryRecorded *const records =
        (QueryRecorded *)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(QueryRecorded),
                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((records != EMBED_NULL) && (sorted != 0ULL))
    {
        // the rows are at max the pool's bytes, which an embed_word counts
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = records, .src = s_identity_record.records,
                   .bytes = (embed_word)(sorted * EMBED_SIZEOF(QueryRecorded)));
    }
    const int settled =
        (records != EMBED_NULL) &&
        ((stored == 0ULL) || platform_movable_read(s_identity_record.stored.movable, 0ULL, &records[sorted],
                                                   stored * EMBED_SIZEOF(QueryRecorded))) &&
        records_settled(records, &count);
    RecordRow *const rows =
        settled ? (RecordRow *)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(RecordRow),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                : EMBED_NULL;
    const char **const texts =
        (rows != EMBED_NULL)
            ? (const char **)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(const char *),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    for (unsigned long long at = 0ULL; (texts != EMBED_NULL) && (at < count); at += 1ULL)
    {
        const QueryRecorded *const recorded = &records[at];
        VerbaLinea row = mmgr_line_over(rows[at].text, EMBED_SIZEOF(rows[at].text));
        mmgr_line_put(&row, "run ");
        mmgr_line_put(&row, recorded->answer);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, recorded->word, 8u);
        mmgr_line_put(&row, " query ");
        mmgr_line_put(&row, recorded->key);
        if (recorded->refusal[0] != '\0')
        {
            mmgr_line_ch(&row, ' ');
            mmgr_line_put(&row, recorded->refusal);
        }
        (void)mmgr_line_finish(&row);
        texts[at] = rows[at].text;
    }
    // the rows of a record are far below 2^32
    if ((texts == EMBED_NULL) || !ksc_answers_write(s_record_ksc, "query", texts, (unsigned int)count))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the record could not be written to ");
        mmgr_line_put(output_line, s_record_ksc);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(texts, platform_place_g_program_owner);
    platform_cell_released(rows, platform_place_g_program_owner);
    platform_cell_released(records, platform_place_g_program_owner);
    query_records_ended(&s_identity_record);
    s_record_ksc[0] = '\0';
    if ((s_query_record_path[0] != '\0') && !kqr_write(&s_query_record, s_query_record_path))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, s_query_record_path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    s_query_record_path[0] = '\0';
}

// the bytes that the extraction of a stream takes as spaces
#define RECORD_SPACES " \t\n\r\v\f"

// a place past the spaces of `text` from `at`, as the extraction of a stream skips them
static embed_word record_spaces_past(const char *text, embed_word at)
{
    return at + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = RECORD_SPACES);
}

// The run rows of the .ksc at `ksc` that record a query, into the record, ordered by key. A key the .ksc gives twice
// keeps its last row
static void records_read(const char *ksc)
{
    query_records_ended(&s_identity_record);
    platform_array_begun(&s_identity_record.stored, EMBED_SIZEOF(QueryRecorded), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
    KscFile ksc_file = {};
    static KscRow s_row;
    ksc_read(&ksc_file, ksc);
    // The cell taken once at the count of the .ksc's lines, each row a query at max. It lasts until the close of the
    // record, past this call: the persistent tier
    QueryRecorded *const records = (QueryRecorded *)platform_cell_cleared(
        (ksc_file.lines != 0u) ? ksc_file.lines : 1u, EMBED_SIZEOF(QueryRecorded), platform_place_g_program_owner,
        PLATFORM_TIER_PERSISTENT);
    s_identity_record.records = records;
    if (records == EMBED_NULL)
    {
        ksc_free(&ksc_file);
        identity_path_said(ksc, ": the pool cannot meet its record");
        return;
    }
    unsigned long long count = 0ULL;
    KfileLinesWalk walk = {};
    for (unsigned int at = 0u; at < ksc_file.lines; at += 1u)
    {
        if (!ksc_row_read(kfile_lines_line(&ksc_file, &walk, at), "run", &s_row) ||
            (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "query ", .ci = EMBED_FALSE)))
        {
            continue;
        }
        // The key is the first six words after `query `, one space apart, as a stream's extraction reads them. The
        // refusal is the rest, one space at its start taken off, and nothing where fewer than six words are there
        const char *const words = s_row.question + 6;
        QueryRecorded *const retained = &records[count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = retained, .bytes = EMBED_SIZEOF(*retained), .val = 0);
        VerbaLinea key_line = mmgr_line_over(retained->key, EMBED_SIZEOF(retained->key));
        embed_word place = 0u;
        unsigned int read = 0u;
        for (; read < 6u; read += 1u)
        {
            place = record_spaces_past(words, place);
            if (words[place] == '\0')
            {
                break;
            }
            const embed_word word_first = place;
            place += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &words[place],
                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = RECORD_SPACES);
            if (read != 0u)
            {
                mmgr_line_ch(&key_line, ' ');
            }
            (void)mmgr_line_put_n(&key_line, &words[word_first], place - word_first);
        }
        (void)mmgr_line_finish(&key_line);
        const char *refusal = (read == 6u) ? &words[place] : "";
        refusal = (refusal[0] == ' ') ? (refusal + 1) : refusal;
        // the refusal ends at a line's end, as std::getline ends it
        const char *const refusal_end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = refusal, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
        const embed_word refusal_length =
            (refusal_end != EMBED_NULL)
                ? (embed_word)(refusal_end - refusal)
                : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = refusal, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        (void)identity_name_set(retained->answer, EMBED_SIZEOF(retained->answer), s_row.answer,
                                PLATFORM_TEXT_TO_TERMINATOR);
        // the word is the host's place of the first case apart, at max eight hex digits
        retained->word = (unsigned int)s_row.value;
        (void)identity_name_set(retained->refusal, EMBED_SIZEOF(retained->refusal), refusal, refusal_length);
        count += 1ULL;
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&ksc_file);
    if (!records_settled(records, &count))
    {
        count = 0ULL;
        identity_path_said(ksc, ": the pool cannot meet the order of its record");
    }
    s_identity_record.sorted = count;
}

void record_open(const char *ksc, const char *mode)
{
    (void)identity_name_set(s_record_ksc, EMBED_SIZEOF(s_record_ksc), ksc, PLATFORM_TEXT_TO_TERMINATOR);
    // how far a container's code reaches, for a register refusal the cross gives the channel (run_channel.h)
    if (!run_channel_registers_past(ksc))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, ksc);
        mmgr_line_put(output_line,
                      " contains no answer of how far a container's code reaches: a register refusal stays refused");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    records_read(ksc);
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = ksc, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = ksc, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const last = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
    const char *const stem = (last != EMBED_NULL) ? (last + 1) : ksc;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = ksc, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const char *const end =
        (dot != EMBED_NULL)
            ? dot
            : (ksc + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ksc, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    VerbaLinea path_line = mmgr_line_over(s_query_record_path, EMBED_SIZEOF(s_query_record_path));
    // the dot lies at or past the path's start
    (void)mmgr_line_put_n(&path_line, ksc, (embed_word)(end - ksc));
    mmgr_line_put(&path_line, ".kqr");
    (void)mmgr_line_finish(&path_line);
    char classified[PLATFORM_PATH_BYTES];
    VerbaLinea classified_line = mmgr_line_over(classified, EMBED_SIZEOF(classified));
    // the stem runs from past the last folder to the dot, and to the end where the dot lies in a folder before it
    const char *const stem_end =
        (end >= stem) ? end
                      : (ksc + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ksc, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    (void)mmgr_line_put_n(&classified_line, stem, (embed_word)(stem_end - stem));
    (void)mmgr_line_finish(&classified_line);
    char error[1280];
    if (!kqr_read(&s_query_record, s_query_record_path, classified, error, EMBED_SIZEOF(error)))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, error);
        mmgr_line_put(output_line, ": the query record is not read, and nothing is written to it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        s_query_record_path[0] = '\0';
    }
    else
    {
        // the record a view of the run's table of queries, written as its rows put it together
        kqr_tabled(&s_query_record, qry_member_run(), s_query_record_path);
    }
    kqr_mark(&s_query_record, KQR_CYCLE_RECORD, mode);
    static int s_registered = 0;
    if (s_registered == 0)
    {
        (void)platform_at_close(record_close);
        s_registered = 1;
    }
}

// The queue of the stick's manifest read against the record. Also the text identity that each side of a slice
// goes through.

// the next line of a file read in binary from `*at` into `line`, a carriage return at its end taken off
static int queue_line_next(CarrierPiece text, embed_word *at, CarrierPiece *line)
{
    if (!carrier_piece_next(text, '\n', at, line))
    {
        return 0;
    }
    if ((line->length != 0u) && (line->text[line->length - 1u] == '\r'))
    {
        line->length -= 1u;
    }
    return 1;
}

// 1 where the piece begins with the terminated `head`
static int piece_starts(CarrierPiece piece, const char *head)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = head, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (piece.length >= length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = piece.text, .other = head, .bytes = length) == 0);
}

// one category's entries counted by what came of them
struct QueueCounts
{
    unsigned int questions;
    unsigned int written;
    unsigned int gated;
    unsigned int alike;
    unsigned int one;
    unsigned int zero;
    unsigned int gray;
};

// a row of P12's table: the category's name, then its counts
static void queue_row_said(const char *category, const QueueCounts *row)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "| ");
    mmgr_line_put(output_line, category);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->questions, 1u);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->written, 1u);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->gated, 1u);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->alike, 1u);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->one, 1u);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->zero, 1u);
    mmgr_line_put(output_line, " | ");
    mmgr_line_decimal(output_line, row->gray, 1u);
    mmgr_line_put(output_line, " |");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// a key and its value, each a piece of a text a mode holds read
struct PieceEntry
{
    CarrierPiece key;
    CarrierPiece value;
};

// The `count` entries at `entries` ordered by key, a key given twice at its last value. The answer is the count kept
static unsigned long long piece_entries_settled(PieceEntry *entries, unsigned long long count)
{
    (void)identity_sorted(entries, count, [](const PieceEntry &one, const PieceEntry &other) {
        return identity_piece_order(one.key, other.key) < 0;
    });
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if ((retained != 0ULL) && identity_piece_same(entries[retained - 1ULL].key, entries[at].key))
        {
            entries[retained - 1ULL] = entries[at];
            continue;
        }
        entries[retained] = entries[at];
        retained += 1ULL;
    }
    return retained;
}

// the value of `key` among the `count` sorted entries at `entries`, or EMBED_NULL where none holds it
static const PieceEntry *piece_entry_of(const PieceEntry *entries, unsigned long long count, CarrierPiece key)
{
    const unsigned long long at =
        identity_lower(entries, count, [key](const PieceEntry &one) { return identity_piece_order(one.key, key) < 0; });
    return ((at < count) && identity_piece_same(entries[at].key, key)) ? &entries[at] : EMBED_NULL;
}

// the lines of `text` counted, for the entries a cell holds
static unsigned long long text_line_count(CarrierPiece text)
{
    unsigned long long lines = 1ULL;
    for (embed_word at = 0u; at < text.length; at += 1u)
    {
        lines += (text.text[at] == '\n') ? 1ULL : 0ULL;
    }
    return lines;
}

// The engine's note of each question it writes no chain for, from its engine.tsv, into `notes`, which holds the text's
// lines, each a piece of `text`. The answer is the count, ordered by number
static unsigned long long queue_notes_read(CarrierPiece text, PieceEntry *notes)
{
    unsigned long long count = 0ULL;
    embed_word cut = 0u;
    CarrierPiece line;
    while (queue_line_next(text, &cut, &line))
    {
        CarrierPiece cells[5];
        unsigned int cell_count = 0u;
        embed_word cell_cut = 0u;
        CarrierPiece cell;
        while (carrier_piece_next(line, '\t', &cell_cut, &cell))
        {
            if (cell_count < 5u)
            {
                cells[cell_count] = cell;
            }
            cell_count += 1u;
        }
        if ((cell_count >= 2u) && !identity_piece_is(cells[1], "answered") && !identity_piece_is(cells[0], "number"))
        {
            const PieceEntry note = {cells[0], (cell_count >= 5u) ? cells[4] : cells[1]};
            notes[count] = note;
            count += 1ULL;
        }
    }
    return piece_entries_settled(notes, count);
}

// the manifest's row `line` cut at its first two tabs: its number, its category and the rest. 0 where it holds two not
static int manifest_cells(CarrierPiece line, CarrierPiece *number, CarrierPiece *category, CarrierPiece *rest)
{
    const char *const first_tab =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = '\t');
    // each tab lies within the line
    const embed_word first_at = (first_tab != EMBED_NULL) ? (embed_word)(first_tab - line.text) : line.length;
    const char *const second_tab = (first_tab != EMBED_NULL)
                                       ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = first_tab + 1,
                                                    .cap = line.length - first_at - 1u, .byte = '\t')
                                       : EMBED_NULL;
    if ((first_tab == EMBED_NULL) || (second_tab == EMBED_NULL))
    {
        return 0;
    }
    const embed_word second_at = (embed_word)(second_tab - line.text);
    number->text = line.text;
    number->length = first_at;
    category->text = first_tab + 1;
    category->length = second_at - first_at - 1u;
    *rest = carrier_after(line, second_at + 1u);
    return 1;
}

// one category of the queue, in the order the manifest first names it, and its counts
struct QueueCategory
{
    CarrierPiece category;
    QueueCounts counts;
};

// the places of the cases the queue and the text identities go over
static unsigned int s_text_places[RUN_CASES_MAX];

// what the queue holds while it reads: the engine's notes text, the manifest's text, the notes and the categories
struct QueueHeld
{
    char *notes_text;
    char *manifest_text;
    PieceEntry *notes;
    QueueCategory *categories;
};

static void queue_held_ended(QueueHeld *held)
{
    platform_cell_released(held->categories, platform_place_g_program_owner);
    platform_cell_released(held->notes, platform_place_g_program_owner);
    platform_cell_released(held->manifest_text, platform_place_g_program_owner);
    platform_cell_released(held->notes_text, platform_place_g_program_owner);
}

// The queue over the stick's questions (P13, the scheduler). Every question of the manifest is an entry of its
// category, and R gives each what it reads. 1 where the part answers it as the host does on every case the host
// computes it on. 0 where it answers one case otherwise or refuses it, and gray where nothing settled it. A gray entry
// carries what keeps it gray. The engine's note where the engine writes no chain for it, that the host computes no
// answer to it, or that the gate blocks it.
//
// A gray entry with a chain and a host answer goes through the run channel, every case at once. Its container declares
// every register its file uses, and its answer goes to R. The queue never puts again a question R settled. Each query
// settles one entry and no other: the questions of the stick share no case. The order the queue puts the entries in
// settles no more of them than another order would. The run's blob queue.txt contains every entry with its category,
// what it reads and what keeps it gray.
//
// The standard output counts each category's entries as a row of P12's table
int identity_queue(const char *engine, const char *answers, const char *ksc, const char *folder, const char *manifest,
                   const char *const *carrier)
{
    HostAnswers host;
    if (!host_answers_read(answers, 1, &host))
    {
        identity_path_said(answers, ": the pool cannot meet the host's answers");
        return 1;
    }
    QueueHeld held;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &held, .bytes = EMBED_SIZEOF(held), .val = 0);
    // the engine's answer to each question and its note where it writes no chain
    const IdentityPath notes_path = identity_path_joined(engine, "/engine.tsv");
    embed_word notes_size = 0u;
    held.notes_text = run_file_read(notes_path.text, &notes_size);
    const CarrierPiece notes_text = {(held.notes_text != EMBED_NULL) ? held.notes_text : "", notes_size};
    embed_word manifest_size = 0u;
    held.manifest_text = run_file_read(manifest, &manifest_size);
    const CarrierPiece entries = {(held.manifest_text != EMBED_NULL) ? held.manifest_text : "", manifest_size};
    const unsigned long long entry_lines = text_line_count(entries);
    held.notes = (PieceEntry *)platform_cell_taken(text_line_count(notes_text) * EMBED_SIZEOF(PieceEntry),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    held.categories = (QueueCategory *)platform_cell_cleared(entry_lines, EMBED_SIZEOF(QueueCategory),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((held.notes == EMBED_NULL) || (held.categories == EMBED_NULL))
    {
        identity_path_said(manifest, ": the pool cannot meet the queue's cells");
        queue_held_ended(&held);
        host_answers_ended(&host);
        return 1;
    }
    const unsigned long long note_count = queue_notes_read(notes_text, held.notes);
    unsigned long long entry_count = 0ULL;
    {
        embed_word cut = 0u;
        CarrierPiece line;
        while (queue_line_next(entries, &cut, &line))
        {
            CarrierPiece number;
            CarrierPiece category;
            CarrierPiece rest;
            entry_count +=
                (manifest_cells(line, &number, &category, &rest) && !piece_starts(line, "number")) ? 1ULL : 0ULL;
        }
    }
    if (entry_count == 0ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity queue: ");
        mmgr_line_put(output_line, manifest);
        mmgr_line_put(output_line, " lists no question");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        queue_held_ended(&held);
        host_answers_ended(&host);
        return 1;
    }
    if (!run_channel_open(carrier, 60000000ULL))
    {
        queue_held_ended(&held);
        host_answers_ended(&host);
        return 1;
    }
    record_open(ksc, "queue");
    RunWritten table;
    run_written_begun(&table, identity_path_joined(folder, "/queue.txt").text, 0);
    // a chain of ours contains no probe place, and the cross reads it whole (measuring_stick_query.c)
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.place = RUN_PLACE_NONE;
    stall_cases(&s_question, s_text_places);
    unsigned long long queries = 0ULL;
    // each category's entries counted by what came of them, in the order the manifest first names the category
    unsigned long long category_count = 0ULL;
    IdentityCode code;
    identity_code_begun(&code, PLATFORM_TIER_TEMPORARY);
    PlatformArray links;
    platform_array_begun(&links, EMBED_SIZEOF(Link), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word cut = 0u;
    CarrierPiece line;
    while (queue_line_next(entries, &cut, &line))
    {
        CarrierPiece number_piece;
        CarrierPiece category;
        CarrierPiece rest;
        if (!manifest_cells(line, &number_piece, &category, &rest) || piece_starts(line, "number"))
        {
            continue;
        }
        unsigned long long found = category_count;
        for (unsigned long long at = 0ULL; (found == category_count) && (at < category_count); at += 1ULL)
        {
            found = identity_piece_same(held.categories[at].category, category) ? at : found;
        }
        if (found == category_count)
        {
            held.categories[category_count].category = category;
            category_count += 1ULL;
        }
        QueueCounts *const row = &held.categories[found].counts;
        row->questions += 1u;
        IdentityName number;
        (void)IDENTITY_SET(number, number_piece.text, number_piece.length);
        const char *reads = "gray";
        char reason[256];
        VerbaLinea reason_line = mmgr_line_over(reason, EMBED_SIZEOF(reason));
        const PieceEntry *const note = piece_entry_of(held.notes, note_count, number_piece);
        const HostCases *const cases = host_cases_of(&host, number.text);
        if ((note != EMBED_NULL) || !chain_code_read(engine, number.text, &code, &links))
        {
            if (note != EMBED_NULL)
            {
                (void)mmgr_line_put_n(&reason_line, note->value.text, note->value.length);
            }
            else
            {
                mmgr_line_put(&reason_line, "the engine writes no chain");
            }
        }
        else if (cases == EMBED_NULL)
        {
            row->written += 1u;
            mmgr_line_put(&reason_line, "the host computes no answer");
        }
        else
        {
            row->written += 1u;
            row->gated += 1u;
            const int alike = stall_alike(&code, cases, s_text_places, &s_question, &queries);
            reads = alike ? "1" : (s_question.outcome == RUN_GATED) ? "gray" : "0";
            if (alike)
            {
                mmgr_line_put(&reason_line, "alike");
            }
            else if (s_question.outcome == RUN_ANSWERED)
            {
                mmgr_line_put(&reason_line, "apart");
            }
            else
            {
                mmgr_line_put(&reason_line, (s_question.outcome == RUN_GATED) ? "the gate blocks it: " : "refused: ");
                mmgr_line_put(&reason_line, s_question.refused);
            }
            row->alike += alike ? 1u : 0u;
        }
        (void)mmgr_line_finish(&reason_line);
        row->one += (reads[0] == '1') ? 1u : 0u;
        row->zero += (reads[0] == '0') ? 1u : 0u;
        row->gray += (reads[0] == 'g') ? 1u : 0u;
        VerbaLinea *const out = &table.text.line;
        mmgr_line_put(out, number.text);
        mmgr_line_put(out, "\t");
        (void)mmgr_line_put_n(out, category.text, category.length);
        mmgr_line_put(out, "\t");
        mmgr_line_put(out, reads);
        mmgr_line_put(out, "\t");
        mmgr_line_put(out, reason);
        mmgr_line_ch(out, '\n');
    }
    platform_array_ended(&code);
    platform_array_ended(&links);
    host_answers_ended(&host);
    const int closed = run_closed(&table);
    run_written_ended(&table);
    if (!closed)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity queue: ");
        mmgr_line_put(output_line, folder);
        mmgr_line_put(output_line, "/queue.txt could not be written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        run_channel_close();
        queue_held_ended(&held);
        return 1;
    }
    run_channel_close();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "| category | questions | written | gated | alike | 1 | 0 | gray |");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    QueueCounts all = {0u, 0u, 0u, 0u, 0u, 0u, 0u};
    for (unsigned long long at = 0ULL; at < category_count; at += 1ULL)
    {
        const QueueCategory *const each = &held.categories[at];
        IdentityName category;
        (void)IDENTITY_SET(category, each->category.text, each->category.length);
        queue_row_said(category.text, &each->counts);
        all.questions += each->counts.questions;
        all.written += each->counts.written;
        all.gated += each->counts.gated;
        all.alike += each->counts.alike;
        all.one += each->counts.one;
        all.zero += each->counts.zero;
        all.gray += each->counts.gray;
    }
    queue_held_ended(&held);
    queue_row_said("all", &all);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity queue: ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries, ");
    mmgr_line_decimal(output_line, all.one, 1u);
    mmgr_line_put(output_line, " read 1, ");
    mmgr_line_decimal(output_line, all.zero, 1u);
    mmgr_line_put(output_line, " read 0, ");
    mmgr_line_decimal(output_line, all.gray, 1u);
    mmgr_line_put(output_line, " gray");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return (all.zero == 0u) ? 0 : 1;
}

void case_text(unsigned int at, VerbaLinea *line)
{
    const unsigned int third = at / (IDENTITY_VALUES * IDENTITY_VALUES);
    const unsigned int left = (at / IDENTITY_VALUES) % IDENTITY_VALUES;
    const unsigned int right = at % IDENTITY_VALUES;
    mmgr_line_hex(line, s_values[left], 1u);
    mmgr_line_put(line, ",");
    mmgr_line_hex(line, s_values[right], 1u);
    mmgr_line_put(line, ",");
    mmgr_line_hex(line, third, 1u);
}

// what a side put to the part reads from. The engine, the host's answers, the question, the queries counted, and the
// code and links read into
struct TextSides
{
    const char *engine;
    const HostAnswers *host;
    RunQuestion *question;
    unsigned long long *queries;
    IdentityCode *code;
    PlatformArray *links;
};

// a side put to the part. 1 where it answers as the host does on every case, 0 where it answers one apart, its place
// in s_apart_at, and -1 where it went unqueried
static int side_alike(const TextSides *sides, const char *number)
{
    const HostCases *const cases = host_cases_of(sides->host, number);
    if ((cases == EMBED_NULL) || !chain_code_read(sides->engine, number, sides->code, sides->links))
    {
        return -1;
    }
    const int alike = stall_alike(sides->code, cases, s_text_places, sides->question, sides->queries);
    return alike ? 1 : (sides->question->outcome == RUN_ANSWERED) ? 0 : -1;
}

// The verdict of the identity between the sides `one` and `other`, numbered `first` and `second`, onto `verdict_text`.
// The host's answers read against each other, then each side put to the part
static void text_verdict(const TextSides *sides, const HostCases *first_cases, const HostCases *second_cases,
                         const char *first, const char *second, CarrierPiece one, CarrierPiece other,
                         unsigned int cases, VerbaLinea *verdict_text)
{
    unsigned int alike = 0u;
    char apart[CARRIER_TEXT_MAX];
    VerbaLinea apart_line = mmgr_line_over(apart, EMBED_SIZEOF(apart));
    int is_apart = 0;
    for (unsigned int at = 0u; at < cases; at += 1u)
    {
        const unsigned int place = s_text_places[at];
        const char *const left = host_case(first_cases, place);
        const char *const right = host_case(second_cases, place);
        if (identity_same(left, "-") || identity_same(right, "-"))
        {
            continue;
        }
        if (!identity_same(left, right))
        {
            mmgr_line_put(&apart_line, "closed ");
            case_text(place, &apart_line);
            mmgr_line_put(&apart_line, "->");
            mmgr_line_put(&apart_line, left);
            mmgr_line_put(&apart_line, ",");
            mmgr_line_put(&apart_line, right);
            is_apart = 1;
            break;
        }
        alike += 1u;
    }
    (void)mmgr_line_finish(&apart_line);
    const int first_alike = !is_apart ? side_alike(sides, first) : -1;
    const unsigned int first_apart = s_apart_at;
    const int second_alike = (!is_apart && (first_alike >= 0)) ? side_alike(sides, second) : -1;
    const unsigned int second_apart = s_apart_at;
    if (is_apart)
    {
        verdict_text->at = 0ULL;
        mmgr_line_put(verdict_text, apart);
    }
    else if ((first_alike == 0) || (second_alike == 0))
    {
        const unsigned int place = (first_alike == 0) ? first_apart : second_apart;
        const CarrierPiece side = (first_alike == 0) ? one : other;
        verdict_text->at = 0ULL;
        mmgr_line_put(verdict_text, "closed ");
        case_text(place, verdict_text);
        mmgr_line_put(verdict_text, "->");
        mmgr_line_put(verdict_text, host_case(first_cases, place));
        mmgr_line_put(verdict_text, ", the part apart on ");
        (void)mmgr_line_put_n(verdict_text, side.text, side.length);
    }
    else if ((first_alike == 1) && (second_alike == 1))
    {
        verdict_text->at = 0ULL;
        mmgr_line_put(verdict_text, "open ");
        mmgr_line_decimal(verdict_text, alike, 1u);
    }
}

// The bridge's identities between texts checked on the part (P13, the identities). Each side of
// `text_identity <text> = <text>` is a question of the sides' stick, found by its text in the sides' manifest. Its
// chain is the engine's and its answers the host's. An identity closes at the first case the host answers its two
// sides apart on, the texts then two meanings. It closes at the first case the part answers a side apart from the host
// on, the sides then not checked against each other there.
//
// Where the host answers the two sides alike on every case, and the part answers each as the host does, the identity
// is open. Its count of cases is every case the host computes both sides on. The check queries no side with no chain,
// no host answer, or that the part refuses or the gate blocks. Its identity is open with 0.
// Each identity's verdict goes beneath it in the bridge in place of the one it recorded
int identity_text(const char *engine, const char *answers, const char *ksc, const char *klq, const char *manifest,
                  const char *const *carrier)
{
    HostAnswers host;
    if (!host_answers_read(answers, 1, &host))
    {
        identity_path_said(answers, ": the pool cannot meet the host's answers");
        return 1;
    }
    // each side's text by its number, pieces of the manifest's text, a side given twice at its last number
    embed_word manifest_size = 0u;
    char *const listed = run_file_read(manifest, &manifest_size);
    const CarrierPiece listed_text = {(listed != EMBED_NULL) ? listed : "", manifest_size};
    PieceEntry *const numbered =
        (PieceEntry *)platform_cell_taken(text_line_count(listed_text) * EMBED_SIZEOF(PieceEntry),
                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long numbered_count = 0ULL;
    {
        embed_word cut = 0u;
        CarrierPiece line;
        while ((numbered != EMBED_NULL) && queue_line_next(listed_text, &cut, &line))
        {
            CarrierPiece number;
            CarrierPiece category;
            CarrierPiece side;
            if (manifest_cells(line, &number, &category, &side))
            {
                const PieceEntry entry = {side, number};
                numbered[numbered_count] = entry;
                numbered_count += 1ULL;
            }
        }
        numbered_count = piece_entries_settled(numbered, numbered_count);
    }
    embed_word bridge_size = 0u;
    char *const bridge_text = run_file_read(klq, &bridge_size);
    const CarrierPiece bridge = {(bridge_text != EMBED_NULL) ? bridge_text : "", bridge_size};
    if ((numbered == EMBED_NULL) || !run_channel_open(carrier, 60000000ULL))
    {
        platform_cell_released(bridge_text, platform_place_g_program_owner);
        platform_cell_released(numbered, platform_place_g_program_owner);
        platform_cell_released(listed, platform_place_g_program_owner);
        host_answers_ended(&host);
        return 1;
    }
    record_open(ksc, "text_identity");
    // a chain of ours contains no probe place, and the cross reads it whole (measuring_stick_query.c)
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.place = RUN_PLACE_NONE;
    stall_cases(&s_question, s_text_places);
    unsigned long long queries = 0ULL;
    IdentityCode code;
    identity_code_begun(&code, PLATFORM_TIER_TEMPORARY);
    PlatformArray links;
    platform_array_begun(&links, EMBED_SIZEOF(Link), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const TextSides sides_read = {engine, &host, &s_question, &queries, &code, &links};
    RunWritten file;
    run_written_begun(&file, klq, 1);
    VerbaLinea *const out = &file.text.line;
    unsigned int open = 0u;
    unsigned int closed = 0u;
    unsigned int unqueried = 0u;
    // every verdict line the bridge recorded beneath an identity between texts, however many, gives way to the one
    // written
    int beneath = 0;
    embed_word cut = 0u;
    CarrierPiece entry;
    while (queue_line_next(bridge, &cut, &entry))
    {
        const int verdict_line = piece_starts(entry, "open ") || piece_starts(entry, "closed ");
        const int identity = piece_starts(entry, "text_identity ");
        beneath = identity || (beneath && verdict_line);
        if (verdict_line && beneath)
        {
            continue;
        }
        (void)mmgr_line_put_n(out, entry.text, entry.length);
        mmgr_line_ch(out, '\n');
        if (!identity)
        {
            continue;
        }
        const CarrierPiece sides = carrier_after(entry, 14u);
        const char *const equals = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = sides.text, .cap = sides.length,
                                              .other = " = ", .other_cap = sides.length, .ci = EMBED_FALSE);
        // the equals lies within the sides
        const embed_word equals_at = (equals != EMBED_NULL) ? (embed_word)(equals - sides.text) : sides.length;
        const CarrierPiece one = {sides.text, equals_at};
        const CarrierPiece other =
            (equals != EMBED_NULL) ? carrier_after(sides, equals_at + 3u) : carrier_after(sides, sides.length);
        const PieceEntry *const first_entry = piece_entry_of(numbered, numbered_count, one);
        const PieceEntry *const second_entry = piece_entry_of(numbered, numbered_count, other);
        IdentityName first;
        IdentityName second;
        first.text[0] = '\0';
        second.text[0] = '\0';
        if (first_entry != EMBED_NULL)
        {
            (void)IDENTITY_SET(first, first_entry->value.text, first_entry->value.length);
        }
        if (second_entry != EMBED_NULL)
        {
            (void)IDENTITY_SET(second, second_entry->value.text, second_entry->value.length);
        }
        char verdict[CARRIER_TEXT_MAX];
        VerbaLinea verdict_text = mmgr_line_over(verdict, EMBED_SIZEOF(verdict));
        mmgr_line_put(&verdict_text, "open 0");
        const HostCases *const first_cases = host_cases_of(&host, first.text);
        const HostCases *const second_cases = host_cases_of(&host, second.text);
        if ((first.text[0] != '\0') && (second.text[0] != '\0') && (first_cases != EMBED_NULL) &&
            (second_cases != EMBED_NULL))
        {
            text_verdict(&sides_read, first_cases, second_cases, first.text, second.text, one, other, s_question.cases,
                         &verdict_text);
        }
        (void)mmgr_line_finish(&verdict_text);
        const int unqueried_here = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = verdict,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "open 0", .ci = EMBED_FALSE);
        open += (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "open ", .ci = EMBED_FALSE) &&
                 !unqueried_here)
                    ? 1u
                    : 0u;
        closed += EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "closed ", .ci = EMBED_FALSE)
                      ? 1u
                      : 0u;
        unqueried += unqueried_here ? 1u : 0u;
        if (s_trace_log != EMBED_NULL)
        {
            VerbaLinea *const line = query_log_line(s_trace_log);
            mmgr_line_put(line, "text_identity ");
            (void)mmgr_line_put_n(line, sides.text, sides.length);
            mmgr_line_put(line, " [");
            mmgr_line_put(line, first.text);
            mmgr_line_put(line, " ");
            mmgr_line_put(line, second.text);
            mmgr_line_put(line, "]: ");
            mmgr_line_put(line, verdict);
            mmgr_line_ch(line, '\n');
            query_log_flushed(s_trace_log);
        }
        mmgr_line_put(out, verdict);
        mmgr_line_ch(out, '\n');
    }
    platform_cell_released(bridge_text, platform_place_g_program_owner);
    platform_cell_released(numbered, platform_place_g_program_owner);
    platform_cell_released(listed, platform_place_g_program_owner);
    platform_array_ended(&code);
    platform_array_ended(&links);
    host_answers_ended(&host);
    run_channel_close();
    const int written = run_closed(&file);
    run_written_ended(&file);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity text_identity: ");
        mmgr_line_put(output_line, klq);
        mmgr_line_put(output_line, " could not be written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 1;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity text_identity: ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries, ");
    mmgr_line_decimal(output_line, open, 1u);
    mmgr_line_put(output_line, " open, ");
    mmgr_line_decimal(output_line, closed, 1u);
    mmgr_line_put(output_line, " closed, ");
    mmgr_line_decimal(output_line, unqueried, 1u);
    mmgr_line_put(output_line, " not queried, written to ");
    mmgr_line_put(output_line, klq);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}

// The queries. They are the trace and the log of the thread that carries them, and each question's
// identity. Also a round answered from the record or carried.

// `log`'s bytes passed to the run as an ordinary blob of its name, and let go
static void query_log_passed(QueryLog *log)
{
    if (log->begun == 0)
    {
        return;
    }
    const unsigned long long size = platform_text_size(&log->bytes);
    if ((s_query_run != EMBED_NULL) && (size != 0ULL))
    {
        const char *const bytes = platform_text_bytes(&log->bytes);
        if (bytes != EMBED_NULL)
        {
            qry_member_append(log->name, bytes, size, QRY_ORDINARY);
        }
    }
    platform_text_reset(&log->bytes);
}

// what the thread that carries the queries wrote and has not passed, passed as the run ends
static void query_logs_closed(void)
{
    query_log_passed(&s_trace_whole);
    query_log_passed(&s_log_whole);
}

// the trace and the log of the thread that carries the queries opened into the run, the .qry QRY names
// (`qry_member.h`), as every path's trace is. Each passes the rest as the run ends
static void query_logs_opened(void)
{
    if (s_query_run != EMBED_NULL)
    {
        return;
    }
    s_query_run = qry_member_run();
    if (s_query_run == EMBED_NULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity: no query writer runs to take the trace: ");
        mmgr_line_put(output_line, QRY_ENVIRONMENT);
        mmgr_line_put(output_line, " names no .qry a writer has open");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return;
    }
    s_trace_log = &s_trace_whole;
    s_query_log = &s_log_whole;
    (void)platform_at_close(query_logs_closed);
}

// `log` passed to the run where every query is to reach it as the query writes it. That is on the thread that carries
// the queries, and not from a pair's own logs. Those pass whole once the pair's put ends
static void query_log_flushed(QueryLog *log)
{
    if (t_pair < 0)
    {
        query_log_passed(log);
    }
}

// a question's identity, seven numbers. A hash of its code, its registers, its shape and launches, its count of cases
// and a hash of its cases
static KqrIdentity question_numbered(const RunQuestion *question)
{
    KqrIdentity identity = {0xcbf29ce484222325ULL, question->registers, question->threads,    question->blocks,
                            question->launches,    question->cases,     0xcbf29ce484222325ULL};
    for (unsigned long long at = 0ULL; at < question->code_size; at += 1ULL)
    {
        identity.code = (identity.code ^ question->code[at]) * 0x100000001b3ULL;
    }
    const unsigned char *const words = (const unsigned char *)question->word;
    const embed_word bytes = (embed_word)question->cases * EMBED_SIZEOF(question->word[0]);
    for (embed_word at = 0u; at < bytes; at += 1u)
    {
        identity.cases_hash = (identity.cases_hash ^ words[at]) * 0x100000001b3ULL;
    }
    return identity;
}

static void question_identity(const RunQuestion *question, char *text, embed_word capacity)
{
    const KqrIdentity identity = question_numbered(question);
    kqr_identity_text(&identity, text, capacity);
}

// `question` answered from `stored`. The record censors a question the part answered illegal. It retains the part's
// answer and its refusal, and blocks the question from the part from then on, as it blocks one the gate censored
static void answer_given(RunQuestion *question, const KqrQuery *stored)
{
    question->outcome = (stored->answer == KQR_ANSWERS) ? (unsigned int)RUN_ANSWERED
                        : ((stored->answer == KQR_ILLEGAL) || (stored->answer == KQR_CENSORED))
                            ? (unsigned int)RUN_GATED
                            : (unsigned int)RUN_NOTHING;
    VerbaLinea buffer_line = mmgr_line_over(question->refused, EMBED_SIZEOF(question->refused));
    mmgr_line_put(&buffer_line, stored->refusal);
    (void)mmgr_line_finish(&buffer_line);
    for (unsigned int place = 0u; (place < stored->words) && (place < RUN_CASES_MAX); place += 1u)
    {
        question->answered[place] = stored->word[place];
    }
}

// What came back of `question` as the query record records it. KQR_ANSWERS, KQR_ILLEGAL, KQR_NOTHING, or KQR_TIMED_OUT
// where the watchdog ended it before it came back. KQR_CENSORED where the gate blocked it from the part to protect the
// whole. KQR_ANSWER_COUNT where the channel never carried it
static unsigned int answer_recorded(const RunQuestion *question)
{
    if (question->outcome == RUN_ANSWERED)
    {
        return KQR_ANSWERS;
    }
    if (question->outcome == RUN_ILLEGAL)
    {
        return KQR_ILLEGAL;
    }
    if (question->outcome == RUN_GATED)
    {
        return KQR_CENSORED;
    }
    if (question->outcome != RUN_NOTHING)
    {
        return KQR_ANSWER_COUNT;
    }
    return (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = question->refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = interface_ending_name(INTERFACE_ENDING_OUT_OF_TIME),
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL)
               ? KQR_TIMED_OUT
               : KQR_NOTHING;
}

// a query that copies the answer of the first query of its identity in the round
struct QueryCopy
{
    RunQuestion *copy;
    RunQuestion *first;
};

// the first query of one identity in the round, and how many queries of the round wait on its answer
struct QueryFirst
{
    KqrIdentity identity;
    RunQuestion *question;
    unsigned int waiting;
};

// a timed query the record censored or the part answered illegal, and its refusal
struct QueryCensored
{
    KqrIdentity identity;
    char refusal[EMBED_SIZEOF(((KqrSample *)0)->refusal)];
};

// The cells of one round's answers, each of the temporary tier at the round's count of queries. The queries put
// together, alone, timed and timed together, the first of each identity, and the copies of a first's answer. Then the
// timed queries censored, at the record's count of samples
struct QueryRound
{
    unsigned long long *mundane;
    unsigned long long mundane_count;
    unsigned long long *alone;
    unsigned long long alone_count;
    RunQuestion **timed;
    unsigned long long timed_count;
    RunQuestion **timed_together;
    unsigned long long timed_together_count;
    QueryFirst *firsts;
    unsigned long long first_count;
    QueryCopy *copies;
    unsigned long long copy_count;
    QueryCensored *censored;
    unsigned long long censored_count;
};

static void query_round_ended(QueryRound *round)
{
    void *const cells[7] = {round->mundane, round->alone,  round->timed,   round->timed_together,
                            round->firsts,  round->copies, round->censored};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        platform_cell_released(cells[at], platform_place_g_program_owner);
    }
}

// a cell of the temporary tier of `count` elements of `size` bytes, at least one
static void *round_cell(unsigned long long count, unsigned long long size)
{
    return platform_cell_taken(((count != 0ULL) ? count : 1ULL) * size, platform_place_g_program_owner,
                               PLATFORM_TIER_TEMPORARY);
}

// The cells of a round of `count` queries, and the timed queries the record censored ordered by identity: 1, or 0
// where the pool cannot meet a cell
static int query_round_taken(unsigned long long count, QueryRound *round)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = round, .bytes = EMBED_SIZEOF(*round), .val = 0);
    static KqrSample s_sample;
    unsigned long long samples = 0ULL;
    while (kqr_sample_read(&s_query_record, (unsigned int)samples, &s_sample))
    {
        samples += 1ULL;
    }
    round->mundane = (unsigned long long *)round_cell(count, EMBED_SIZEOF(unsigned long long));
    round->alone = (unsigned long long *)round_cell(count, EMBED_SIZEOF(unsigned long long));
    round->timed = (RunQuestion **)round_cell(count, EMBED_SIZEOF(RunQuestion *));
    round->timed_together = (RunQuestion **)round_cell(count, EMBED_SIZEOF(RunQuestion *));
    round->firsts = (QueryFirst *)round_cell(count, EMBED_SIZEOF(QueryFirst));
    round->copies = (QueryCopy *)round_cell(count, EMBED_SIZEOF(QueryCopy));
    round->censored = (QueryCensored *)round_cell(samples, EMBED_SIZEOF(QueryCensored));
    if ((round->mundane == EMBED_NULL) || (round->alone == EMBED_NULL) || (round->timed == EMBED_NULL) ||
        (round->timed_together == EMBED_NULL) || (round->firsts == EMBED_NULL) || (round->copies == EMBED_NULL) ||
        (round->censored == EMBED_NULL))
    {
        query_round_ended(round);
        return 0;
    }
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        // the record's samples are far below 2^32
        (void)kqr_sample_read(&s_query_record, (unsigned int)at, &s_sample);
        if ((s_sample.answer != KQR_ILLEGAL) && (s_sample.answer != KQR_CENSORED))
        {
            continue;
        }
        QueryCensored *const retained = &round->censored[round->censored_count];
        retained->identity = s_sample.identity;
        (void)identity_name_set(retained->refusal, EMBED_SIZEOF(retained->refusal), s_sample.refusal,
                                PLATFORM_TEXT_TO_TERMINATOR);
        round->censored_count += 1ULL;
    }
    // an identity the record gives twice keeps its last refusal
    (void)identity_sorted(round->censored, round->censored_count,
                          [](const QueryCensored &one, const QueryCensored &other) {
                              return identity_order(one.identity, other.identity) < 0;
                          });
    unsigned long long unique_count = 0ULL;
    for (unsigned long long at = 0ULL; at < round->censored_count; at += 1ULL)
    {
        if ((unique_count != 0ULL) &&
            (identity_order(round->censored[unique_count - 1ULL].identity, round->censored[at].identity) == 0))
        {
            round->censored[unique_count - 1ULL] = round->censored[at];
            continue;
        }
        round->censored[unique_count] = round->censored[at];
        unique_count += 1ULL;
    }
    round->censored_count = unique_count;
    return 1;
}

// the refusal the record censored the timed query `identity` with, or EMBED_NULL where it censored none
static const char *query_censored(const QueryRound *round, const KqrIdentity &identity)
{
    const unsigned long long at =
        identity_lower(round->censored, round->censored_count,
                       [&identity](const QueryCensored &one) { return identity_order(one.identity, identity) < 0; });
    return ((at < round->censored_count) && (identity_order(round->censored[at].identity, identity) == 0))
               ? round->censored[at].refusal
               : EMBED_NULL;
}

// the first query of `identity` in the round, or EMBED_NULL where the round holds none yet
static QueryFirst *query_first(QueryRound *round, const KqrIdentity &identity)
{
    for (unsigned long long at = 0ULL; at < round->first_count; at += 1ULL)
    {
        if (identity_order(round->firsts[at].identity, identity) == 0)
        {
            return &round->firsts[at];
        }
    }
    return EMBED_NULL;
}

// The queries `carried` answered. A timed query goes every time, and the record stores it as a sample of its own, with
// its cost. Those of no shape of their own go together, and alone each dangerous one and each one of a shape of its
// own. The query record answers an untimed one where a query of its identity went before and did not time out. The
// channel carries the rest, one query of an identity the round contains twice. The mundane go together, and alone
// each dangerous one and each of a shape of its own, which a process of many does not take.
//
// Each answer the part gave, and each query the gate censored, goes in the record after by its identity. An answer
// goes in place of the query that timed out
static void queries_answered(const CarriedQueries *carried)
{
    QueryRound round;
    if (!query_round_taken(carried->count, &round))
    {
        identity_path_said("orior_klq_identity", ": the pool cannot meet the round's cells");
        return;
    }
    for (unsigned long long at = 0ULL; at < carried->count; at += 1ULL)
    {
        const CarriedQuery query = *(const CarriedQuery *)platform_array_at(carried, at);
        RunQuestion *const question = query.question;
        const KqrIdentity identity = question_numbered(question);
        s_round_passed += 1ULL;
        const char *const censored = query_censored(&round, identity);
        if ((question->launches != 0u) && (censored != EMBED_NULL))
        {
            question->outcome = RUN_GATED;
            VerbaLinea buffer_line = mmgr_line_over(question->refused, EMBED_SIZEOF(question->refused));
            mmgr_line_put(&buffer_line, censored);
            (void)mmgr_line_finish(&buffer_line);
            s_round_recalled += 1ULL;
            continue;
        }
        if (question->launches != 0u)
        {
            const int timed_alone = (query.dangerous != 0) || (question->threads != 0u) || (question->blocks != 0u);
            if (timed_alone)
            {
                round.timed[round.timed_count] = question;
                round.timed_count += 1ULL;
            }
            else
            {
                round.timed_together[round.timed_together_count] = question;
                round.timed_together_count += 1ULL;
            }
            continue;
        }
        static KqrQuery s_found;
        // a query the gate blocked for an unknown key is open as a timed-out one is (run_channel.h, RUN_GATE_KEY_RULE)
        if (kqr_find(&s_query_record, &identity, &s_found) && (s_found.answer != KQR_TIMED_OUT) &&
            !((s_found.answer == KQR_CENSORED) && run_channel_key_gated(s_found.refusal)))
        {
            answer_given(question, &s_found);
            s_round_recalled += 1ULL;
            continue;
        }
        QueryFirst *const first = query_first(&round, identity);
        if (first != EMBED_NULL)
        {
            const QueryCopy copy = {question, first->question};
            round.copies[round.copy_count] = copy;
            round.copy_count += 1ULL;
            first->waiting += 1u;
            continue;
        }
        const QueryFirst added = {identity, question, 1u};
        round.firsts[round.first_count] = added;
        const int shaped = (question->threads != 0u) || (question->blocks != 0u);
        if ((query.dangerous != 0) || shaped)
        {
            round.alone[round.alone_count] = round.first_count;
            round.alone_count += 1ULL;
        }
        else
        {
            round.mundane[round.mundane_count] = round.first_count;
            round.mundane_count += 1ULL;
        }
        round.first_count += 1ULL;
    }
    // the query that settles the max entries first. The one the max pairs of the round wait on, in the order passed
    // where two settle as many
    const QueryFirst *const firsts = round.firsts;
    const auto settles_more = [firsts](unsigned long long left, unsigned long long right) {
        return firsts[left].waiting > firsts[right].waiting;
    };
    (void)identity_sorted(round.mundane, round.mundane_count, settles_more);
    (void)identity_sorted(round.alone, round.alone_count, settles_more);
    if (round.mundane_count != 0ULL)
    {
        // the mundane queries put together, in the order sorted, their questions in the cell of the timed ones' room
        RunQuestion **const together = (RunQuestion **)round_cell(round.mundane_count, EMBED_SIZEOF(RunQuestion *));
        for (unsigned long long at = 0ULL; (together != EMBED_NULL) && (at < round.mundane_count); at += 1ULL)
        {
            together[at] = round.firsts[round.mundane[at]].question;
        }
        if (together != EMBED_NULL)
        {
            // the queries of one round are far below 2^32
            run_channel_put_many(together, (unsigned int)round.mundane_count);
            s_round_processes += 1ULL;
        }
        platform_cell_released(together, platform_place_g_program_owner);
    }
    for (unsigned long long at = 0ULL; at < round.alone_count; at += 1ULL)
    {
        RunQuestion *const question = round.firsts[round.alone[at]].question;
        if ((question->threads != 0u) || (question->blocks != 0u))
        {
            run_channel_put(question);
        }
        else
        {
            RunQuestion *one[1] = {question};
            run_channel_put_many(one, 1u);
        }
        s_round_processes += 1ULL;
    }
    // timed queries of no shape of their own carried together, each timed over its own launches, and each other one
    // alone
    if (round.timed_together_count != 0ULL)
    {
        // the queries of one round are far below 2^32
        run_channel_put_many(round.timed_together, (unsigned int)round.timed_together_count);
        s_round_processes += 1ULL;
    }
    for (unsigned long long at = 0ULL; at < round.timed_count; at += 1ULL)
    {
        run_channel_put(round.timed[at]);
        s_round_processes += 1ULL;
    }
    static KqrSample s_sample;
    for (unsigned long long at = 0ULL; at < (round.timed_count + round.timed_together_count); at += 1ULL)
    {
        const RunQuestion *const question =
            (at < round.timed_count) ? round.timed[at] : round.timed_together[at - round.timed_count];
        const unsigned int answer = answer_recorded(question);
        if (answer != KQR_ANSWER_COUNT)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sample, .bytes = EMBED_SIZEOF(s_sample), .val = 0);
            s_sample.identity = question_numbered(question);
            s_sample.answer = answer;
            s_sample.nanoseconds = question->nanoseconds;
            s_sample.launched = (question->max != 0ULL) ? 1 : 0;
            s_sample.least = question->least;
            s_sample.max = question->max;
            VerbaLinea buffer_line = mmgr_line_over(s_sample.refusal, EMBED_SIZEOF(s_sample.refusal));
            mmgr_line_put(&buffer_line, (answer == KQR_ANSWERS) ? "" : question->refused);
            (void)mmgr_line_finish(&buffer_line);
            kqr_sample(&s_query_record, &s_sample);
        }
    }
    static KqrQuery s_stored;
    for (unsigned long long at = 0ULL; at < round.first_count; at += 1ULL)
    {
        const RunQuestion *const question = round.firsts[at].question;
        const unsigned int answer = (question != EMBED_NULL) ? answer_recorded(question) : KQR_ANSWER_COUNT;
        if (answer == KQR_ANSWER_COUNT)
        {
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_stored, .bytes = EMBED_SIZEOF(s_stored), .val = 0);
        s_stored.identity = round.firsts[at].identity;
        s_stored.answer = answer;
        if (answer == KQR_ANSWERS)
        {
            for (unsigned int place = 0u; (place < question->cases) && (place < KQR_WORDS); place += 1u)
            {
                s_stored.word[place] = question->answered[place];
                s_stored.words += 1u;
            }
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(s_stored.refusal, EMBED_SIZEOF(s_stored.refusal));
            mmgr_line_put(&buffer_line, question->refused);
            (void)mmgr_line_finish(&buffer_line);
        }
        kqr_store(&s_query_record, &s_stored);
    }
    for (unsigned long long at = 0ULL; at < round.copy_count; at += 1ULL)
    {
        const QueryCopy copy = round.copies[at];
        copy.copy->outcome = copy.first->outcome;
        VerbaLinea buffer_line = mmgr_line_over(copy.copy->refused, EMBED_SIZEOF(copy.copy->refused));
        mmgr_line_put(&buffer_line, copy.first->refused);
        (void)mmgr_line_finish(&buffer_line);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy.copy->answered, .src = copy.first->answered,
                   .bytes = (embed_word)copy.copy->cases * EMBED_SIZEOF(copy.copy->answered[0]));
    }
    query_round_ended(&round);
}

// The queries `questions`, `count` of them, each dangerous where `dangerous` specifies, answered through the query
// record. On a pair's own thread they go to the round and the thread waits on them. On the thread that carries the
// queries the call answers them at once. A timed query, the only one a mode means to query again, goes every time
static void queries_carried(RunQuestion *const *questions, const int *dangerous, unsigned int count)
{
    if (t_pair < 0)
    {
        CarriedQueries carried;
        platform_array_begun(&carried, EMBED_SIZEOF(CarriedQuery), platform_place_g_program_owner,
                             PLATFORM_TIER_TEMPORARY);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const CarriedQuery query = {questions[at], (dangerous != EMBED_NULL) ? dangerous[at] : 0};
            (void)platform_array_appended(&carried, &query);
        }
        queries_answered(&carried);
        platform_array_ended(&carried);
        return;
    }
    // the pair's own list of the round, which the thread that carries the queries reads while this thread waits
    CarriedQueries *const round = (CarriedQueries *)platform_array_at(&s_round_queries, (unsigned long long)t_pair);
    (void)platform_array_counted(round, 0ULL);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CarriedQuery query = {questions[at], (dangerous != EMBED_NULL) ? dangerous[at] : 0};
        (void)platform_array_appended(round, &query);
    }
    const int pair = t_pair;
    identity_turn_given(-1);
    identity_turn_awaited(pair);
}

// The host's answer to a case as a bracket `[down, up]` around the exact value at the result's width, and whether the
// part's answer `answered` falls in it. 1 where it does, 0 where it does not, and -1 where the host gives no bracket.
// An integer case is a bracket of one word, `down`, and is true where the part answers that word. A floating case is a
// bracket of two ends, `down:up`, the two values of the result's type nearest the exact one. It is true where the part
// answers either end, and the end it takes is its rounding. A case the host's C leaves undefined is `-` and gates
// nothing
int bracket_contains(const char *host, unsigned long long answered)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = host, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                   .ci = EMBED_FALSE))
    {
        return -1;
    }
    const char *const colon =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = host, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ':');
    char down_text[64] = {0};
    // the colon lies at or past the host's start
    const embed_word down_length = (colon != EMBED_NULL)
                                       ? (embed_word)(colon - host)
                                       : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = host, .cap = 63u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = down_text, .src = host, .bytes = (down_length < 63u) ? down_length : 63u);
    const unsigned long long down =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = down_text, .end = EMBED_NULL, .base = 16);
    const unsigned long long up = (colon == EMBED_NULL) ? down
                                                        : EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                     .src = colon + 1, .end = EMBED_NULL, .base = 16);
    return ((answered == down) || (answered == up)) ? 1 : 0;
}

// The writings of the part (Open 1). The forms of the machine file put at the probe place and read against
// every relation. Then the arrangements of the .kdm and of the descent written from the writings found and put at their
// operator's link. Last, the ruleset's words of one precept looked for among the writings found

// the cases a form goes over, one thread each, and the relations the mode reads a form against
#define WRITINGS_CASES 256u
#define WRITINGS_RELATIONS 64u

// the questions of one round at max. A question holds every case the channel can carry and is near 160 KB
#define WRITINGS_ROUND 64u

// the bytes of a form's text with its places filled, its terminator among them
#define WRITINGS_TEXT 256u

// the bytes of one instruction's encoding
#define WRITINGS_ENCODING 16u

// a put or a writing that is not
#define WRITINGS_NONE 0xffffffffu

#define WRITINGS_ANCHOR_TEXT(name_, text_, words_, measured_) text_,
#define WRITINGS_ANCHOR_WORDS(name_, text_, words_, measured_) words_,
#define WRITINGS_PRECEPT_TEXT(name_, text_, arity_) text_,
#define WRITINGS_PRECEPT_ARITY(name_, text_, arity_) arity_,
static const char *const s_writings_anchor_text[] = {LADDER_ANCHORS(WRITINGS_ANCHOR_TEXT)};
static const unsigned int s_writings_anchor_words[] = {LADDER_ANCHORS(WRITINGS_ANCHOR_WORDS)};
static const char *const s_writings_precept_text[] = {PRECEPTS(WRITINGS_PRECEPT_TEXT)};
static const unsigned int s_writings_precept_arity[] = {PRECEPTS(WRITINGS_PRECEPT_ARITY)};
#undef WRITINGS_ANCHOR_TEXT
#undef WRITINGS_ANCHOR_WORDS
#undef WRITINGS_PRECEPT_TEXT
#undef WRITINGS_PRECEPT_ARITY

// What the mode reads a form against: a relation of the ladder, which ladder_answer answers, or a precept of the
// alphabet, which precept_applied answers. Then the word it gives each case
struct WritingsRelation
{
    const char *name;
    int precept;
    unsigned int which;
    unsigned int expected[WRITINGS_CASES];
};

// One form put at the probe place: its row of the blob, its truth table and the assignment of its register sources.
// Then its text and its encoding, and 1 where the part answered every case. Then a bit for each relation that it gave
// every case the word of, and the reason where it did not run
struct WritingsPut
{
    unsigned int row;
    unsigned int value;
    unsigned int assignment;
    char text[WRITINGS_TEXT];
    unsigned char encoding[WRITINGS_ENCODING];
    int encoded;
    int ran;
    unsigned long long agreed;
    char refused[128];
};

// What the mode holds while it runs. The rows of the blob and the puts, each a cell of the temporary tier taken once
// at its count. The cases and the relations. The first put that gives every case each precept's word, WRITINGS_NONE
// where none does. The registers of the case's two words and of zero. Then the tables, the queries counted, and
// whether the run is dry
struct WritingsHeld
{
    WritingsBlobRow *row;
    unsigned long long row_count;
    WritingsPut *put;
    unsigned long long put_count;
    unsigned int case_word[WRITINGS_CASES][2];
    unsigned int cases;
    WritingsRelation relation[WRITINGS_RELATIONS];
    unsigned int relations;
    unsigned int found[PRECEPT_COUNT];
    IdentityName first;
    IdentityName second;
    IdentityName zero;
    RunWritten writings;
    RunWritten chains;
    RunWritten descent;
    RunWritten krs;
    unsigned long long queries;
    int dry;
};

static WritingsHeld s_writings;

// a line on the output stream: the mode's name, then `first`, then `second`
static void writings_said(const char *first, const char *second)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity writings: ");
    mmgr_line_put(output_line, first);
    mmgr_line_put(output_line, second);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// 1 where the ladder's relation `anchor` follows from two words. A measure's answer is the system's, and no form gives
// it. A relation of other than two words does not fit the two words of a case
static int writings_anchor_fits(unsigned int anchor)
{
    return (s_ladder_measured[anchor] == 0) && (s_writings_anchor_words[anchor] == 2u);
}

// The cases each form goes over. The ladder's own two-word cases come first. Then the words that a width turns on,
// against the counts that a shift turns on. Then words drawn as chain_build draws its sweep, to fill the cases. The
// ladder's cases are small words, and a form can agree with a relation on small words alone. The drawn words tell such
// a form apart
static void writings_cases(WritingsHeld *held)
{
    static const unsigned int s_edge_words[] = {0u, 1u, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    static const unsigned int s_edge_counts[] = {0u, 1u, 31u, 32u, 33u, 0xffffffffu};
    held->cases = 0u;
    for (unsigned int at = 0u; (at < LADDER_CASE_COUNT) && (held->cases < WRITINGS_CASES); at += 1u)
    {
        const LadderQuestion *const question = &s_ladder_cases[at];
        if (writings_anchor_fits(question->anchor) && (question->words == 2u))
        {
            held->case_word[held->cases][0] = question->word[0];
            held->case_word[held->cases][1] = question->word[1];
            held->cases += 1u;
        }
    }
    for (unsigned int word = 0u; word < (EMBED_SIZEOF(s_edge_words) / EMBED_SIZEOF(s_edge_words[0])); word += 1u)
    {
        for (unsigned int count = 0u; count < (EMBED_SIZEOF(s_edge_counts) / EMBED_SIZEOF(s_edge_counts[0]));
             count += 1u)
        {
            if (held->cases < WRITINGS_CASES)
            {
                held->case_word[held->cases][0] = s_edge_words[word];
                held->case_word[held->cases][1] = s_edge_counts[count];
                held->cases += 1u;
            }
        }
    }
    unsigned int state = 0x9e3779b9u;
    while (held->cases < WRITINGS_CASES)
    {
        held->case_word[held->cases][0] = ladder_swept(&state);
        held->case_word[held->cases][1] = ladder_swept(&state);
        held->cases += 1u;
    }
}

// The relations the mode reads a form against, each with the word it gives every case. Every ladder relation that
// follows from two words comes first. Then every precept that carries a word from one word or two. NOP, ERR and the
// branches carry none
static void writings_relations(WritingsHeld *held)
{
    held->relations = 0u;
    for (unsigned int anchor = 0u; anchor < LADDER_ANCHOR_COUNT; anchor += 1u)
    {
        if (writings_anchor_fits(anchor) && (held->relations < WRITINGS_RELATIONS))
        {
            WritingsRelation *const relation = &held->relation[held->relations];
            relation->name = s_writings_anchor_text[anchor];
            relation->precept = 0;
            relation->which = anchor;
            held->relations += 1u;
        }
    }
    for (unsigned int precept = 0u; precept < PRECEPT_COUNT; precept += 1u)
    {
        const int carries = (precept != PRECEPT_NOP) && (precept != PRECEPT_ERR) && (precept != PRECEPT_BRA) &&
                            (precept != PRECEPT_JCC) && (s_writings_precept_arity[precept] != 0u);
        if (carries && (held->relations < WRITINGS_RELATIONS))
        {
            WritingsRelation *const relation = &held->relation[held->relations];
            relation->name = s_writings_precept_text[precept];
            relation->precept = 1;
            relation->which = precept;
            held->relations += 1u;
        }
    }
    for (unsigned int at = 0u; at < held->relations; at += 1u)
    {
        WritingsRelation *const relation = &held->relation[at];
        for (unsigned int each = 0u; each < held->cases; each += 1u)
        {
            const unsigned int *const word = held->case_word[each];
            unsigned int answered = 0u;
            if (relation->precept)
            {
                // a precept's index is below PRECEPT_COUNT, which an unsigned char holds
                answered = precept_applied((unsigned char)relation->which, word[0], word[1]);
            }
            else
            {
                (void)ladder_answer(relation->which, word, 2u, &answered);
            }
            relation->expected[each] = answered;
        }
    }
}

// the source `source` of an assignment, a number in base three with the first source its lowest digit. 0 is the first
// word, 1 the second and 2 zero
static unsigned int writings_digit(unsigned int assignment, unsigned int source)
{
    for (unsigned int at = 0u; at < source; at += 1u)
    {
        assignment /= 3u;
    }
    return assignment % 3u;
}

// the assignment that gives the first source the first word, the second source the second, and zero to each past them
static unsigned int writings_in_order(unsigned int sources)
{
    unsigned int assignment = 0u;
    unsigned int place = 1u;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        assignment += ((source == 0u) ? 0u : ((source == 1u) ? 1u : 2u)) * place;
        place *= 3u;
    }
    return assignment;
}

// 1 where `assignment` gives a source the digit `digit`
static int writings_reads(unsigned int assignment, unsigned int sources, unsigned int digit)
{
    int reads = 0;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        reads = reads || (writings_digit(assignment, source) == digit);
    }
    return reads;
}

// the count of assignments of a row with `sources` register sources
static unsigned int writings_assignments(unsigned int sources)
{
    unsigned int assignments = 1u;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        assignments *= 3u;
    }
    return assignments;
}

// 1 where the search puts `row` with the truth table `value` and the assignment `assignment`. A row that holds a truth
// table goes with every value of it and its sources in order. A table over three inputs holds every order of them. Any
// other row goes with every assignment of the two words and zero that gives both words, and in order
static int writings_kept(const WritingsBlobRow *row, unsigned int assignment)
{
    const int in_order = assignment == writings_in_order(row->sources);
    const int both = writings_reads(assignment, row->sources, 0u) && writings_reads(assignment, row->sources, 1u);
    return in_order || ((row->table == 0u) && both);
}

// The text of `row` onto `line`, each place filled. The result `{0}` is `result`. Each register source `{n}` is the
// name of its digit in `assignment` from `given`. The truth table `{t}` is `value`
static void writings_filled(const WritingsBlobRow *row, unsigned int value, unsigned int assignment, const char *result,
                            const char *const *given, VerbaLinea *line)
{
    const char *walk = row->text;
    const char *const end =
        row->text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->text, .cap = EMBED_SIZEOF(row->text));
    while (walk < end)
    {
        const char *const brace = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = walk, .cap = (embed_word)(end - walk),
                                             .byte = (unsigned char)'{');
        const char *const cut = (brace != EMBED_NULL) ? brace : end;
        (void)mmgr_line_put_n(line, walk, (embed_word)(cut - walk));
        walk = cut;
        if (brace == EMBED_NULL)
        {
            continue;
        }
        const char place = ((brace + 2) < end) && (brace[2] == '}') ? brace[1] : '\0';
        const int source_place =
            (place >= WRITINGS_BLOB_SOURCE) && (place < (char)(WRITINGS_BLOB_SOURCE + WRITINGS_BLOB_SOURCES));
        if ((place != WRITINGS_BLOB_RESULT) && (place != WRITINGS_BLOB_TABLE) && !source_place)
        {
            mmgr_line_ch(line, '{');
            walk = brace + 1;
            continue;
        }
        if (place == WRITINGS_BLOB_RESULT)
        {
            mmgr_line_put(line, result);
        }
        else if (place == WRITINGS_BLOB_TABLE)
        {
            mmgr_line_put(line, "0x");
            mmgr_line_hex(line, value, 2u);
        }
        else
        {
            // a source's place is a digit from WRITINGS_BLOB_SOURCE on, below WRITINGS_BLOB_SOURCES
            const unsigned int source = (unsigned int)(place - WRITINGS_BLOB_SOURCE);
            mmgr_line_put(line, given[writings_digit(assignment, source)]);
        }
        walk = brace + 3;
    }
}

// the word of the row `run answers <k> <question>` of the .ksc at `ksc` whose question is `question`, or `none`
static unsigned int writings_ksc_word(const char *ksc, const char *question, unsigned int none)
{
    KscFile file = {};
    static KscRow s_row;
    unsigned int word = none;
    ksc_read(&file, ksc);
    KfileLinesWalk walk = {};
    for (unsigned int at = 0u; at < file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&file, &walk, at), "run", &s_row) && identity_same(s_row.answer, "answers") &&
            identity_same(s_row.question, question))
        {
            // the row's word is a place or a register, at max eight hex digits
            word = (unsigned int)s_row.value;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&file);
    return word;
}

// The rows of the blob `name` and the puts of each, into `held`, each a cell taken once at its count. The call counts
// the puts first. 1, or 0 where the run holds no such blob or the pool cannot meet a cell
static int writings_puts_taken(const char *name, WritingsHeld *held)
{
    const unsigned char *blob = EMBED_NULL;
    unsigned long long blob_size = 0ULL;
    if (!qry_member_blob(name, &blob, &blob_size, EMBED_NULL) || (blob_size < EMBED_SIZEOF(WritingsBlobRow)))
    {
        return 0;
    }
    const unsigned long long row_count = blob_size / EMBED_SIZEOF(WritingsBlobRow);
    held->row = (WritingsBlobRow *)platform_cell_cleared(row_count, EMBED_SIZEOF(WritingsBlobRow),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (held->row == EMBED_NULL)
    {
        return 0;
    }
    // the blob's rows are its bytes, which an embed_word counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = held->row, .src = blob,
               .bytes = (embed_word)(row_count * EMBED_SIZEOF(WritingsBlobRow)));
    held->row_count = row_count;
    unsigned long long count = 0ULL;
    for (unsigned long long at = 0ULL; at < row_count; at += 1ULL)
    {
        WritingsBlobRow *const row = &held->row[at];
        row->text[EMBED_SIZEOF(row->text) - 1u] = '\0';
        row->sources = (row->sources <= WRITINGS_BLOB_SOURCES) ? row->sources : 0u;
        const unsigned int values = (row->table != 0u) ? 256u : 1u;
        const unsigned int assignments = writings_assignments(row->sources);
        for (unsigned int assignment = 0u; (row->sources != 0u) && (assignment < assignments); assignment += 1u)
        {
            count += writings_kept(row, assignment) ? values : 0ULL;
        }
    }
    held->put = (WritingsPut *)platform_cell_cleared((count != 0ULL) ? count : 1ULL, EMBED_SIZEOF(WritingsPut),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (held->put == EMBED_NULL)
    {
        return 0;
    }
    const char *const given[3] = {held->first.text, held->second.text, held->zero.text};
    for (unsigned long long at = 0ULL; at < row_count; at += 1ULL)
    {
        const WritingsBlobRow *const row = &held->row[at];
        const unsigned int values = (row->table != 0u) ? 256u : 1u;
        const unsigned int assignments = writings_assignments(row->sources);
        for (unsigned int assignment = 0u; (row->sources != 0u) && (assignment < assignments); assignment += 1u)
        {
            for (unsigned int value = 0u; writings_kept(row, assignment) && (value < values); value += 1u)
            {
                WritingsPut *const put = &held->put[held->put_count];
                // a row's place among the rows is far below 2^32
                put->row = (unsigned int)at;
                put->value = value;
                put->assignment = assignment;
                VerbaLinea text_line = mmgr_line_over(put->text, EMBED_SIZEOF(put->text));
                writings_filled(row, value, assignment, held->second.text, given, &text_line);
                (void)mmgr_line_finish(&text_line);
                held->put_count += 1ULL;
            }
        }
    }
    return 1;
}

// 1 where `refused`, what the carrier reported, notes a dry run
static int writings_dry(const char *refused)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = "skipped dry", .ci = EMBED_FALSE);
}

// The puts from `first`, `count` of them, assembled, each put as one encoding at `probe` of `kernel` and read. Each put
// that ran gets the relations it gives every case the word of
static void writings_round(const char *machine_path, const IdentityCode *kernel, unsigned int probe,
                           unsigned int registers, const RunQuestion *question, unsigned long long first,
                           unsigned int count, PlatformArray *questions, WritingsHeld *held)
{
    const char *texts[WRITINGS_ROUND];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        texts[at] = held->put[first + at].text;
    }
    PlatformArray codes;
    platform_array_begun(&codes, EMBED_SIZEOF(IdentityCode), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    vendor_assembled(machine_path, texts, count, &codes);
    IdentityCode variants[WRITINGS_ROUND];
    unsigned int places[WRITINGS_ROUND];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        WritingsPut *const put = &held->put[first + at];
        identity_code_begun(&variants[at], PLATFORM_TIER_TEMPORARY);
        places[at] = probe;
        const IdentityCode *const code = (const IdentityCode *)platform_array_at(&codes, at);
        put->encoded = (code != EMBED_NULL) && (code->count == WRITINGS_ENCODING);
        if (!put->encoded)
        {
            (void)identity_name_set(put->refused, EMBED_SIZEOF(put->refused), "unassembled",
                                    PLATFORM_TEXT_TO_TERMINATOR);
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = put->encoding, .src = code->cell, .bytes = WRITINGS_ENCODING);
        (void)identity_code_copied(&variants[at], kernel);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = (unsigned char *)variants[at].cell + (probe * WRITINGS_ENCODING),
                   .src = put->encoding, .bytes = WRITINGS_ENCODING);
    }
    identity_codes_ended(&codes);
    cuts_queried(variants, count, EMBED_NULL, places, question, &held->queries, registers, questions);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        WritingsPut *const put = &held->put[first + at];
        const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, at);
        platform_array_ended(&variants[at]);
        if (!put->encoded || (answer == EMBED_NULL))
        {
            continue;
        }
        if (answer->outcome != RUN_ANSWERED)
        {
            VerbaLinea refused_line = mmgr_line_over(put->refused, EMBED_SIZEOF(put->refused));
            mmgr_line_put(&refused_line, "refused ");
            mmgr_line_put(&refused_line, answer->refused);
            (void)mmgr_line_finish(&refused_line);
            held->dry = held->dry || writings_dry(answer->refused);
            continue;
        }
        put->ran = 1;
        for (unsigned int relation = 0u; relation < held->relations; relation += 1u)
        {
            int agreed = 1;
            for (unsigned int each = 0u; agreed && (each < held->cases); each += 1u)
            {
                agreed = (answer->answered[each] & 0xffffffffULL) == held->relation[relation].expected[each];
            }
            held->put[first + at].agreed |= agreed ? (1ULL << relation) : 0ULL;
        }
    }
}

// Each put that ran, written onto the table writings.txt with the relations it gives every case the word of. Then each
// relation's count of writings and its first. The first put of each precept goes into `held->found`. A precept of one
// operand takes the first put that reads no second word
static void writings_written(WritingsHeld *held)
{
    for (unsigned int precept = 0u; precept < PRECEPT_COUNT; precept += 1u)
    {
        held->found[precept] = WRITINGS_NONE;
    }
    VerbaLinea *const line = &held->writings.text.line;
    for (unsigned long long at = 0ULL; at < held->put_count; at += 1ULL)
    {
        const WritingsPut *const put = &held->put[at];
        mmgr_line_put(line, put->text);
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, put->ran ? "ran" : ((put->refused[0] != '\0') ? put->refused : "not put"));
        for (unsigned int relation = 0u; relation < held->relations; relation += 1u)
        {
            if ((put->agreed & (1ULL << relation)) == 0ULL)
            {
                continue;
            }
            mmgr_line_ch(line, ' ');
            mmgr_line_put(line, held->relation[relation].name);
            const WritingsRelation *const read = &held->relation[relation];
            const unsigned int sources = held->row[put->row].sources;
            const int fits = read->precept && ((s_writings_precept_arity[read->which] == 2u) ||
                                               !writings_reads(put->assignment, sources, 1u));
            if (fits && (held->found[read->which] == WRITINGS_NONE))
            {
                // a put's place among the puts is far below 2^32
                held->found[read->which] = (unsigned int)at;
            }
        }
        mmgr_line_ch(line, '\n');
    }
    for (unsigned int relation = 0u; relation < held->relations; relation += 1u)
    {
        unsigned long long count = 0ULL;
        unsigned long long first = WRITINGS_NONE;
        for (unsigned long long at = 0ULL; at < held->put_count; at += 1ULL)
        {
            const int agreed = (held->put[at].agreed & (1ULL << relation)) != 0ULL;
            count += agreed ? 1ULL : 0ULL;
            first = (agreed && (first == WRITINGS_NONE)) ? at : first;
        }
        mmgr_line_put(line, "relation ");
        mmgr_line_put(line, held->relation[relation].name);
        mmgr_line_put(line, ": ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " writings");
        mmgr_line_put(line, (first != WRITINGS_NONE) ? ", the first " : "");
        mmgr_line_put(line, (first != WRITINGS_NONE) ? held->put[first].text : "");
        mmgr_line_ch(line, '\n');
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, held->relation[relation].name, 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " writings");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// The arrangement `tree` written from the writings found onto `out`, a line a node. Each node is the first writing of
// its precept, its result the register of its own numbered from `next` on, and the root's `to`. A source of the first
// word is the node's left child, of the second its right, and zero is `zero`. A leaf is the operand at its place of
// the `count` at `operands`, zero for a word of zeroes and `ones` for a word of ones. 1, or 0 and nothing put where a
// precept has no writing found
static int writings_arrangement_written(const WritingsHeld *held, const Ruleset *sass, const PreceptTree *tree,
                                        const char *const *operands, unsigned int count, const char *ones,
                                        const char *to, unsigned int next, PlatformText *out)
{
    IdentityName lines[PRECEPT_NODES];
    PlatformText written;
    identity_text_begun(&written);
    int whole = 1;
    for (unsigned int at = 0u; whole && (at < tree->count); at += 1u)
    {
        const PreceptNode node = tree->node[at];
        const unsigned int found = (node.precept < PRECEPT_COUNT) ? held->found[node.precept] : WRITINGS_NONE;
        if (found == WRITINGS_NONE)
        {
            whole = 0;
            continue;
        }
        if ((at + 1u) == tree->count)
        {
            (void)IDENTITY_SET_TEXT(lines[at], to);
        }
        else
        {
            lines[at] = ruleset_register_name(sass, "file", next + at);
        }
        const char *given[3] = {held->zero.text, held->zero.text, held->zero.text};
        const unsigned char child[2] = {node.left, node.right};
        for (unsigned int which = 0u; whole && (which < 2u); which += 1u)
        {
            const unsigned char leaf = child[which];
            const unsigned int place = (unsigned int)(leaf - PRECEPT_ARG);
            const int argument = (leaf >= PRECEPT_ARG) && (leaf != PRECEPT_ZERO) && (leaf != PRECEPT_ONES) &&
                                 (leaf != PRECEPT_NONE) && (place < count);
            const int known = (leaf == PRECEPT_NONE) || (leaf == PRECEPT_ZERO) ||
                              ((leaf == PRECEPT_ONES) && (ones[0] != '\0')) || argument || (leaf < at);
            whole = whole && known;
            given[which] = !known                   ? held->zero.text
                           : (leaf == PRECEPT_NONE) ? held->zero.text
                           : (leaf == PRECEPT_ZERO) ? held->zero.text
                           : (leaf == PRECEPT_ONES) ? ones
                           : argument               ? operands[place]
                                                    : lines[leaf].text;
        }
        const WritingsPut *const put = &held->put[found];
        mmgr_line_ch(&written.line, '\t');
        writings_filled(&held->row[put->row], put->value, put->assignment, lines[at].text, given, &written.line);
        mmgr_line_put(&written.line, ";\n");
    }
    whole = whole && (mmgr_line_ok(&written.line) != 0);
    if (whole)
    {
        identity_text_put(out, &written);
    }
    platform_text_ended(&written);
    return whole;
}

// One operator's link and what each arrangement at it takes: the chain and the chain's text before and after the link.
// Then the lines that write a word of ones. Each text is of the temporary tier, and writings_at_ended gives it back
struct WritingsAt
{
    OperatorLink link;
    const CarrierChain *chain;
    PlatformText before;
    PlatformText ones;
    IdentityName ones_name;
    int linked;
};

static void writings_at_ended(WritingsAt *at)
{
    platform_text_ended(&at->ones);
    platform_text_ended(&at->before);
    platform_text_ended(&at->link.clock_cut);
}

// The link of `operator_name`, for the `own_count` rows of `rows` at `own`, into `at`. The ones go to the first
// register past the chain's own, written from the writing found for NOT over zero
static void writings_at_found(const WritingsHeld *held, const Ruleset *sass, const Carriers *carriers,
                              unsigned long seed, const char *operator_name, const CostRows *rows,
                              const unsigned long long *own, unsigned long long own_count, WritingsAt *at)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &at->link, .bytes = EMBED_SIZEOF(at->link), .val = 0);
    identity_text_begun(&at->before);
    identity_text_begun(&at->ones);
    at->chain = EMBED_NULL;
    at->linked = operator_link(sass, carriers, seed, operator_name, rows, own, own_count, &at->link);
    at->chain = at->linked ? carrier_chain_of(carriers, at->link.link.chain.text) : EMBED_NULL;
    at->linked = at->linked && (at->chain != EMBED_NULL);
    if (!at->linked)
    {
        return;
    }
    (void)mmgr_line_put_n(&at->before.line, at->chain->text, (embed_word)at->link.link.group[0].from);
    at->ones_name = ruleset_register_name(sass, "file", at->link.base);
    PreceptTree ones_tree;
    ones_tree.count = 1u;
    const PreceptNode ones_node = {PRECEPT_NOT, PRECEPT_ZERO, PRECEPT_NONE};
    ones_tree.node[0] = ones_node;
    (void)writings_arrangement_written(held, sass, &ones_tree, EMBED_NULL, 0u, "", at->ones_name.text,
                                       at->link.base + 4u, &at->ones);
}

// `tree` written at the link of `at` into the whole chain's text onto `whole_text`: 1, or 0 and nothing put where a
// precept of it has no writing found
static int writings_at_written(const WritingsHeld *held, const Ruleset *sass, WritingsAt *at, const PreceptTree *tree,
                               PlatformText *whole_text)
{
    const char *const ones_bytes = platform_text_bytes(&at->ones);
    const char *const ones = ((ones_bytes != EMBED_NULL) && (ones_bytes[0] != '\0')) ? at->ones_name.text : "";
    const char *const operands[2] = {at->link.operands[0].text, at->link.operands[1].text};
    PlatformText located;
    identity_text_begun(&located);
    const int written = writings_arrangement_written(held, sass, tree, operands, 2u, ones, at->link.to.text,
                                                     at->link.base + 4u, &located);
    if (written)
    {
        const char *const before = platform_text_bytes(&at->before);
        mmgr_line_put(&whole_text->line, (before != EMBED_NULL) ? before : "");
        mmgr_line_put(&whole_text->line, (ones_bytes != EMBED_NULL) ? ones_bytes : "");
        identity_text_put(whole_text, &located);
        mmgr_line_put(&whole_text->line, at->chain->text + at->link.link.group[0].to);
    }
    platform_text_ended(&located);
    return written;
}

// The `count` texts at `texts` assembled and put over the cases of `question`, each with `mark` registers declared.
// Each question goes into `questions` in their order. A text that is empty or does not assemble goes unqueried, its
// question's outcome RUN_NO_CHANNEL
static void writings_texts_put(const char *machine_path, const char *const *texts, unsigned int count,
                               const RunQuestion *question, unsigned int mark, PlatformArray *questions,
                               WritingsHeld *held)
{
    PlatformArray codes;
    platform_array_begun(&codes, EMBED_SIZEOF(IdentityCode), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    vendor_assembled(machine_path, texts, count, &codes);
    IdentityCode round[WRITINGS_ROUND];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        identity_code_begun(&round[at], PLATFORM_TIER_TEMPORARY);
        const IdentityCode *const code = (const IdentityCode *)platform_array_at(&codes, at);
        if ((texts[at][0] != '\0') && (code != EMBED_NULL))
        {
            (void)identity_code_copied(&round[at], code);
        }
    }
    identity_codes_ended(&codes);
    cuts_queried(round, count, EMBED_NULL, EMBED_NULL, question, &held->queries, mark, questions);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        RunQuestion *const answer = (RunQuestion *)platform_array_at(questions, at);
        if ((answer != EMBED_NULL) && (round[at].count == 0ULL))
        {
            answer->outcome = RUN_NO_CHANNEL;
            (void)identity_name_set(answer->refused, EMBED_SIZEOF(answer->refused), "unassembled",
                                    PLATFORM_TEXT_TO_TERMINATOR);
        }
        held->dry =
            held->dry || ((answer != EMBED_NULL) && (answer->outcome != RUN_ANSWERED) && writings_dry(answer->refused));
        platform_array_ended(&round[at]);
    }
}

// the places of the host's cases that stall_cases puts
static unsigned int s_writings_places[RUN_CASES_MAX];

// Each arrangement of the .kdm written from the writings found, at its operator's link over the host's cases. The
// check holds it against the host's answers for the link's chain. Each verdict goes onto the table chains.txt
static void writings_chains(const Ruleset *sass, const char *machine_path, const Carriers *carriers,
                            const HostAnswers *host, unsigned long seed, CostRows *rows, PlatformArray *questions,
                            WritingsHeld *held)
{
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.place = RUN_PLACE_NONE;
    stall_cases(&s_question, s_writings_places);
    unsigned long long alike = 0ULL;
    unsigned long long apart = 0ULL;
    for (unsigned long long first = 0ULL; (first < rows->row_count) && !held->dry;)
    {
        const unsigned long long end = operator_end(rows, first);
        const unsigned long long *const own = &rows->by_operator[first];
        const unsigned long long own_count = end - first;
        first = end;
        static WritingsAt s_at;
        writings_at_found(held, sass, carriers, seed, rows->row[own[0]].field[0].text, rows, own, own_count, &s_at);
        const HostCases *const cases = s_at.linked ? host_cases_of(host, s_at.link.link.chain.text) : EMBED_NULL;
        for (unsigned long long at = 0ULL; at < own_count; at += WRITINGS_ROUND)
        {
            const unsigned int count =
                (unsigned int)(((own_count - at) < WRITINGS_ROUND) ? (own_count - at) : WRITINGS_ROUND);
            PlatformText whole[WRITINGS_ROUND];
            const char *texts[WRITINGS_ROUND];
            for (unsigned int each = 0u; each < count; each += 1u)
            {
                CostRow *const row = &rows->row[own[at + each]];
                identity_text_begun(&whole[each]);
                if ((row->verdict.text[0] == '\0') && !s_at.linked)
                {
                    (void)IDENTITY_SET_TEXT(row->verdict, "no link");
                }
                if ((row->verdict.text[0] == '\0') && !writings_at_written(held, sass, &s_at, &row->tree, &whole[each]))
                {
                    (void)IDENTITY_SET_TEXT(row->verdict, "unwritable");
                }
                const char *const bytes = platform_text_bytes(&whole[each]);
                texts[each] = ((row->verdict.text[0] == '\0') && (bytes != EMBED_NULL)) ? bytes : "";
            }
            writings_texts_put(machine_path, texts, count, &s_question, s_at.link.base + 4u + PRECEPT_NODES, questions,
                               held);
            for (unsigned int each = 0u; each < count; each += 1u)
            {
                CostRow *const row = &rows->row[own[at + each]];
                const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, each);
                platform_text_ended(&whole[each]);
                if ((row->verdict.text[0] != '\0') || (answer == EMBED_NULL))
                {
                    continue;
                }
                if (answer->outcome != RUN_ANSWERED)
                {
                    VerbaLinea verdict_line = mmgr_line_over(row->verdict.text, EMBED_SIZEOF(row->verdict.text));
                    mmgr_line_put(&verdict_line, "refused ");
                    mmgr_line_put(&verdict_line, answer->refused);
                    (void)mmgr_line_finish(&verdict_line);
                    continue;
                }
                for (unsigned int place = 0u; (row->verdict.text[0] == '\0') && (place < s_question.cases); place += 1u)
                {
                    const unsigned int case_at = s_writings_places[place];
                    if ((cases == EMBED_NULL) ||
                        (bracket_contains(host_case(cases, case_at), answer->answered[place]) == 0))
                    {
                        VerbaLinea verdict_line = mmgr_line_over(row->verdict.text, EMBED_SIZEOF(row->verdict.text));
                        mmgr_line_put(&verdict_line, "apart at case ");
                        mmgr_line_decimal(&verdict_line, case_at, 1u);
                        (void)mmgr_line_finish(&verdict_line);
                    }
                }
                if (row->verdict.text[0] == '\0')
                {
                    (void)IDENTITY_SET_TEXT(row->verdict, "alike");
                }
            }
        }
        writings_at_ended(&s_at);
    }
    VerbaLinea *const line = &held->chains.text.line;
    for (unsigned long long at = 0ULL; at < rows->row_count; at += 1ULL)
    {
        const CostRow *const row = &rows->row[rows->by_operator[at]];
        alike += identity_same(row->verdict.text, "alike") ? 1ULL : 0ULL;
        apart += identity_has(row->verdict.text, "apart") ? 1ULL : 0ULL;
        mmgr_line_put(line, row->field[0].text);
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, row->field[2].text);
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, (row->verdict.text[0] != '\0') ? row->verdict.text : "not put");
        mmgr_line_ch(line, '\n');
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  chains: ");
    mmgr_line_decimal(output_line, rows->row_count, 1u);
    mmgr_line_put(output_line, " arrangements, ");
    mmgr_line_decimal(output_line, alike, 1u);
    mmgr_line_put(output_line, " alike with the host, ");
    mmgr_line_decimal(output_line, apart, 1u);
    mmgr_line_put(output_line, " apart");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// One relation's descent put to the part: each arrangement written from the writings found at the relation's link.
// It goes over the cases that the descent placed, with each word in the chain's operand of the same order. The part
// locates an arrangement where the low word of its answer is the relation's word on every case. The link's own form
// goes first, the check that the chain answers the relation over the two words. Each verdict that differs from the
// descent's goes onto the table descent.txt, then the relation's counts
static void writings_descent_one(unsigned int anchor, const Ruleset *sass, const char *machine_path,
                                 const Carriers *carriers, unsigned long seed, PlatformArray *questions,
                                 WritingsHeld *held)
{
    static DescentPlaced s_descent;
    static CostRow s_row;
    const unsigned int arrangements = descent_placed(anchor, &s_descent);
    const char *const name = s_writings_anchor_text[anchor];
    VerbaLinea *const line = &held->descent.text.line;
    if ((arrangements == 0u) || (s_descent.placed == 0u))
    {
        mmgr_line_put(line, name);
        mmgr_line_put(line, ": the descent placed no case\n");
        return;
    }
    // the link: the first arrangement whose tree produces a word of the web
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_row, .bytes = EMBED_SIZEOF(s_row), .val = 0);
    for (unsigned int at = 0u; (at < arrangements) && (s_row.tree.count == 0u); at += 1u)
    {
        PreceptTree tree;
        tree.count = s_descent.fitted.chain[at].nodes;
        for (unsigned int node = 0u; node < tree.count; node += 1u)
        {
            tree.node[node] = s_descent.fitted.chain[at].node[node];
        }
        s_row.tree = (word_produced(&tree) != EMBED_NULL) ? tree : s_row.tree;
    }
    CostRows view;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &view, .bytes = EMBED_SIZEOF(view), .val = 0);
    view.row = &s_row;
    view.row_count = 1ULL;
    const unsigned long long own[1] = {0ULL};
    static WritingsAt s_at;
    writings_at_found(held, sass, carriers, seed, name, &view, own, 1ULL, &s_at);
    if (!s_at.linked)
    {
        writings_at_ended(&s_at);
        mmgr_line_put(line, name);
        mmgr_line_put(line, ": no link of ours carries the relation\n");
        return;
    }
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_question_rows.word, .bytes = EMBED_SIZEOF(s_question_rows.word),
               .val = 0);
    s_question.place = RUN_PLACE_NONE;
    s_question.cases = s_descent.placed;
    for (unsigned int at = 0u; at < s_descent.placed; at += 1u)
    {
        s_question.word[at][0] = s_descent.word[at][0];
        s_question.word[at][2] = s_descent.word[at][1];
    }
    const unsigned int mark = s_at.link.base + 4u + PRECEPT_NODES;
    int own_form = 0;
    unsigned int ran = 0u;
    unsigned int located_part = 0u;
    unsigned int located_host = 0u;
    unsigned int differ = 0u;
    // the place 0 of the questions is the link's own form, and arrangement n is at place n + 1
    for (unsigned int at = 0u; (at < (arrangements + 1u)) && !held->dry; at += WRITINGS_ROUND)
    {
        const unsigned int count =
            ((arrangements + 1u - at) < WRITINGS_ROUND) ? (arrangements + 1u - at) : WRITINGS_ROUND;
        PlatformText whole[WRITINGS_ROUND];
        const char *texts[WRITINGS_ROUND];
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            identity_text_begun(&whole[each]);
            if ((at + each) == 0u)
            {
                mmgr_line_put(&whole[each].line, s_at.chain->text);
            }
            else
            {
                const Chain *const chain = &s_descent.fitted.chain[at + each - 1u];
                PreceptTree tree;
                tree.count = chain->nodes;
                for (unsigned int node = 0u; node < tree.count; node += 1u)
                {
                    tree.node[node] = chain->node[node];
                }
                (void)writings_at_written(held, sass, &s_at, &tree, &whole[each]);
            }
            const char *const bytes = platform_text_bytes(&whole[each]);
            texts[each] = (bytes != EMBED_NULL) ? bytes : "";
        }
        writings_texts_put(machine_path, texts, count, &s_question, mark, questions, held);
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            platform_text_ended(&whole[each]);
            const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, each);
            const int answered = (answer != EMBED_NULL) && (answer->outcome == RUN_ANSWERED);
            int agreed = answered;
            for (unsigned int place = 0u; agreed && (place < s_descent.placed); place += 1u)
            {
                agreed = (answer->answered[place] & 0xffffffffULL) == s_descent.word[place][2];
            }
            if ((at + each) == 0u)
            {
                own_form = agreed;
                continue;
            }
            const unsigned int arrangement = at + each - 1u;
            ran += answered ? 1u : 0u;
            located_part += agreed ? 1u : 0u;
            const int host = s_descent.located[arrangement] != 0u;
            located_host += host ? 1u : 0u;
            if (agreed == host)
            {
                continue;
            }
            differ += 1u;
            char text[256];
            (void)chain_text(&s_descent.fitted.chain[arrangement], text, EMBED_SIZEOF(text));
            mmgr_line_put(line, name);
            mmgr_line_put(line, " `");
            mmgr_line_put(line, text);
            mmgr_line_put(line, "`: ");
            mmgr_line_put(line, host ? "located" : "out");
            mmgr_line_put(line, " by the descent, ");
            mmgr_line_put(line, answered ? (agreed ? "located" : "out") : "not run");
            mmgr_line_put(line, " on the part\n");
        }
    }
    writings_at_ended(&s_at);
    mmgr_line_put(line, name);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal(line, s_descent.placed, 1u);
    mmgr_line_put(line, " cases placed, ");
    mmgr_line_decimal(line, arrangements, 1u);
    mmgr_line_put(line, " arrangements, ");
    mmgr_line_decimal(line, ran, 1u);
    mmgr_line_put(line, " run, ");
    mmgr_line_decimal(line, located_part, 1u);
    mmgr_line_put(line, " located on the part and ");
    mmgr_line_decimal(line, located_host, 1u);
    mmgr_line_put(line, " by the descent, ");
    mmgr_line_decimal(line, differ, 1u);
    mmgr_line_put(line, " verdicts differ; the link's own form ");
    mmgr_line_put(line, own_form ? "gives" : "does not give");
    mmgr_line_put(line, " every placed case its word\n");
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  descent ");
    mmgr_line_put_columns(output_line, name, 8u);
    mmgr_line_put(output_line, " ");
    mmgr_line_decimal(output_line, s_descent.placed, 1u);
    mmgr_line_put(output_line, " cases, ");
    mmgr_line_decimal(output_line, located_part, 1u);
    mmgr_line_put(output_line, " located on the part, ");
    mmgr_line_decimal(output_line, located_host, 1u);
    mmgr_line_put(output_line, " by the descent, ");
    mmgr_line_decimal(output_line, differ, 1u);
    mmgr_line_put(output_line, " differ");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// Each word of the web that is one precept over its operands, written by the ruleset and assembled. Its result is the
// second word's register and its operands are the two words' registers. The call looks for its encoding among the
// puts. Each verdict goes onto the table krs.txt
static void writings_krs(const Ruleset *sass, const char *machine_path, WritingsHeld *held)
{
    const char *const operands[2] = {held->first.text, held->second.text};
    unsigned int words[WORD_WEB_COUNT];
    unsigned int word_count = 0u;
    for (unsigned int at = 0u; at < WORD_WEB_COUNT; at += 1u)
    {
        if (s_word_web[at].nodes == 1u)
        {
            words[word_count] = at;
            word_count += 1u;
        }
    }
    unsigned int matched = 0u;
    unsigned int differ = 0u;
    VerbaLinea *const line = &held->krs.text.line;
    for (unsigned int at = 0u; at < word_count; at += WRITINGS_ROUND)
    {
        const unsigned int count = ((word_count - at) < WRITINGS_ROUND) ? (word_count - at) : WRITINGS_ROUND;
        PlatformText written[WRITINGS_ROUND];
        const char *texts[WRITINGS_ROUND];
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const PreceptNode node = s_word_web[words[at + each]].node[0];
            identity_text_begun(&written[each]);
            (void)node_written(sass, node.precept, node.left, node.right, operands, 2u, "", held->second.text, 0u,
                               &written[each]);
            const char *const bytes = platform_text_bytes(&written[each]);
            texts[each] = (bytes != EMBED_NULL) ? bytes : "";
        }
        PlatformArray codes;
        platform_array_begun(&codes, EMBED_SIZEOF(IdentityCode), platform_place_g_program_owner,
                             PLATFORM_TIER_TEMPORARY);
        vendor_assembled(machine_path, texts, count, &codes);
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const Word *const word = &s_word_web[words[at + each]];
            const IdentityCode *const code = (const IdentityCode *)platform_array_at(&codes, each);
            platform_text_ended(&written[each]);
            unsigned int relation = held->relations;
            for (unsigned int read = 0u; read < held->relations; read += 1u)
            {
                const WritingsRelation *const one = &held->relation[read];
                relation = (one->precept && (one->which == word->node[0].precept)) ? read : relation;
            }
            const char *verdict = "no form";
            const char *text = "";
            if ((code != EMBED_NULL) && (code->count != 0ULL) && (code->count != WRITINGS_ENCODING))
            {
                verdict = "more than one instruction";
            }
            if ((code != EMBED_NULL) && (code->count == WRITINGS_ENCODING))
            {
                verdict = "not among the writings put";
                for (unsigned long long put = 0ULL; put < held->put_count; put += 1ULL)
                {
                    const WritingsPut *const one = &held->put[put];
                    if (!one->encoded || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->encoding, .other = code->cell,
                                                     .bytes = WRITINGS_ENCODING) != 0))
                    {
                        continue;
                    }
                    const int agreed = (relation < held->relations) && ((one->agreed & (1ULL << relation)) != 0ULL);
                    verdict = !one->ran ? "put and not run"
                              : agreed  ? "gives every case its word"
                                        : "does not give every case its word";
                    text = one->text;
                    matched += agreed ? 1u : 0u;
                    differ += (one->ran && !agreed) ? 1u : 0u;
                    break;
                }
            }
            mmgr_line_put(line, word->name);
            mmgr_line_ch(line, '\t');
            mmgr_line_put(line, s_writings_precept_text[word->node[0].precept]);
            mmgr_line_ch(line, '\t');
            mmgr_line_put(line, text);
            mmgr_line_ch(line, '\t');
            mmgr_line_put(line, verdict);
            mmgr_line_ch(line, '\n');
        }
        identity_codes_ended(&codes);
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  krs: ");
    mmgr_line_decimal(output_line, word_count, 1u);
    mmgr_line_put(output_line, " words of one precept, ");
    mmgr_line_decimal(output_line, matched, 1u);
    mmgr_line_put(output_line, " match a writing, ");
    mmgr_line_decimal(output_line, differ, 1u);
    mmgr_line_put(output_line, " are a writing that does not give every case its word");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the four tables passed to the run, the channel closed, and what the mode holds given back. 1 where every table
// passed
static int writings_closed(WritingsHeld *held)
{
    RunWritten *const tables[4] = {&held->writings, &held->chains, &held->descent, &held->krs};
    int closed = 1;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const int passed = run_closed(tables[at]);
        if (!passed)
        {
            writings_said(tables[at]->path.text, " could not be written");
        }
        closed = closed && passed;
        run_written_ended(tables[at]);
    }
    run_channel_close();
    platform_cell_released(held->put, platform_place_g_program_owner);
    platform_cell_released(held->row, platform_place_g_program_owner);
    held->put = EMBED_NULL;
    held->row = EMBED_NULL;
    return closed;
}

int identity_writings(const char *engine, const char *answers, const char *ksc, const char *folder, const char *kdm,
                      const char *machine_path, const char *writings, const char *const *carrier)
{
    const Ruleset *const sass = identity_ruleset();
    if (sass == EMBED_NULL)
    {
        writings_said("the ruleset ", IDENTITY_RULESET " names is not read");
        return 1;
    }
    WritingsHeld *const held = &s_writings;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = held, .bytes = EMBED_SIZEOF(*held), .val = 0);
    const unsigned int probe = writings_ksc_word(ksc, "probe place", WRITINGS_NONE);
    const unsigned int first = writings_ksc_word(ksc, "case word 0", WRITINGS_NONE);
    const unsigned int second = writings_ksc_word(ksc, "case word 1", WRITINGS_NONE);
    held->first = ruleset_register_name(sass, "file", first);
    held->second = ruleset_register_name(sass, "file", second);
    held->zero = ruleset_fixed_name(sass, "zero");
    if ((probe == WRITINGS_NONE) || (first == WRITINGS_NONE) || (second == WRITINGS_NONE) ||
        (held->first.text[0] == '\0') || (held->second.text[0] == '\0') || (held->zero.text[0] == '\0'))
    {
        writings_said(ksc, " gives no probe place, no register of a case word, or the ruleset no zero");
        return 1;
    }
    const unsigned char *code = EMBED_NULL;
    unsigned int places = 0u;
    unsigned int registers = 0u;
    if (!frame_kernel_read(&code, &places, &registers) || (probe >= places))
    {
        writings_said("the run holds no kernel, or the probe place is past it", "");
        return 1;
    }
    writings_cases(held);
    writings_relations(held);
    if (!writings_puts_taken(writings, held))
    {
        platform_cell_released(held->row, platform_place_g_program_owner);
        writings_said(writings, ": the run holds none of the blob, or the pool cannot meet the puts");
        return 1;
    }
    HostAnswers host;
    Carriers carriers;
    CostRows rows;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &carriers, .bytes = EMBED_SIZEOF(carriers), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rows, .bytes = EMBED_SIZEOF(rows), .val = 0);
    if (!host_answers_read(answers, 1, &host) || !carriers_read(engine, &host, &carriers) || !kdm_rows_read(kdm, &rows))
    {
        cost_rows_ended(&rows);
        carriers_ended(&carriers);
        host_answers_ended(&host);
        platform_cell_released(held->put, platform_place_g_program_owner);
        platform_cell_released(held->row, platform_place_g_program_owner);
        writings_said(kdm, ": the host's answers, the chains of ours or the arrangements do not read");
        return 1;
    }
    if (!run_channel_open(carrier, 60000000ULL))
    {
        cost_rows_ended(&rows);
        carriers_ended(&carriers);
        host_answers_ended(&host);
        platform_cell_released(held->put, platform_place_g_program_owner);
        platform_cell_released(held->row, platform_place_g_program_owner);
        return 1;
    }
    const unsigned long seed = identity_seed();
    record_open(ksc, "writings");
    {
        char seed_text[24];
        VerbaLinea seed_line = mmgr_line_over(seed_text, EMBED_SIZEOF(seed_text));
        mmgr_line_decimal(&seed_line, seed, 1u);
        (void)mmgr_line_finish(&seed_line);
        kqr_mark(&s_query_record, KQR_SEED_RECORD, seed_text);
    }
    run_written_begun(&held->writings, identity_path_joined(folder, "/writings.txt").text, 0);
    run_written_begun(&held->chains, identity_path_joined(folder, "/chains.txt").text, 0);
    run_written_begun(&held->descent, identity_path_joined(folder, "/descent.txt").text, 0);
    run_written_begun(&held->krs, identity_path_joined(folder, "/krs.txt").text, 0);
    IdentityCode kernel;
    identity_code_begun(&kernel, PLATFORM_TIER_TEMPORARY);
    if (platform_array_counted(&kernel, 16ULL * places))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kernel.cell, .src = code, .bytes = 16u * (embed_word)places);
    }
    // each case's first word goes where the kernel loads the case word 0, and its second where it loads case word 1
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_question_rows.word, .bytes = EMBED_SIZEOF(s_question_rows.word),
               .val = 0);
    s_question.cases = held->cases;
    for (unsigned int at = 0u; at < held->cases; at += 1u)
    {
        s_question.word[at][0] = held->case_word[at][0];
        s_question.word[at][1] = held->case_word[at][1];
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, held->row_count, 1u);
        mmgr_line_put(output_line, " forms, ");
        mmgr_line_decimal(output_line, held->put_count, 1u);
        mmgr_line_put(output_line, " puts at the probe place ");
        mmgr_line_decimal(output_line, probe, 1u);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal(output_line, held->cases, 1u);
        mmgr_line_put(output_line, " cases and ");
        mmgr_line_decimal(output_line, held->relations, 1u);
        mmgr_line_put(output_line, " relations");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    PlatformArray questions;
    platform_array_begun(&questions, EMBED_SIZEOF(RunQuestion), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (at < held->put_count) && !held->dry; at += WRITINGS_ROUND)
    {
        const unsigned long long left = held->put_count - at;
        // a round is at max WRITINGS_ROUND puts
        const unsigned int count = (unsigned int)((left < WRITINGS_ROUND) ? left : WRITINGS_ROUND);
        writings_round(machine_path, &kernel, probe, registers, &s_question, at, count, &questions, held);
    }
    platform_array_ended(&kernel);
    writings_written(held);
    if (!held->dry)
    {
        writings_chains(sass, machine_path, &carriers, &host, seed, &rows, &questions, held);
    }
    for (unsigned int anchor = 0u; (anchor < LADDER_ANCHOR_COUNT) && !held->dry; anchor += 1u)
    {
        if (writings_anchor_fits(anchor))
        {
            writings_descent_one(anchor, sass, machine_path, &carriers, seed, &questions, held);
        }
    }
    if (!held->dry)
    {
        writings_krs(sass, machine_path, held);
    }
    platform_array_ended(&questions);
    cost_rows_ended(&rows);
    carriers_ended(&carriers);
    host_answers_ended(&host);
    const int dry = held->dry;
    const unsigned long long queries = held->queries;
    if (!writings_closed(held))
    {
        return 1;
    }
    if (dry)
    {
        writings_said("the run is dry, and the tables hold what was put before it", "");
        return 0;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity writings: ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries, the tables written to ");
    mmgr_line_put(output_line, folder);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}

// A question put and read alike or apart with the host. Also the host's questions written and its answers
// read, and a chain's code read from the engine.

// the head of a query's line of the trace: the query's number, the code's size, the registers, the shape, the launches
// and the cases, then `tail`
static void query_trace_head(const RunQuestion *question, unsigned long long queries, const char *tail)
{
    VerbaLinea *const line = query_log_line(s_trace_log);
    mmgr_line_put(line, "query ");
    mmgr_line_decimal(line, queries, 1u);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal(line, question->code_size, 1u);
    mmgr_line_put(line, " bytes, ");
    mmgr_line_decimal(line, question->registers, 1u);
    mmgr_line_put(line, " registers, ");
    mmgr_line_decimal(line, question->threads, 1u);
    mmgr_line_put(line, " threads in ");
    mmgr_line_decimal(line, question->blocks, 1u);
    mmgr_line_put(line, " blocks, ");
    mmgr_line_decimal(line, question->launches, 1u);
    mmgr_line_put(line, " launches, ");
    mmgr_line_decimal(line, question->cases, 1u);
    mmgr_line_put(line, tail);
}

// the line `query <number> <word>` on the query's log
static void query_log_said(unsigned long long queries, const char *word)
{
    VerbaLinea *const line = query_log_line(s_query_log);
    mmgr_line_put(line, "query ");
    mmgr_line_decimal(line, queries, 1u);
    mmgr_line_put(line, word);
    mmgr_line_ch(line, '\n');
}

// the answer the record stores of the terminated `key`, in place of what it stored before
static void record_stored(const char *key, const char *answer, unsigned int word, const char *refusal)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    QueryRecorded held;
    unsigned long long place = 0ULL;
    const int recorded = query_recorded(&s_identity_record, key, length, &held, &place);
    QueryRecorded added;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &added, .bytes = EMBED_SIZEOF(added), .val = 0);
    (void)identity_name_set(added.key, EMBED_SIZEOF(added.key), key, length);
    (void)identity_name_set(added.answer, EMBED_SIZEOF(added.answer), answer, PLATFORM_TEXT_TO_TERMINATOR);
    added.word = word;
    (void)identity_name_set(added.refusal, EMBED_SIZEOF(added.refusal), refusal, PLATFORM_TEXT_TO_TERMINATOR);
    if (!recorded)
    {
        (void)platform_array_appended(&s_identity_record.stored, &added);
    }
    else if (place < s_identity_record.sorted)
    {
        s_identity_record.records[place] = added;
    }
    else
    {
        (void)platform_array_written(&s_identity_record.stored, place - s_identity_record.sorted, &added);
    }
}

int question_alike(const IdentityCode *code, const HostCases *host, const unsigned int *places, RunQuestion *question,
                   unsigned long long *queries)
{
    static int s_opened = 0;
    if (s_opened == 0)
    {
        query_logs_opened();
    }
    s_opened = 1;
    question->code = (const unsigned char *)code->cell;
    question->code_size = code->count;
    *queries += 1ULL;
    // the query's key in the record, and what the record contains of it
    unsigned long long hosted = 0xcbf29ce484222325ULL;
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        const char *const answer = host_case(host, places[place]);
        hosted = record_hash(
            answer, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = answer, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
            hosted);
    }
    char keyed[160];
    VerbaLinea key_line = mmgr_line_over(keyed, EMBED_SIZEOF(keyed));
    mmgr_line_hex(&key_line, record_hash(question->code, question->code_size, 0xcbf29ce484222325ULL), 16u);
    mmgr_line_put(&key_line, " ");
    mmgr_line_decimal(&key_line, question->registers, 1u);
    mmgr_line_put(&key_line, " ");
    mmgr_line_decimal(&key_line, question->threads, 1u);
    mmgr_line_put(&key_line, " ");
    mmgr_line_decimal(&key_line, question->blocks, 1u);
    mmgr_line_put(&key_line, " ");
    mmgr_line_hex(&key_line,
                  record_hash(question->word, EMBED_SIZEOF(question->word[0]) * question->cases, 0xcbf29ce484222325ULL),
                  16u);
    mmgr_line_put(&key_line, " ");
    mmgr_line_hex(&key_line, hosted, 16u);
    const embed_word key_length = mmgr_line_finish(&key_line);
    // R stores a query's verdict and its first case apart, and the query record and the log what came back of every
    // case. Where the run keeps the log, the query record answers a query or the run puts it to the part. The run
    // writes R as ever
    const int recordable = (s_record_ksc[0] != '\0') && (question->launches == 0u);
    QueryRecorded stored;
    unsigned long long stored_place = 0ULL;
    if (recordable && (s_query_log == EMBED_NULL) &&
        query_recorded(&s_identity_record, keyed, key_length, &stored, &stored_place))
    {
        const int answers = identity_same(stored.answer, "answers");
        // the record censors a query the part answered illegal, its answer stored in R as the part gave it
        question->outcome = answers ? RUN_ANSWERED : identity_same(stored.answer, "illegal") ? RUN_GATED : RUN_NOTHING;
        VerbaLinea refused_line = mmgr_line_over(question->refused, EMBED_SIZEOF(question->refused));
        mmgr_line_put(&refused_line, stored.refusal);
        (void)mmgr_line_finish(&refused_line);
        const int alike = answers && (stored.word == 0xffffffffu);
        s_apart_at = answers ? stored.word : 0xffffffffu;
        if (s_trace_log != EMBED_NULL)
        {
            VerbaLinea *const line = query_log_line(s_trace_log);
            mmgr_line_put(line, "query ");
            mmgr_line_decimal(line, *queries, 1u);
            mmgr_line_put(line, ": recorded ");
            mmgr_line_put(line, stored.answer);
            mmgr_line_put(line, " ");
            mmgr_line_hex(line, stored.word, 8u);
            mmgr_line_put(line, " ");
            (void)mmgr_line_put_n(line, keyed, key_length);
            mmgr_line_ch(line, '\n');
            query_log_flushed(s_trace_log);
        }
        if (s_query_log != EMBED_NULL)
        {
            query_log_said(*queries, " recorded");
        }
        return alike;
    }
    const char *const key = keyed;
    if (s_trace_log != EMBED_NULL)
    {
        query_trace_head(question, *queries, " cases: ");
    }
    RunQuestion *const single[1] = {question};
    queries_carried(single, &t_dangerous, 1u);
    if (question->outcome != RUN_ANSWERED)
    {
        if (s_trace_log != EMBED_NULL)
        {
            VerbaLinea *const line = query_log_line(s_trace_log);
            mmgr_line_put(line, "outcome ");
            mmgr_line_decimal(line, question->outcome, 1u);
            mmgr_line_put(line, ", ");
            mmgr_line_put(line, question->refused);
            mmgr_line_ch(line, '\n');
            query_log_flushed(s_trace_log);
        }
        if (s_query_log != EMBED_NULL)
        {
            query_log_said(*queries, " refused");
        }
        if (recordable && ((question->outcome == RUN_ILLEGAL) || (question->outcome == RUN_NOTHING)))
        {
            record_stored(key, (question->outcome == RUN_ILLEGAL) ? "illegal" : "nothing", 0u, question->refused);
        }
        return 0;
    }
    if (s_query_log != EMBED_NULL)
    {
        // the places this thread's log last wrote as its cases, by a hash of them and their count. A count past every
        // question's where it wrote none
        static thread_local unsigned long long t_logged_hash = 0ULL;
        static thread_local unsigned int t_logged_count = 0xffffffffu;
        const unsigned long long query_hash =
            record_hash(places, EMBED_SIZEOF(unsigned int) * question->cases, 0xcbf29ce484222325ULL);
        if ((query_hash != t_logged_hash) || (question->cases != t_logged_count))
        {
            VerbaLinea *const line = query_log_line(s_query_log);
            mmgr_line_put(line, "cases");
            for (unsigned int place = 0u; place < question->cases; place += 1u)
            {
                mmgr_line_put(line, " ");
                case_text(places[place], line);
            }
            mmgr_line_ch(line, '\n');
            t_logged_hash = query_hash;
            t_logged_count = question->cases;
        }
        VerbaLinea *const line = query_log_line(s_query_log);
        mmgr_line_put(line, "query ");
        mmgr_line_decimal(line, *queries, 1u);
        mmgr_line_put(line, " ");
        for (unsigned int place = 0u; place < question->cases; place += 1u)
        {
            const int in_bracket = bracket_contains(host_case(host, places[place]), question->answered[place]);
            mmgr_line_ch(line, (in_bracket < 0) ? '-' : (in_bracket != 0) ? '=' : 'x');
        }
        mmgr_line_ch(line, '\n');
    }
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        const unsigned int at = places[place];
        const char *const expected = host_case(host, at);
        if (bracket_contains(expected, question->answered[place]) == 0)
        {
            if (s_trace_log != EMBED_NULL)
            {
                VerbaLinea *const line = query_log_line(s_trace_log);
                mmgr_line_put(line, "apart at case ");
                mmgr_line_decimal(line, at, 1u);
                mmgr_line_put(line, ", the host ");
                mmgr_line_put(line, expected);
                mmgr_line_put(line, " and the part ");
                mmgr_line_hex(line, question->answered[place], 1u);
                mmgr_line_ch(line, '\n');
                query_log_flushed(s_trace_log);
            }
            if (recordable)
            {
                record_stored(key, "answers", at, "");
            }
            s_apart_at = at;
            return 0;
        }
    }
    if (recordable)
    {
        record_stored(key, "answers", 0xffffffffu, "");
    }
    if (s_trace_log != EMBED_NULL)
    {
        VerbaLinea *const line = query_log_line(s_trace_log);
        mmgr_line_put(line, "alike");
        if (question->launches != 0u)
        {
            mmgr_line_put(line, ", ");
            mmgr_line_decimal(line, question->nanoseconds, 1u);
            mmgr_line_put(line, " ns");
        }
        mmgr_line_ch(line, '\n');
        query_log_flushed(s_trace_log);
    }
    return 1;
}

int question_read(const IdentityCode *code, RunQuestion *question, unsigned long long *queries)
{
    query_logs_opened();
    question->code = (const unsigned char *)code->cell;
    question->code_size = code->count;
    *queries += 1ULL;
    if (s_trace_log != EMBED_NULL)
    {
        query_trace_head(question, *queries, " cases, read: ");
    }
    RunQuestion *const single[1] = {question};
    queries_carried(single, &t_dangerous, 1u);
    const int answered = question->outcome == RUN_ANSWERED;
    if (s_trace_log != EMBED_NULL)
    {
        VerbaLinea *const line = query_log_line(s_trace_log);
        mmgr_line_put(line, answered ? "answered" : question->refused);
        mmgr_line_ch(line, '\n');
        query_log_flushed(s_trace_log);
    }
    if (s_query_log != EMBED_NULL)
    {
        query_log_said(*queries, answered ? " read" : " refused");
    }
    return answered;
}

int stall_alike(const IdentityCode *code, const HostCases *host, const unsigned int *places, RunQuestion *question,
                unsigned long long *queries)
{
    question->registers = 255u;
    return question_alike(code, host, places, question, queries);
}

// The answers of one line of the host's blob from `at`, each a piece of the line, into `chain`, after the `count` it
// holds already, at max IDENTITY_CASES. Each answer's end is kept in `ends`, for the terminator the caller writes after
// the walk. The answer is the count of words the line holds from `at`
static unsigned long long host_line_read(CarrierPiece line, embed_word at, HostCases *chain, char **ends)
{
    unsigned long long words = 0ULL;
    CarrierPiece answer;
    while (identity_word_next(line, &at, &answer))
    {
        if (chain->count < IDENTITY_CASES)
        {
            chain->answer[chain->count] = answer.text;
            // the word lies in the line, which lies in the blob the caller holds and writes
            ends[chain->count] = (char *)&answer.text[answer.length];
            chain->count += 1u;
        }
        words += 1ULL;
    }
    return words;
}

int host_answers_read(const char *answers, int whole, HostAnswers *host)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = EMBED_SIZEOF(*host), .val = 0);
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(answers, &bytes, &size, EMBED_NULL) || (size == 0ULL))
    {
        return 1;
    }
    // the blob kept whole on the persistent tier, each answer terminated in place
    host->text = (char *)platform_cell_taken(size + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    // a blob is at max the buffer's bytes, which an embed_word counts
    const CarrierPiece blob = {(const char *)bytes, (embed_word)size};
    const unsigned long long lines = 1ULL + carrier_separators_counted(blob, '\n');
    host->chain = (host->text != EMBED_NULL)
                      ? (HostCases *)platform_cell_cleared(lines, EMBED_SIZEOF(HostCases),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                      : EMBED_NULL;
    char **const ends = (char **)platform_cell_taken(IDENTITY_CASES * EMBED_SIZEOF(char *),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((host->chain == EMBED_NULL) || (ends == EMBED_NULL))
    {
        platform_cell_released(ends, platform_place_g_program_owner);
        host_answers_ended(host);
        return 0;
    }
    // a blob is at max the buffer's bytes, which an embed_word counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = host->text, .src = bytes, .bytes = (embed_word)size);
    host->text[size] = '\0';
    const CarrierPiece text = {host->text, (embed_word)size};
    embed_word cut = 0u;
    CarrierPiece line;
    while (carrier_piece_next(text, '\n', &cut, &line))
    {
        embed_word at = 0u;
        CarrierPiece number;
        HostCases *const chain = &host->chain[host->count];
        if (!identity_word_next(line, &at, &number) || !IDENTITY_SET(chain->number, number.text, number.length))
        {
            continue;
        }
        chain->count = 0u;
        const unsigned long long words = host_line_read(line, at, chain, ends);
        if (whole && (words != IDENTITY_CASES))
        {
            continue;
        }
        for (unsigned int each = 0u; each < chain->count; each += 1u)
        {
            *ends[each] = '\0';
        }
        host->count += 1ULL;
    }
    platform_cell_released(ends, platform_place_g_program_owner);
    // the chains by number. A number given twice keeps its last line where the read is whole, and its lines' answers
    // in order where it is not
    if (!identity_sorted(host->chain, host->count, [](const HostCases &one, const HostCases &other) {
            return identity_order_text(one.number.text, other.number.text) < 0;
        }))
    {
        host_answers_ended(host);
        return 0;
    }
    unsigned long long retained = 0ULL;
    for (unsigned long long at = 0ULL; at < host->count; at += 1ULL)
    {
        HostCases *const later = &host->chain[at];
        HostCases *const earlier = (retained != 0ULL) ? &host->chain[retained - 1ULL] : EMBED_NULL;
        if ((earlier == EMBED_NULL) || !identity_same(earlier->number.text, later->number.text))
        {
            host->chain[retained] = *later;
            retained += 1ULL;
            continue;
        }
        if (whole)
        {
            *earlier = *later;
            continue;
        }
        for (unsigned int each = 0u; (each < later->count) && (earlier->count < IDENTITY_CASES); each += 1u)
        {
            earlier->answer[earlier->count] = later->answer[each];
            earlier->count += 1u;
        }
    }
    host->count = retained;
    return 1;
}

// the path of `engine`'s file of chain `number` with `suffix`, into `path`
static void chain_path(const char *engine, const char *number, const char *suffix, char *path)
{
    VerbaLinea path_line = mmgr_line_over(path, PLATFORM_PATH_BYTES);
    mmgr_line_put(&path_line, engine);
    mmgr_line_ch(&path_line, '/');
    mmgr_line_put(&path_line, number);
    mmgr_line_put(&path_line, suffix);
    (void)mmgr_line_finish(&path_line);
}

int chain_code_read(const char *engine, const char *number, IdentityCode *code, PlatformArray *links)
{
    char listing_path[PLATFORM_PATH_BYTES];
    char binary_path[PLATFORM_PATH_BYTES];
    chain_path(engine, number, ".dis", listing_path);
    chain_path(engine, number, ".bin", binary_path);
    const unsigned char *binary = EMBED_NULL;
    unsigned long long binary_size = 0ULL;
    embed_word listing_size = 0u;
    char *const listing = run_file_read(listing_path, &listing_size);
    if ((listing == EMBED_NULL) || !qry_member_file_blob(binary_path, &binary, &binary_size))
    {
        platform_cell_released(listing, platform_place_g_program_owner);
        return 0;
    }
    const unsigned long long read = platform_array_counted(code, binary_size) ? binary_size : 0ULL;
    if (read != 0ULL)
    {
        // the run's blob of a file is at max the buffer's bytes, which an embed_word counts
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code->cell, .src = binary, .bytes = (embed_word)read);
    }
    (void)platform_array_counted(code, read);
    // the links' cell taken once at the listing's lines, a link a line at max
    const CarrierPiece text = {listing, listing_size};
    const unsigned long long lines = 1ULL + carrier_separators_counted(text, '\n');
    unsigned long long count = 0ULL;
    if (platform_array_counted(links, 0ULL) && platform_array_counted(links, lines))
    {
        embed_word cut = 0u;
        CarrierPiece line;
        while (identity_line_next(text, &cut, &line))
        {
            Link *const link = (Link *)platform_array_at(links, count);
            const int link_found = link_read(line, link);
            if (link_found < 0)
            {
                break;
            }
            count += ((link_found > 0) && (link->position.text[0] != '\0')) ? 1ULL : 0ULL;
        }
    }
    (void)platform_array_counted(links, count);
    platform_cell_released(listing, platform_place_g_program_owner);
    const unsigned long long bytes = code->count;
    return (count != 0ULL) && ((bytes % 16ULL) == 0ULL) && ((count * 16ULL) <= bytes);
}

unsigned int chain_registers(const char *engine, const char *number)
{
    char path[PLATFORM_PATH_BYTES];
    chain_path(engine, number, ".registers", path);
    embed_word size = 0u;
    char *const file = run_file_read(path, &size);
    if (file == EMBED_NULL)
    {
        return 0u;
    }
    const embed_word at = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = file, .cap = size, .other = " \t\n\r\v\f");
    const char *end = EMBED_NULL;
    const unsigned long long registers =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = &file[at], .end = &end, .base = 10);
    // a count that read no digit, or passes an unsigned int, fails as the extraction fails
    const int read = (end != EMBED_NULL) && (end != &file[at]) && (registers <= 0xffffffffULL);
    platform_cell_released(file, platform_place_g_program_owner);
    // a count within an unsigned int, as the test above bounds it
    return read ? (unsigned int)registers : 0u;
}

static int ksc_answers_written(const char *ksc, const char *queried, const char *const *rows, unsigned int count,
                               Who who)
{
    KscFile file = {};
    KfileLineTable removed = {};
    const int written = ksc_read(&file, ksc) &&
                        ksc_rows_replaced_traced_by(&file, "run", queried, rows, count, who, &removed) &&
                        ksc_write_by(&file, ksc, who);
    ksc_free(&file);
    if (written && (removed.lines != 0u))
    {
        char krf[1200];
        krf_path_beside(ksc, krf, EMBED_SIZEOF(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " rows let go from ");
            mmgr_line_put(output_line, ksc);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    return written;
}

// The kernel `number` of the stick's text, from its signature to the brace that closes it, or to the end where no
// brace closes it. An empty piece where the stick has no such kernel
static CarrierPiece kernel_text(CarrierPiece stick, const char *number)
{
    char signature[160];
    VerbaLinea signature_line = mmgr_line_over(signature, EMBED_SIZEOF(signature));
    mmgr_line_put(&signature_line, "extern \"C\" __global__ void measuring_stick_");
    mmgr_line_put(&signature_line, number);
    mmgr_line_ch(&signature_line, '(');
    (void)mmgr_line_finish(&signature_line);
    const char *const first = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = stick.text, .cap = stick.length,
                                         .other = signature, .other_cap = stick.length, .ci = EMBED_FALSE);
    if (first == EMBED_NULL)
    {
        const CarrierPiece none = {stick.text, 0u};
        return none;
    }
    // the kernel's first byte lies within the stick
    const embed_word from = (embed_word)(first - stick.text);
    const char *const last = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = first, .cap = stick.length - from,
                                        .other = "\n}\n", .other_cap = stick.length - from, .ci = EMBED_FALSE);
    const embed_word length = (last != EMBED_NULL) ? ((embed_word)(last - first) + 3u) : (stick.length - from);
    const CarrierPiece kernel = {first, length};
    return kernel;
}

// the type a kernel's first operand is cast to, as its text declares it, const or not, into `type`: a compound
// assignment writes it
static void first_type(CarrierPiece kernel, char *type, embed_word capacity)
{
    static TablePatternOnce s_first;
    TableMatch found;
    VerbaLinea type_line = mmgr_line_over(type, capacity);
    if (table_search(table_once(&s_first, "\\b(?:const )?([a-z][a-z ]*) a = \\(", 0), kernel.text, kernel.length,
                     &found))
    {
        embed_word length = 0u;
        const char *const group = table_group(&found, 1u, kernel.text, &length);
        (void)mmgr_line_put_n(&type_line, group, length);
    }
    else
    {
        mmgr_line_put(&type_line, "int");
    }
    (void)mmgr_line_finish(&type_line);
}

// 1 where the `length` bytes at `text` hold `needle`
static int kernel_has(CarrierPiece kernel, const char *needle)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = kernel.text, .cap = kernel.length, .other = needle,
                      .other_cap = kernel.length, .ci = EMBED_FALSE) != EMBED_NULL;
}

// the lines of the host's program before its questions, and those that read them
static const char *const s_host_head =
    "// the stick's integer questions as the host computes them, written by orior_klq_identity\n"
    "#include <limits>\n#include <stdio.h>\n\n"
    "struct HostIndex\n{\n    unsigned int x, y, z;\n};\n"
    "static const HostIndex threadIdx = {0u, 0u, 0u};\nstatic const HostIndex blockIdx = {0u, 0u, 0u};\n"
    "static const HostIndex blockDim = {1u, 1u, 1u};\n#define __global__\n\n";

// one question's kernel and the test of the cases the host's C refuses, onto `line`
static void host_question_put(VerbaLinea *line, CarrierPiece kernel, const char *number)
{
    (void)mmgr_line_put_n(line, kernel.text, kernel.length);
    mmgr_line_ch(line, '\n');
    char type[CARRIER_TEXT_MAX];
    first_type(kernel, type, EMBED_SIZEOF(type));
    const int divides = kernel_has(kernel, " / b") || kernel_has(kernel, " % b") || kernel_has(kernel, "/=") ||
                        kernel_has(kernel, "%=") || kernel_has(kernel, " / ");
    const int shifts = kernel_has(kernel, "<<") || kernel_has(kernel, ">>");
    // 1 where the host's C would trap on the case or leave it undefined. A divisor of zero, the least value over
    // -1, or a shift by the width or past it
    mmgr_line_put(line, "static int refused_");
    mmgr_line_put(line, number);
    mmgr_line_put(line, "(const unsigned long long *in)\n{\n");
    mmgr_line_put(line, "    const ");
    mmgr_line_put(line, type);
    mmgr_line_put(line, " a = (");
    mmgr_line_put(line, type);
    mmgr_line_put(line, ")in[0];\n    const ");
    mmgr_line_put(line, type);
    mmgr_line_put(line, " b = (");
    mmgr_line_put(line, type);
    mmgr_line_put(line, ")in[1];\n    (void)a;\n    (void)b;\n");
    if (divides)
    {
        mmgr_line_put(line, "    if ((b == 0) || (std::numeric_limits<");
        mmgr_line_put(line, type);
        mmgr_line_put(line, ">::is_signed && (b == (");
        mmgr_line_put(line, type);
        mmgr_line_put(line, ")-1) && (a == std::numeric_limits<");
        mmgr_line_put(line, type);
        mmgr_line_put(line, ">::min())))\n    {\n        return 1;\n    }\n");
    }
    if (shifts)
    {
        mmgr_line_put(line, "    if (((unsigned long long)b >= (unsigned long long)(sizeof(a + 0) * "
                            "8u)) || ((long long)b < 0))\n    {\n        return 1;\n    }\n");
    }
    mmgr_line_put(line, "    return 0;\n}\n\n");
}

// the host program's table of its questions, its values and its main, onto `line`
static void host_main_put(VerbaLinea *line, const char *const *written, unsigned long long count)
{
    mmgr_line_put(line,
                  "typedef void (*HostKernel)(const unsigned long long *, unsigned long long *, unsigned int);\n");
    mmgr_line_put(line, "typedef int (*HostRefused)(const unsigned long long *);\n");
    mmgr_line_put(line, "static const struct\n{\n    const char *number;\n    HostKernel kernel;\n    "
                        "HostRefused refused;\n} s_questions[] = {\n");
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const char *const number = written[at];
        mmgr_line_put(line, "    {\"");
        mmgr_line_put(line, number);
        mmgr_line_put(line, "\", measuring_stick_");
        mmgr_line_put(line, number);
        mmgr_line_put(line, ", refused_");
        mmgr_line_put(line, number);
        mmgr_line_put(line, "},\n");
    }
    mmgr_line_put(line, "};\n\nstatic const unsigned long long s_values[] = {");
    for (unsigned int at = 0u; at < IDENTITY_VALUES; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : ", ");
        mmgr_line_put(line, "0x");
        mmgr_line_hex(line, s_values[at], 1u);
        mmgr_line_put(line, "ull");
    }
    mmgr_line_put(line, "};\n\n");
    mmgr_line_put(
        line,
        "// each question a line: its number, then its answer to every case in order, - where the case is refused\n");
    mmgr_line_put(line, "int main(void)\n{\n");
    mmgr_line_put(
        line, "    for (unsigned int at = 0u; at < sizeof(s_questions) / sizeof(s_questions[0]); at += 1u)\n    {\n");
    mmgr_line_put(line, "        printf(\"");
    mmgr_line_ch(line, '%');
    mmgr_line_put(line, "s\", s_questions[at].number);\n");
    mmgr_line_put(line, "        for (unsigned int third = 0u; third < ");
    mmgr_line_decimal(line, IDENTITY_THIRDS, 1u);
    mmgr_line_put(line, "u; third += 1u)\n        {\n");
    mmgr_line_put(line, "            for (unsigned int left = 0u; left < ");
    mmgr_line_decimal(line, (unsigned int)IDENTITY_VALUES, 1u);
    mmgr_line_put(line, "u; left += 1u)\n            {\n");
    mmgr_line_put(line, "                for (unsigned int right = 0u; right < ");
    mmgr_line_decimal(line, (unsigned int)IDENTITY_VALUES, 1u);
    mmgr_line_put(line, "u; right += 1u)\n                {\n");
    mmgr_line_put(
        line, "                    const unsigned long long in[4] = {s_values[left], s_values[right], third, 0ULL};\n");
    mmgr_line_put(line, "                    unsigned long long out[2] = {0ULL, 0ULL};\n");
    mmgr_line_put(line, "                    if (s_questions[at].refused(in))\n                    {\n");
    mmgr_line_put(
        line, "                        printf(\" -\");\n                        continue;\n                    }\n");
    mmgr_line_put(line, "                    s_questions[at].kernel(in, out, 1u);\n");
    mmgr_line_put(line, "                    printf(\" ");
    mmgr_line_ch(line, '%');
    mmgr_line_put(line, "llx\", out[0]);\n                }\n            }\n        }\n");
    mmgr_line_put(line, "        printf(\"\\n\");\n    }\n    return 0;\n}\n");
}

int host_questions_write(const char *path, CarrierPiece stick, const IdentityName *numbers, unsigned long long count)
{
    // the numbers whose kernels the stick holds, at max every number given
    const char **const written =
        (const char **)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(const char *),
                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (written == EMBED_NULL)
    {
        identity_path_said(path, ": the pool cannot meet its questions");
        return 0;
    }
    RunWritten file;
    run_written_begun(&file, path, 0);
    VerbaLinea *const line = &file.text.line;
    mmgr_line_put(line, s_host_head);
    unsigned long long written_count = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const CarrierPiece kernel = kernel_text(stick, numbers[at].text);
        if (kernel.length == 0u)
        {
            continue;
        }
        host_question_put(line, kernel, numbers[at].text);
        written[written_count] = numbers[at].text;
        written_count += 1ULL;
    }
    host_main_put(line, written, written_count);
    platform_cell_released(written, platform_place_g_program_owner);
    const int closed = run_closed(&file);
    run_written_ended(&file);
    if (!closed)
    {
        identity_path_said(path, " could not be written");
        return 0;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  ");
    mmgr_line_put(output_line, path);
    mmgr_line_put(output_line, ": ");
    mmgr_line_decimal(output_line, written_count, 1u);
    mmgr_line_put(output_line, " questions the host computes");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 1;
}

// The carriers of the pairs: their links, scratch and marks, and each pair's categories, lines beneath it
// and verdict row

static int carriers_read(const char *engine, const HostAnswers *host, Carriers *carriers)
{
    carriers->count = 0ULL;
    // The chains last past this call, until their caller ends the carriers: the persistent tier
    carriers->chain =
        (CarrierChain *)platform_cell_cleared((host->count != 0ULL) ? host->count : 1ULL, EMBED_SIZEOF(CarrierChain),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (carriers->chain == EMBED_NULL)
    {
        return 0;
    }
    // the host's chains go in the order of their numbers, and so do the carriers
    for (unsigned long long at = 0ULL; at < host->count; at += 1ULL)
    {
        const char *const number = host->chain[at].number.text;
        char path[PLATFORM_PATH_BYTES];
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, engine);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, number);
        mmgr_line_put(&path_line, ".sass");
        (void)mmgr_line_finish(&path_line);
        embed_word size = 0u;
        char *const text = run_file_read(path, &size);
        if (text == EMBED_NULL)
        {
            continue;
        }
        // the text kept on the persistent tier, where it lasts as long as the carriers
        CarrierChain *const chain = &carriers->chain[carriers->count];
        chain->text =
            (char *)platform_cell_taken(size + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        carrier_links_begun(&chain->links, PLATFORM_TIER_PERSISTENT);
        if (chain->text == EMBED_NULL)
        {
            platform_cell_released(text, platform_place_g_program_owner);
            return 0;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chain->text, .src = text, .bytes = size + 1u);
        platform_cell_released(text, platform_place_g_program_owner);
        chain->number = host->chain[at].number;
        chain->length = size;
        chain->cases_defined = -2;
        const CarrierPiece piece = {chain->text, size};
        if (!carrier_read(piece, &chain->links, &chain->cases_defined))
        {
            return 0;
        }
        CarrierNumbers loaded;
        loaded.count = 0u;
        carrier_operands_loaded(&chain->links, chain->cases_defined, &loaded);
        chain->registers = chain_registers(engine, number);
        chain->operands = loaded.count;
        carriers->count += 1ULL;
    }
    return 1;
}

// the scratch a writing takes past a chain's own registers, as scratch_past_taken gives it
static int scratch_past_taken(void *context, const char *bank, VerbaLinea *name)
{
    ScratchPast *const past = (ScratchPast *)context;
    char written[IDENTITY_REGISTER_BYTES];
    VerbaLinea line = mmgr_line_over(written, EMBED_SIZEOF(written));
    int named = 0;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bank, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "predicate",
                   .ci = EMBED_FALSE))
    {
        named = ruleset_register_written(past->sass, bank, 5u, &line);
    }
    else
    {
        const unsigned int first = ((past->reserved + 1u) & ~1u) + *past->taken;
        *past->taken += EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bank, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "wide", .ci = EMBED_FALSE)
                            ? 2u
                            : 1u;
        named = ruleset_register_written(past->sass, bank, first, &line);
    }
    const embed_word length = mmgr_line_finish(&line);
    if (!named || (length == 0u))
    {
        return 0;
    }
    (void)mmgr_line_put_n(name, written, length);
    return 1;
}

static RulesetNamedScratch scratch_past(ScratchPast *past)
{
    const RulesetNamedScratch scratch = {scratch_past_taken, past};
    return scratch;
}

static void ruleset_parameter_names(const Ruleset *rules, const char *form, FormNames *names)
{
    names->count = 0u;
    PlatformText read;
    ruleset_text_begun(&read);
    char why[RULESET_ERROR_BYTES];
    VerbaLinea error = mmgr_line_over(why, EMBED_SIZEOF(why));
    (void)ruleset_text(rules->schema, rules->path, &read, &error);
    (void)mmgr_line_finish(&error);
    const unsigned long long size = platform_text_size(&read);
    const char *const bytes = platform_text_bytes(&read);
    const CarrierPiece text = {(bytes != EMBED_NULL) ? bytes : "", (embed_word)size};
    embed_word cut = 0u;
    CarrierPiece line;
    while (carrier_piece_next(text, '\n', &cut, &line))
    {
        embed_word at = 0u;
        CarrierPiece head;
        CarrierPiece name;
        if (!identity_word_next(line, &at, &head) || !identity_word_next(line, &at, &name) ||
            !identity_piece_is(name, form))
        {
            continue;
        }
        const int named = identity_piece_is(head, "form") || identity_piece_is(head, "err") ||
                          identity_piece_is(head, "nop") || identity_piece_is(head, "construct");
        if (!named)
        {
            continue;
        }
        CarrierPiece word;
        while (identity_word_next(line, &at, &word) && !identity_piece_is(word, "=") && (names->count < FORM_NAMES_MAX))
        {
            (void)IDENTITY_SET(names->name[names->count], word.text, word.length);
            names->count += 1u;
        }
        break;
    }
    platform_text_ended(&read);
}

// the scratch of a marked writing: each register a marker of its own past the parameters' markers
static int marked_scratch(void *context, const char *bank, VerbaLinea *name)
{
    (void)bank;
    unsigned int *const scratch_marker = (unsigned int *)context;
    *scratch_marker += 1u;
    mmgr_line_ch(name, '\x01');
    // a marker's letter counts from A, and a form has far fewer parameters than a char holds
    mmgr_line_ch(name, (char)('A' + *scratch_marker - 1u));
    mmgr_line_ch(name, '\x01');
    return 1;
}

int marked(const Ruleset *sass, const char *form, FormNames *names, PlatformText *out)
{
    ruleset_parameter_names(sass, form, names);
    char markers[FORM_NAMES_MAX][4];
    const char *arguments[FORM_NAMES_MAX];
    for (unsigned int at = 0u; at < names->count; at += 1u)
    {
        // a marker's letter counts from A, and a form has far fewer parameters than a char holds
        markers[at][0] = '\x01';
        markers[at][1] = (char)('A' + at);
        markers[at][2] = '\x01';
        markers[at][3] = '\0';
        arguments[at] = markers[at];
    }
    unsigned int scratch_marker = names->count;
    const RulesetNamedScratch scratch = {marked_scratch, &scratch_marker};
    return ruleset_form_put(sass, form, arguments, names->count, &scratch, out);
}

// 1 where the vector `left` is below the vector `right`: by the delta, then the registers, then the operands
static int vector_below(const FoundLink &left, const FoundLink &right)
{
    if (left.delta != right.delta)
    {
        return left.delta < right.delta;
    }
    if (left.registers != right.registers)
    {
        return left.registers < right.registers;
    }
    return left.operands < right.operands;
}

// 1 where two links have the same vector
static int vector_same(const FoundLink *left, const FoundLink *right)
{
    return (left->delta == right->delta) && (left->registers == right->registers) &&
           (left->operands == right->operands);
}

static void links_of(const Carriers *carriers, unsigned long seed, const char *text, FormGroups *group,
                     const char *drawn_for, PlatformArray *found_links)
{
    // the pattern of the form's lines, each marker an operand, the same marker the same operand
    PlatformText pattern;
    identity_text_begun(&pattern);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        if ((text[at] == '\x01') && ((at + 2u) < length) && (text[at + 2u] == '\x01'))
        {
            const unsigned char marker = (unsigned char)text[at + 1u];
            if (group->group[marker] == 0u)
            {
                group->count += 1u;
                group->group[marker] = group->count;
                mmgr_line_put(&pattern.line, "([^,;\\s]+?)");
            }
            else
            {
                mmgr_line_ch(&pattern.line, '\\');
                mmgr_line_decimal(&pattern.line, group->group[marker], 1u);
            }
            at += 2u;
            continue;
        }
        const char character = text[at];
        // a byte of the text read as the unsigned byte the search takes
        const int special = (character != '\0') &&
                            (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = "\\^$.|?*+()[]{}",
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = (embed_u8)character) != EMBED_NULL);
        if (special)
        {
            mmgr_line_ch(&pattern.line, '\\');
        }
        mmgr_line_ch(&pattern.line, character);
    }
    TablePattern lines;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lines, .bytes = EMBED_SIZEOF(lines), .val = 0);
    const int read = table_pattern_read(&lines, platform_text_bytes(&pattern), PLATFORM_TIER_TEMPORARY);
    const unsigned long long first_found = found_links->count;
    for (unsigned long long chain_at = 0ULL; read && (chain_at < carriers->count); chain_at += 1ULL)
    {
        const CarrierChain *const chain = &carriers->chain[chain_at];
        const char *const chain_bytes = chain->text;
        TableWalk walk;
        table_walk_begun(&walk, &lines, chain_bytes, chain->length);
        long link_at = 0;
        unsigned long long counted_to = 0ULL;
        while (table_walk_next(&walk))
        {
            const RegexpSpan whole = walk.match.group[0];
            for (; counted_to < whole.from; counted_to += 1ULL)
            {
                link_at += (chain_bytes[counted_to] == '\n') ? 1 : 0;
            }
            const CarrierPiece found = {&chain_bytes[whole.from], (embed_word)(whole.to - whole.from)};
            const long delta = carrier_form_delta(&chain->links, chain->cases_defined, found, link_at);
            FoundLink link;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &link, .bytes = EMBED_SIZEOF(link), .val = 0);
            link.chain = chain->number;
            link.link_at = link_at;
            for (unsigned int group_at = 0u; group_at < FOUND_GROUPS; group_at += 1u)
            {
                link.group[group_at] = walk.match.group[group_at];
            }
            // the largest long, all its bits but the sign set, which the shift of the largest unsigned long gives
            link.delta = (delta < 0) ? (long)(~0UL >> 1u) : delta;
            link.registers = chain->registers;
            link.operands = chain->operands;
            (void)platform_array_appended(found_links, &link);
        }
        table_walk_ended(&walk);
    }
    if (read)
    {
        table_pattern_ended(&lines);
    }
    platform_text_ended(&pattern);
    // The links in the order of their vectors, the least first. A form the cases reach as the carrier loaded them
    // answers of the form alone. The put tries links of one vector in an order drawn from the seed and the forms
    // `drawn_for` names alone. No other pair, put or settled, moves the order of these
    FoundLink *const own = (FoundLink *)platform_array_at(found_links, first_found);
    const unsigned long long own_count = found_links->count - first_found;
    if (own == EMBED_NULL)
    {
        return;
    }
    (void)identity_sorted(own, own_count, vector_below);
    const unsigned long long drawn_hash = record_hash(
        drawn_for, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = drawn_for, .cap = PLATFORM_TEXT_TO_TERMINATOR), seed);
    // the seed's words as the sequence takes them: the hash's low and high words, and the seed cut to a word
    const unsigned int words[3] = {(unsigned int)(drawn_hash & 0xffffffffULL), (unsigned int)(drawn_hash >> 32u),
                                   (unsigned int)seed};
    TableDraw drawn;
    table_draw_sequenced(&drawn, words, 3u);
    for (unsigned long long first = 0ULL; first < own_count;)
    {
        unsigned long long last = first;
        while ((last < own_count) && vector_same(&own[last], &own[first]))
        {
            last += 1ULL;
        }
        table_shuffled(&own[first], last - first, &drawn);
        first = last;
    }
}

void cuts_queried(const IdentityCode *codes, unsigned long long count, const int *dangerous, const unsigned int *places,
                  const RunQuestion *question, unsigned long long *queries, unsigned int mark, PlatformArray *questions)
{
    const unsigned int max = 255u;
    // The array holds the `count` records and then the answers of each, as many as the cases. The answers take the
    // elements past the records, as many as they fill. The records end on an 8-byte boundary, and the answers start
    // there. Each cut reads the cases of `question` and copies none of them
    static_assert((EMBED_SIZEOF(RunQuestion) % EMBED_SIZEOF(unsigned long long)) == 0u,
                  "RunQuestion: the answers after the records must start on an 8-byte boundary");
    const unsigned long long answer_bytes = count * question->cases * EMBED_SIZEOF(question->answered[0]);
    const unsigned long long answer_elements =
        (answer_bytes + EMBED_SIZEOF(RunQuestion) - 1ULL) / EMBED_SIZEOF(RunQuestion);
    (void)platform_array_counted(questions, 0ULL);
    (void)platform_array_counted(questions, count + answer_elements);
    unsigned long long *const answers = (unsigned long long *)platform_array_at(questions, count);
    // the questions carried and each one's danger, the round and the round after, at max every cut
    RunQuestion **const carried =
        (RunQuestion **)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(RunQuestion *),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const carried_dangerous = (int *)platform_cell_taken(((count != 0ULL) ? count : 1ULL) * EMBED_SIZEOF(int),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((carried == EMBED_NULL) || (carried_dangerous == EMBED_NULL))
    {
        platform_cell_released(carried_dangerous, platform_place_g_program_owner);
        platform_cell_released(carried, platform_place_g_program_owner);
        return;
    }
    unsigned long long carried_count = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if (codes[at].count == 0ULL)
        {
            continue;
        }
        RunQuestion *const cut = (RunQuestion *)platform_array_at(questions, at);
        cut->code = (const unsigned char *)codes[at].cell;
        cut->code_size = codes[at].count;
        cut->registers = ((mark != 0u) && (mark < max)) ? mark : max;
        cut->place = (places != EMBED_NULL) ? places[at] : RUN_PLACE_NONE;
        cut->cases = question->cases;
        cut->word = question->word;
        cut->answered = &answers[at * question->cases];
        carried[carried_count] = cut;
        carried_dangerous[carried_count] = (dangerous != EMBED_NULL) ? dangerous[at] : 0;
        carried_count += 1ULL;
    }
    *queries += carried_count;
    if (carried_count != 0ULL)
    {
        // one round's cuts are far below 2^32
        queries_carried(carried, carried_dangerous, (unsigned int)carried_count);
    }
    // the cuts refused at the mark go again at the max, after those kept in the cells' front
    unsigned long long again = 0ULL;
    for (unsigned long long at = 0ULL; at < carried_count; at += 1ULL)
    {
        RunQuestion *const cut = carried[at];
        if ((cut->outcome != RUN_ANSWERED) && (cut->registers != max))
        {
            cut->registers = max;
            carried[again] = cut;
            carried_dangerous[again] = carried_dangerous[at];
            again += 1ULL;
        }
    }
    *queries += again;
    if (again != 0ULL)
    {
        // one round's cuts are far below 2^32
        queries_carried(carried, carried_dangerous, (unsigned int)again);
    }
    platform_cell_released(carried_dangerous, platform_place_g_program_owner);
    platform_cell_released(carried, platform_place_g_program_owner);
}

// the operation the first token of `tokens` names, its word before the first `.`
static CarrierPiece first_stem(const PlatformArray *tokens)
{
    const CarrierPiece token = identity_piece_at(tokens, 0ULL);
    const char *const dot =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = token.text, .cap = token.length, .byte = '.');
    // the dot lies within the token
    const CarrierPiece stem = {token.text, (dot != EMBED_NULL) ? (embed_word)(dot - token.text) : token.length};
    return stem;
}

// the conditions of `from` put into `into`, in their order and each once
static void conditions_joined(FormConditions *into, const FormConditions *from)
{
    for (unsigned int at = 0u; at < from->count; at += 1u)
    {
        int held = 0;
        for (unsigned int each = 0u; each < into->count; each += 1u)
        {
            held |= identity_same(into->condition[each].text, from->condition[at].text) ? 1 : 0;
        }
        if (held || (into->count >= FORM_CONDITIONS_MAX))
        {
            continue;
        }
        unsigned int place = into->count;
        while ((place > 0u) && (identity_order_text(into->condition[place - 1u].text, from->condition[at].text) > 0))
        {
            into->condition[place] = into->condition[place - 1u];
            place -= 1u;
        }
        into->condition[place] = from->condition[at];
        into->count += 1u;
    }
}

static PairCategories pair_categories(const Ruleset *sass, const char *first, const char *second)
{
    FormNames first_names;
    FormNames second_names;
    PlatformText first_marked;
    PlatformText second_marked;
    identity_text_begun(&first_marked);
    identity_text_begun(&second_marked);
    (void)marked(sass, first, &first_names, &first_marked);
    (void)marked(sass, second, &second_names, &second_marked);
    const char *const first_bytes = platform_text_bytes(&first_marked);
    const char *const second_bytes = platform_text_bytes(&second_marked);
    const char *const first_text = (first_bytes != EMBED_NULL) ? first_bytes : "";
    const char *const second_text = (second_bytes != EMBED_NULL) ? second_bytes : "";
    static thread_local FormBinding t_bound;
    static thread_local FormBinding t_fixed;
    const int structural = (form_unified(sass, first_text, second_text, &t_bound, &t_fixed) && (t_fixed.count != 0u)) ||
                           (form_unified(sass, second_text, first_text, &t_bound, &t_fixed) && (t_fixed.count != 0u));
    const int launched =
        (first_text[0] != '\0') && (second_text[0] != '\0') && form_launched(first_text) && form_launched(second_text);
    PlatformArray first_tokens;
    PlatformArray second_tokens;
    identity_pieces_begun(&first_tokens);
    identity_pieces_begun(&second_tokens);
    form_tokens(carrier_piece_of(first_text), &first_tokens);
    form_tokens(carrier_piece_of(second_text), &second_tokens);
    int two_operations = (first_tokens.count != 0ULL) && (second_tokens.count != 0ULL);
    if (two_operations)
    {
        const CarrierPiece one = first_stem(&first_tokens);
        const CarrierPiece other = first_stem(&second_tokens);
        two_operations = (one.length != other.length) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one.text,
                                                                     .other = other.text, .bytes = one.length) != 0);
    }
    platform_array_ended(&first_tokens);
    platform_array_ended(&second_tokens);
    FormConditions first_conditions;
    FormConditions second_conditions;
    FormConditions conditions;
    conditions.count = 0u;
    form_conditions(first_text, &first_conditions);
    form_conditions(second_text, &second_conditions);
    conditions_joined(&conditions, &first_conditions);
    conditions_joined(&conditions, &second_conditions);
    const int compared = (first_conditions.count != 0u) && (second_conditions.count != 0u);
    int ordered = 0;
    int equal = compared;
    for (unsigned int at = 0u; at < conditions.count; at += 1u)
    {
        const char *const condition = conditions.condition[at].text;
        ordered |= (identity_same(condition, "LT") || identity_same(condition, "LE") ||
                    identity_same(condition, "GT") || identity_same(condition, "GE"))
                       ? 1
                       : 0;
        equal &= (identity_same(condition, "EQ") || identity_same(condition, "NE")) ? 1 : 0;
    }
    const int placed = form_launched(first_text) || form_launched(second_text);
    const int ranged = form_ranged(first_text) || form_ranged(second_text);
    const int controlled = form_controls(first_text) || form_controls(second_text);
    const int switched = form_switches(first_text) || form_switches(second_text);
    const int operated = form_operates(first_text) || form_operates(second_text);
    const int commuted = form_commutes(first_text) || form_commutes(second_text);
    const int verbed = form_verbs(first_text) || form_verbs(second_text);
    platform_text_ended(&first_marked);
    platform_text_ended(&second_marked);
    PairCategories categories;
    VerbaLinea line = mmgr_line_over(categories.text, EMBED_SIZEOF(categories.text));
    mmgr_line_put(&line, structural ? " structural" : "");
    mmgr_line_put(&line, launched ? " pragmatic" : "");
    mmgr_line_put(&line, two_operations ? " syntactic" : "");
    mmgr_line_put(&line, compared ? " comparison" : "");
    mmgr_line_put(&line, equal ? " equality" : "");
    mmgr_line_put(&line, (compared && ordered) ? " order" : "");
    mmgr_line_put(&line, operated ? " operation" : "");
    mmgr_line_put(&line, commuted ? " commutative" : "");
    mmgr_line_put(&line, verbed ? " verb" : "");
    mmgr_line_put(&line, ranged ? " range" : "");
    mmgr_line_put(&line, placed ? " vector" : "");
    mmgr_line_put(&line, controlled ? " control" : "");
    mmgr_line_put(&line, switched ? " switch" : "");
    (void)mmgr_line_finish(&line);
    return categories;
}

// 1 where the line `line` is `pair <one> <other>`
static int pair_line_is(CarrierPiece line, const char *one, const char *other)
{
    char wanted[CARRIER_TEXT_MAX * 2u];
    VerbaLinea wanted_line = mmgr_line_over(wanted, EMBED_SIZEOF(wanted));
    mmgr_line_put(&wanted_line, "pair ");
    mmgr_line_put(&wanted_line, one);
    mmgr_line_ch(&wanted_line, ' ');
    mmgr_line_put(&wanted_line, other);
    (void)mmgr_line_finish(&wanted_line);
    return identity_piece_is(line, wanted);
}

void pair_beneath(const CarrierPiece *bridge, unsigned long long count, const char *first, const char *second,
                  PlatformArray *beneath)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if (!pair_line_is(bridge[at], first, second) && !pair_line_is(bridge[at], second, first))
        {
            continue;
        }
        for (unsigned long long under = at + 1ULL; under < count; under += 1ULL)
        {
            const CarrierPiece line = bridge[under];
            const int verdict = piece_starts(line, "open ") || piece_starts(line, "closed ");
            const int set = (line.length > 10u) &&
                            (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length,
                                        .byte = ' ') == EMBED_NULL) &&
                            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &line.text[line.length - 10u],
                                        .other = "_coherence", .bytes = 10u) == 0);
            const int named = piece_starts(line, "concept_coherence ") || piece_starts(line, "intent_coherence ");
            if (!verdict && !set && !named)
            {
                break;
            }
            (void)platform_array_appended(beneath, &line);
        }
        break;
    }
}

static PairVerdict pair_verdicts_joined(const char *one_way, const char *other_way)
{
    PairVerdict joined;
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = one_way, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "closed ", .ci = EMBED_FALSE))
    {
        (void)IDENTITY_SET_TEXT(joined, one_way);
        return joined;
    }
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = other_way, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "closed ", .ci = EMBED_FALSE))
    {
        (void)IDENTITY_SET_TEXT(joined, other_way);
        return joined;
    }
    const unsigned long long one =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = one_way, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "open ",
                   .ci = EMBED_FALSE)
            ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = one_way + 5, .end = EMBED_NULL, .base = 10)
            : 0ULL;
    const unsigned long long other =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = other_way, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "open ", .ci = EMBED_FALSE)
            ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = other_way + 5, .end = EMBED_NULL, .base = 10)
            : 0ULL;
    VerbaLinea line = mmgr_line_over(joined.text, EMBED_SIZEOF(joined.text));
    mmgr_line_put(&line, "open ");
    mmgr_line_decimal(&line, one + other, 1u);
    (void)mmgr_line_finish(&line);
    return joined;
}

static void pair_row_passed(const char *first, const char *second, int read, unsigned long long reads,
                            const char *verdict)
{
    const int closed = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "closed ", .ci = EMBED_FALSE);
    const int open = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "open ", .ci = EMBED_FALSE);
    const embed_word verdict_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word closing_length = closed ? (verdict_length - 7u) : 0u;
    unsigned long long row[2u + 8] = {
        0ULL,
        0ULL,
        table_text(first, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = first, .cap = PLATFORM_TEXT_TO_TERMINATOR)),
        table_text(second, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = second, .cap = PLATFORM_TEXT_TO_TERMINATOR)),
        closed ? 1ULL : 0ULL,
        open ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = verdict + 5, .end = EMBED_NULL, .base = 10) : 0ULL,
        table_text(closed ? (verdict + 7) : "", closing_length),
        read ? 1ULL : 0ULL,
        read ? reads : 0ULL,
        table_text(verdict, verdict_length)};
    who_words(WHO_HERE, row);
    qry_member_append("pairs", row, EMBED_SIZEOF(row), QRY_ORDINARY);
}

// The cost: each arrangement put at a link of its operator's word and the part's clock read around it

static int node_written(const Ruleset *sass, unsigned char precept, unsigned char left, unsigned char right,
                        const char *const *operands, unsigned int count, const char *ones, const char *to,
                        unsigned int next, PlatformText *out)
{
    PreceptTree tree;
    tree.count = 1u;
    const PreceptNode node = {precept, left, right};
    tree.node[0] = node;
    return arrangement_written(sass, &tree, operands, count, ones, to, next, out);
}

// 1 where the terminated `text`, whole, is a register of the file, R and its number
static int named_register(const char *text)
{
    static TablePatternOnce s_named;
    TableMatch match;
    return table_matched(table_once(&s_named, "R[0-9]+", 1), text,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                         &match);
}

// 1 where `after` names the register `written` again, a register of the file not followed by a digit
static int named_again(CarrierPiece after, const char *written)
{
    PlatformText source;
    identity_text_begun(&source);
    mmgr_line_put(&source.line, "(^|[^A-Za-z0-9_])");
    mmgr_line_put(&source.line, written);
    mmgr_line_put(&source.line, "([^0-9]|$)");
    TablePattern pattern;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pattern, .bytes = EMBED_SIZEOF(pattern), .val = 0);
    const int read = table_pattern_read(&pattern, platform_text_bytes(&source), PLATFORM_TIER_TEMPORARY);
    TableMatch match;
    const int found = read && table_search(&pattern, after.text, after.length, &match);
    if (read)
    {
        table_pattern_ended(&pattern);
    }
    platform_text_ended(&source);
    return found;
}

// the lines a found text holds: its line ends, and one more where it does not end at one
static long found_lines(CarrierPiece found)
{
    // a found text is at max one file's lines, which a long counts
    const long lines = (long)carrier_separators_counted(found, '\n');
    return lines + (((found.length != 0u) && (found.text[found.length - 1u] == '\n')) ? 0 : 1);
}

// The clock read twice at the link `found_link` of `chain`, with the difference of the two, cut into the chain in the
// link's place, onto `cut`. 1, or 0 where it cannot cut the chain there
static int clock_cut_written(const Ruleset *sass, const CarrierChain *chain, const FoundLink *found_link,
                             CarrierPiece found, PlatformText *cut)
{
    const unsigned int base = chain->registers;
    const IdentityName start = ruleset_register_name(sass, "file", base + 1u);
    const IdentityName end = ruleset_register_name(sass, "file", base + 2u);
    const char *const clock_operands[2] = {end.text, start.text};
    PlatformText clock;
    identity_text_begun(&clock);
    mmgr_line_put(&clock.line, "\tCS2R.32 \t");
    mmgr_line_put(&clock.line, start.text);
    mmgr_line_put(&clock.line, ", SR_CLOCKLO;\n\tCS2R.32 \t");
    mmgr_line_put(&clock.line, end.text);
    mmgr_line_put(&clock.line, ", SR_CLOCKLO;\n");
    (void)node_written(sass, PRECEPT_SUB, PRECEPT_LEFT, PRECEPT_RIGHT, clock_operands, 2u, "", end.text, base + 4u,
                       &clock);
    const char *const clock_bytes = platform_text_bytes(&clock);
    const int cut_ok =
        carrier_cut_at_read(&chain->links, chain->cases_defined, chain->text, found_link->link_at, found_lines(found),
                            end.text, (clock_bytes != EMBED_NULL) ? clock_bytes : "", 0, cut);
    platform_text_ended(&clock);
    return cut_ok;
}

static int operator_link(const Ruleset *sass, const Carriers *carriers, unsigned long seed, const char *operator_name,
                         const CostRows *rows, const unsigned long long *own, unsigned long long own_count,
                         OperatorLink *link)
{
    link->word = EMBED_NULL;
    identity_text_begun(&link->clock_cut);
    for (unsigned long long at = 0ULL; (link->word == EMBED_NULL) && (at < own_count); at += 1ULL)
    {
        const CostRow *const row = &rows->row[own[at]];
        link->word = (row->tree.count == 0u) ? EMBED_NULL : word_produced(&row->tree);
    }
    FormNames names;
    names.count = 0u;
    PlatformText text;
    identity_text_begun(&text);
    const int written_form = (link->word != EMBED_NULL) && marked(sass, link->word->name, &names, &text);
    const char *const text_bytes = platform_text_bytes(&text);
    if (!written_form || (text_bytes == EMBED_NULL) || (text_bytes[0] == '\0') || (names.count != 3u))
    {
        link->word = EMBED_NULL;
        platform_text_ended(&text);
        return 0;
    }
    static thread_local FormGroups t_group;
    FormGroups &group = t_group;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &group, .bytes = EMBED_SIZEOF(group), .val = 0);
    PlatformArray found_links;
    platform_array_begun(&found_links, EMBED_SIZEOF(FoundLink), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    links_of(carriers, seed, text_bytes, &group, operator_name, &found_links);
    platform_text_ended(&text);
    int linked = 0;
    for (unsigned long long found_at = 0ULL; !linked && (found_at < found_links.count); found_at += 1ULL)
    {
        const FoundLink found_link = *(const FoundLink *)platform_array_at(&found_links, found_at);
        const CarrierChain *const chain = carrier_chain_of(carriers, found_link.chain.text);
        if (chain == EMBED_NULL)
        {
            continue;
        }
        const char *const chain_text = chain->text;
        // the value of each of the word's three parameters, by its place: what the group of its marker matched
        IdentityName given[3];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = given, .bytes = EMBED_SIZEOF(given), .val = 0);
        for (unsigned int marker = 0u; marker < FORM_MARKERS; marker += 1u)
        {
            const unsigned int parameter = marker - (unsigned int)'A';
            const unsigned int at_group = group.group[marker];
            if ((at_group != 0u) && (marker >= (unsigned int)'A') && (parameter < 3u) && (at_group < FOUND_GROUPS))
            {
                const CarrierPiece value = found_group(&found_link, at_group, chain_text);
                (void)IDENTITY_SET(given[parameter], value.text, value.length);
            }
        }
        const CarrierPiece found = found_group(&found_link, 0u, chain_text);
        const CarrierPiece after = {found.text + found.length,
                                    chain->length - (embed_word)(found.text + found.length - chain_text)};
        if (!named_register(given[0].text) || !named_register(given[1].text) || !named_register(given[2].text) ||
            !named_again(after, given[0].text) ||
            !carrier_form_carries(&chain->links, chain->cases_defined, found, found_link.link_at) ||
            (chain->registers == 0u))
        {
            continue;
        }
        platform_text_reset(&link->clock_cut);
        if (!clock_cut_written(sass, chain, &found_link, found, &link->clock_cut))
        {
            continue;
        }
        link->link = found_link;
        link->operands[0] = given[1];
        link->operands[1] = given[2];
        link->to = given[0];
        link->base = chain->registers;
        link->link_at = found_link.link_at;
        link->form_lines = found_lines(found);
        linked = 1;
    }
    platform_array_ended(&found_links);
    return linked;
}

// `placed` with each place `{n}` filled as the relation's tuple is, onto `line`: `{0}` the first word, `{1}` the second
// and `{2}` the answer, the register written `to`
static void placed_filled(const char *placed, const char *to, const char *left, const char *right, VerbaLinea *line)
{
    const char *const filled[3] = {left, right, to};
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = placed, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        const int place = ((at + 2u) < length) && (placed[at] == '{') && (placed[at + 1u] >= '0') &&
                          (placed[at + 1u] <= '2') && (placed[at + 2u] == '}');
        if (place)
        {
            mmgr_line_put(line, filled[placed[at + 1u] - '0']);
            at += 2u;
            continue;
        }
        mmgr_line_ch(line, placed[at]);
    }
}

// the machine file's forms a cost queries, as the vendor's writer placed them. The blob's row, then the least and the
// max its clock read, and what came of it
struct CostForm
{
    FormsBlobRow row;
    unsigned long long least;
    unsigned long long max;
    CostVerdict verdict;
};

// Every question of the job, written before the job puts any. Its code, the registers it declares, the row it queries
// of, or the link whose clock it reads alone where it is past every row. Then whether it checks the row against the
// host or reads its clock. `form` is the machine file's form the question reads the clock over, -1 where it is an
// arrangement's or a link's own
struct Planned
{
    IdentityCode code;
    unsigned int mark;
    unsigned long long row;
    int host_checked;
    IdentityName chain;
    long form;
};

// the terminated `text` put into code by the vendor's writer into `code`, which it replaces; nothing where the text is
// empty
static void assembled(const char *machine_path, const char *text, IdentityCode *code)
{
    platform_array_ended(code);
    if ((text != EMBED_NULL) && (text[0] != '\0'))
    {
        vendor_assembled(machine_path, text, code);
    }
}

// a line of the cost's table on `table`: `head`, `first` and `second`, then a line's end
static void table_said(RunWritten *table, const char *head, const char *first, const char *second)
{
    mmgr_line_put(&table->text.line, head);
    mmgr_line_put(&table->text.line, first);
    mmgr_line_put(&table->text.line, second);
    mmgr_line_ch(&table->text.line, '\n');
}

// the greatest common divisor of two counts, 0 where both are 0
static unsigned long long cost_divisor(unsigned long long one, unsigned long long other)
{
    while (other != 0ULL)
    {
        const unsigned long long rest = one % other;
        one = other;
        other = rest;
    }
    return one;
}

// a row's verdict where it has none
static void row_left(CostRow *row, const char *verdict)
{
    if (row->verdict.text[0] == '\0')
    {
        (void)IDENTITY_SET_TEXT(row->verdict, verdict);
    }
}

static unsigned long long operator_end(const CostRows *rows, unsigned long long at)
{
    unsigned long long end = at;
    while ((end < rows->row_count) && identity_same(rows->row[rows->by_operator[end]].field[0].text,
                                                    rows->row[rows->by_operator[at]].field[0].text))
    {
        end += 1ULL;
    }
    return end;
}

// the places of the cases the cost goes over
static unsigned int s_cost_places[RUN_CASES_MAX];

// What the cost holds while it writes and puts its questions, each a cell of the temporary tier. The forms, the plan,
// the least each link's clock read alone, and the clock of each row's link, COST_NONE where it has none
#define COST_NONE (~0ULL)

struct CostHeld
{
    CostForm *form;
    unsigned long long form_count;
    Planned *planned;
    unsigned long long planned_count;
    unsigned long long *clock_least;
    unsigned long long clock_count;
    unsigned long long *row_link;
};

static void cost_held_ended(CostHeld *held)
{
    for (unsigned long long at = 0ULL; (held->planned != EMBED_NULL) && (at < held->planned_count); at += 1ULL)
    {
        platform_array_ended(&held->planned[at].code);
    }
    platform_cell_released(held->row_link, platform_place_g_program_owner);
    platform_cell_released(held->clock_least, platform_place_g_program_owner);
    platform_cell_released(held->planned, platform_place_g_program_owner);
    platform_cell_released(held->form, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = held, .bytes = EMBED_SIZEOF(*held), .val = 0);
}

// The forms of the blob `forms`, the plan's room and the clocks' room, into `held`, each cell taken once at its bound.
// Two questions a row and one clock an operator, at max one a row, and one question a form. 1, or 0 where the pool
// cannot meet a cell
static int cost_held_taken(const char *forms, const CostRows *rows, CostHeld *held)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = held, .bytes = EMBED_SIZEOF(*held), .val = 0);
    // the latest blob of `forms` read where the run stores it, one row a form (forms_blob.h)
    const unsigned char *blob = EMBED_NULL;
    unsigned long long blob_size = 0ULL;
    if ((forms == EMBED_NULL) || !qry_member_blob(forms, &blob, &blob_size, EMBED_NULL))
    {
        blob = EMBED_NULL;
        blob_size = 0ULL;
    }
    const unsigned long long form_count = blob_size / EMBED_SIZEOF(FormsBlobRow);
    const unsigned long long rows_count = rows->row_count;
    held->form = (CostForm *)platform_cell_cleared((form_count != 0ULL) ? form_count : 1ULL, EMBED_SIZEOF(CostForm),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned long long planned_room = (3ULL * rows_count) + form_count + 1ULL;
    held->planned = (Planned *)platform_cell_cleared(planned_room, EMBED_SIZEOF(Planned),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    held->clock_least = (unsigned long long *)platform_cell_cleared(
        rows_count + 1ULL, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    held->row_link = (unsigned long long *)platform_cell_cleared(
        rows_count + 1ULL, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((held->form == EMBED_NULL) || (held->planned == EMBED_NULL) || (held->clock_least == EMBED_NULL) ||
        (held->row_link == EMBED_NULL))
    {
        cost_held_ended(held);
        return 0;
    }
    for (unsigned long long at = 0ULL; at < rows_count; at += 1ULL)
    {
        held->row_link[at] = COST_NONE;
    }
    for (unsigned long long row_at = 0ULL; row_at < form_count; row_at += 1ULL)
    {
        CostForm *const form = &held->form[row_at];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &form->row, .src = blob + (row_at * EMBED_SIZEOF(FormsBlobRow)),
                   .bytes = EMBED_SIZEOF(form->row));
        form->row.relation[EMBED_SIZEOF(form->row.relation) - 1u] = '\0';
        form->row.text[EMBED_SIZEOF(form->row.text) - 1u] = '\0';
        const int two_words = identity_has(form->row.text, "{0}") && identity_has(form->row.text, "{1}") &&
                              identity_has(form->row.text, "{2}") && !identity_has(form->row.text, "{3}");
        form->least = 0xFFFFFFFFFFFFFFFFULL;
        form->max = 0ULL;
        (void)IDENTITY_SET_TEXT(form->verdict, two_words ? "" : "no two-word places");
    }
    held->form_count = form_count;
    return 1;
}

// a question put after the plan's others
static void planned_added(CostHeld *held, const IdentityCode *code, unsigned int mark, unsigned long long row,
                          int host_checked, const IdentityName *chain, long form)
{
    Planned *const plan = &held->planned[held->planned_count];
    plan->code = *code;
    plan->mark = mark;
    plan->row = row;
    plan->host_checked = host_checked;
    plan->chain = *chain;
    plan->form = form;
    held->planned_count += 1ULL;
}
// The questions of one operator's arrangements at its link onto the plan. The link's clock alone, then each
// arrangement written at the link, and its clock read over it written COST_REPEATS times. Each time reads the last
// time's result as its first operand
static void operator_planned(const Ruleset *sass, const char *machine_path, OperatorLink *at_link,
                             const CarrierChain *chain, CostRows *rows, const unsigned long long *own,
                             unsigned long long own_count, CostHeld *held)
{
    const unsigned int base = at_link->base;
    const RegexpSpan whole = at_link->link.group[0];
    const IdentityName ones = ruleset_register_name(sass, "file", base);
    const IdentityName start = ruleset_register_name(sass, "file", base + 1u);
    const IdentityName end = ruleset_register_name(sass, "file", base + 2u);
    const IdentityName last = ruleset_register_name(sass, "file", base + 3u);
    const unsigned int mark = base + 4u + PRECEPT_NODES;
    PlatformText ones_written;
    identity_text_begun(&ones_written);
    (void)node_written(sass, PRECEPT_NOT, PRECEPT_ZERO, PRECEPT_NONE, EMBED_NULL, 0u, "", ones.text, base + 4u,
                       &ones_written);
    const char *const ones_bytes = platform_text_bytes(&ones_written);
    const char *const ones_text = (ones_bytes != EMBED_NULL) ? ones_bytes : "";
    const unsigned long long clock_at = held->clock_count;
    held->clock_least[clock_at] = 0xFFFFFFFFFFFFFFFFULL;
    held->clock_count += 1ULL;
    {
        IdentityCode code;
        identity_code_begun(&code, PLATFORM_TIER_TEMPORARY);
        assembled(machine_path, platform_text_bytes(&at_link->clock_cut), &code);
        planned_added(held, &code, mark, rows->row_count + clock_at, 0, &at_link->link.chain, -1);
    }
    const char *const operands[2] = {at_link->operands[0].text, at_link->operands[1].text};
    for (unsigned long long own_at = 0ULL; own_at < own_count; own_at += 1ULL)
    {
        const unsigned long long at = own[own_at];
        CostRow *const row = &rows->row[at];
        if (row->verdict.text[0] != '\0')
        {
            continue;
        }
        PlatformText located;
        identity_text_begun(&located);
        if (!arrangement_written(sass, &row->tree, operands, 2u, ones.text, at_link->to.text, base + 4u, &located) ||
            (ones_text[0] == '\0'))
        {
            platform_text_ended(&located);
            (void)IDENTITY_SET_TEXT(row->verdict, "unwritable");
            continue;
        }
        PlatformText whole_text;
        identity_text_begun(&whole_text);
        (void)mmgr_line_put_n(&whole_text.line, chain->text, (embed_word)whole.from);
        mmgr_line_put(&whole_text.line, ones_text);
        identity_text_put(&whole_text, &located);
        mmgr_line_put(&whole_text.line, chain->text + whole.to);
        platform_text_ended(&located);
        IdentityCode code;
        identity_code_begun(&code, PLATFORM_TIER_TEMPORARY);
        assembled(machine_path, platform_text_bytes(&whole_text), &code);
        platform_text_ended(&whole_text);
        if (code.count == 0ULL)
        {
            platform_array_ended(&code);
            (void)IDENTITY_SET_TEXT(row->verdict, "unassembled");
            continue;
        }
        PlatformText block;
        identity_text_begun(&block);
        mmgr_line_put(&block.line, ones_text);
        mmgr_line_put(&block.line, "\tCS2R.32 \t");
        mmgr_line_put(&block.line, start.text);
        mmgr_line_put(&block.line, ", SR_CLOCKLO;\n");
        for (unsigned int again = 0u; again < COST_REPEATS; again += 1u)
        {
            const char *const repeated[2] = {(again == 0u) ? at_link->operands[0].text : last.text,
                                             at_link->operands[1].text};
            (void)arrangement_written(sass, &row->tree, repeated, 2u, ones.text, last.text, base + 4u, &block);
        }
        const char *const clock_operands[2] = {end.text, start.text};
        mmgr_line_put(&block.line, "\tCS2R.32 \t");
        mmgr_line_put(&block.line, end.text);
        mmgr_line_put(&block.line, ", SR_CLOCKLO;\n");
        (void)node_written(sass, PRECEPT_SUB, PRECEPT_LEFT, PRECEPT_RIGHT, clock_operands, 2u, "", end.text, base + 4u,
                           &block);
        PlatformText cut;
        identity_text_begun(&cut);
        const char *const block_bytes = platform_text_bytes(&block);
        (void)carrier_cut_at_read(&chain->links, chain->cases_defined, chain->text, at_link->link_at,
                                  at_link->form_lines, end.text, (block_bytes != EMBED_NULL) ? block_bytes : "", 0,
                                  &cut);
        platform_text_ended(&block);
        IdentityCode clocked;
        identity_code_begun(&clocked, PLATFORM_TIER_TEMPORARY);
        assembled(machine_path, platform_text_bytes(&cut), &clocked);
        platform_text_ended(&cut);
        if (clocked.count == 0ULL)
        {
            platform_array_ended(&code);
            platform_array_ended(&clocked);
            (void)IDENTITY_SET_TEXT(row->verdict, "unassembled");
            continue;
        }
        planned_added(held, &code, mark, at, 1, &at_link->link.chain, -1);
        planned_added(held, &clocked, mark, at, 0, &at_link->link.chain, -1);
        held->row_link[at] = clock_at;
    }
    platform_text_ended(&ones_written);
}

// Each form of the machine file written at the forms' link onto the plan, its clock read over it written COST_REPEATS
// times. Each time reads the last time's result as its first operand
static void forms_planned(const Ruleset *sass, const char *machine_path, const Carriers *carriers,
                          const OperatorLink *forms_link, int forms_linked, CostHeld *held)
{
    for (unsigned long long at = 0ULL; at < held->form_count; at += 1ULL)
    {
        CostForm *const form = &held->form[at];
        if (form->verdict.text[0] != '\0')
        {
            continue;
        }
        if (!forms_linked)
        {
            (void)IDENTITY_SET_TEXT(form->verdict, "no_link");
            continue;
        }
        const CarrierChain *const chain = carrier_chain_of(carriers, forms_link->link.chain.text);
        const IdentityName start = ruleset_register_name(sass, "file", forms_link->base + 1u);
        const IdentityName end = ruleset_register_name(sass, "file", forms_link->base + 2u);
        const IdentityName last = ruleset_register_name(sass, "file", forms_link->base + 3u);
        const unsigned int mark = forms_link->base + 4u + PRECEPT_NODES;
        const char *const clock_operands[2] = {end.text, start.text};
        PlatformText block;
        identity_text_begun(&block);
        mmgr_line_put(&block.line, "\tCS2R.32 \t");
        mmgr_line_put(&block.line, start.text);
        mmgr_line_put(&block.line, ", SR_CLOCKLO;\n");
        for (unsigned int again = 0u; again < COST_REPEATS; again += 1u)
        {
            mmgr_line_ch(&block.line, '\t');
            placed_filled(form->row.text, last.text, (again == 0u) ? forms_link->operands[0].text : last.text,
                          forms_link->operands[1].text, &block.line);
            mmgr_line_put(&block.line, ";\n");
        }
        mmgr_line_put(&block.line, "\tCS2R.32 \t");
        mmgr_line_put(&block.line, end.text);
        mmgr_line_put(&block.line, ", SR_CLOCKLO;\n");
        (void)node_written(sass, PRECEPT_SUB, PRECEPT_LEFT, PRECEPT_RIGHT, clock_operands, 2u, "", end.text,
                           forms_link->base + 4u, &block);
        PlatformText cut;
        identity_text_begun(&cut);
        const char *const block_bytes = platform_text_bytes(&block);
        if (chain != EMBED_NULL)
        {
            (void)carrier_cut_at_read(&chain->links, chain->cases_defined, chain->text, forms_link->link_at,
                                      forms_link->form_lines, end.text, (block_bytes != EMBED_NULL) ? block_bytes : "",
                                      0, &cut);
        }
        platform_text_ended(&block);
        IdentityCode clocked;
        identity_code_begun(&clocked, PLATFORM_TIER_TEMPORARY);
        assembled(machine_path, platform_text_bytes(&cut), &clocked);
        platform_text_ended(&cut);
        if (clocked.count == 0ULL)
        {
            platform_array_ended(&clocked);
            (void)IDENTITY_SET_TEXT(form->verdict, "unassembled");
            continue;
        }
        // a form's place among the forms is far below 2^63
        planned_added(held, &clocked, mark, 0ULL, 0, &forms_link->link.chain, (long)at);
    }
}

// What came back of the round, each question at its place in the plan. A row alike where the part answers it as the
// host does on every case, and the least each clock read
static void round_read(const CostHeld *held, const PlatformArray *questions, const RunQuestion *question,
                       const HostAnswers *host, CostRows *rows, CostForm *forms, unsigned long long *clock_least)
{
    for (unsigned long long at = 0ULL; at < held->planned_count; at += 1ULL)
    {
        const Planned *const each = &held->planned[at];
        const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, at);
        if (answer == EMBED_NULL)
        {
            continue;
        }
        if (each->form >= 0)
        {
            CostForm *const form = &forms[each->form];
            if (answer->outcome != RUN_ANSWERED)
            {
                VerbaLinea verdict_line = mmgr_line_over(form->verdict.text, EMBED_SIZEOF(form->verdict.text));
                mmgr_line_put(&verdict_line, "refused ");
                mmgr_line_put(&verdict_line, answer->refused);
                (void)mmgr_line_finish(&verdict_line);
                continue;
            }
            for (unsigned int place = 0u; place < question->cases; place += 1u)
            {
                const unsigned long long read = answer->answered[place] & 0xffffffffULL;
                form->least = (read < form->least) ? read : form->least;
                form->max = (read > form->max) ? read : form->max;
            }
            continue;
        }
        if (each->host_checked)
        {
            CostRow *const row = &rows->row[each->row];
            if (answer->outcome != RUN_ANSWERED)
            {
                VerbaLinea verdict_line = mmgr_line_over(row->verdict.text, EMBED_SIZEOF(row->verdict.text));
                mmgr_line_put(&verdict_line, "refused ");
                mmgr_line_put(&verdict_line, answer->refused);
                (void)mmgr_line_finish(&verdict_line);
                continue;
            }
            const HostCases *const cases = host_cases_of(host, each->chain.text);
            for (unsigned int place = 0u;
                 (row->verdict.text[0] == '\0') && (cases != EMBED_NULL) && (place < question->cases); place += 1u)
            {
                const unsigned int case_at = s_cost_places[place];
                if (bracket_contains(host_case(cases, case_at), answer->answered[place]) == 0)
                {
                    VerbaLinea verdict_line = mmgr_line_over(row->verdict.text, EMBED_SIZEOF(row->verdict.text));
                    mmgr_line_put(&verdict_line, "apart at case ");
                    mmgr_line_decimal(&verdict_line, case_at, 1u);
                    (void)mmgr_line_finish(&verdict_line);
                }
            }
            row_left(row, "alike");
            continue;
        }
        if (answer->outcome != RUN_ANSWERED)
        {
            continue;
        }
        unsigned long long least = 0xFFFFFFFFFFFFFFFFULL;
        for (unsigned int place = 0u; place < question->cases; place += 1u)
        {
            const unsigned long long read = answer->answered[place] & 0xffffffffULL;
            least = (read < least) ? read : least;
        }
        unsigned long long *const smallest =
            (each->row < rows->row_count) ? &rows->row[each->row].least : &clock_least[each->row - rows->row_count];
        *smallest = (least < *smallest) ? least : *smallest;
    }
}

// The reasons of the rows left, each its count, written after the summary in the order of their names
static void reasons_said(const IdentityName *reasons, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count;)
    {
        unsigned long long end = at;
        while ((end < count) && identity_same(reasons[end].text, reasons[at].text))
        {
            end += 1ULL;
        }
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, end - at, 1u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, reasons[at].text);
        platform_line_out_ended();
        at = end;
    }
}

// Each cost an exact rational in the part's clock count, written into its row's line, and each row's outcome onto
// `table`. The reason of each row left goes into `reasons`, which holds the rows' count, and its count into `left`. The
// answer is the count of rows costed
static unsigned int rows_costed(CostRows *rows, const CostHeld *held, RunWritten *table, IdentityName *reasons,
                                unsigned long long *left)
{
    unsigned int costed = 0u;
    *left = 0ULL;
    for (unsigned long long at = 0ULL; at < rows->row_count; at += 1ULL)
    {
        CostRow *const row = &rows->row[at];
        const unsigned long long linked = held->row_link[at];
        const unsigned long long clock = (linked == COST_NONE) ? 0xFFFFFFFFFFFFFFFFULL : held->clock_least[linked];
        const char *const verdict = row->verdict.text;
        const int alike = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "alike", .ci = EMBED_FALSE);
        if (!alike || (row->least == 0xFFFFFFFFFFFFFFFFULL) || (clock == 0xFFFFFFFFFFFFFFFFULL))
        {
            const embed_word reason_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = verdict,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ,");
            (void)IDENTITY_SET(reasons[*left], alike ? "untimed" : verdict, alike ? 7u : reason_length);
            *left += 1ULL;
            mmgr_line_put(&table->text.line, "  ");
            mmgr_line_put(&table->text.line, row->field[2].text);
            mmgr_line_put(&table->text.line, ": ");
            mmgr_line_put(&table->text.line, (verdict[0] == '\0') ? "unwritable" : verdict);
            mmgr_line_ch(&table->text.line, '\n');
            continue;
        }
        long long numerator = (long long)row->least - (long long)clock;
        long long denominator = COST_REPEATS;
        const long long divisor =
            (long long)cost_divisor((unsigned long long)((numerator < 0) ? -numerator : numerator), COST_REPEATS);
        numerator /= (divisor == 0) ? 1 : divisor;
        denominator /= (divisor == 0) ? 1 : divisor;
        VerbaLinea cost_line = mmgr_line_over(row->field[3].text, EMBED_SIZEOF(row->field[3].text));
        mmgr_line_decimal_signed(&cost_line, numerator);
        if (denominator != 1)
        {
            mmgr_line_ch(&cost_line, '/');
            mmgr_line_decimal_signed(&cost_line, denominator);
        }
        (void)mmgr_line_finish(&cost_line);
        (void)IDENTITY_SET_TEXT(row->field[4], "1");
        VerbaLinea joined = mmgr_line_over(rows->line[row->line].text, EMBED_SIZEOF(rows->line[row->line].text));
        for (unsigned int field = 0u; field < COST_FIELDS; field += 1u)
        {
            mmgr_line_put(&joined, (field == 0u) ? "" : "\t");
            mmgr_line_put(&joined, row->field[field].text);
        }
        (void)mmgr_line_finish(&joined);
        mmgr_line_put(&table->text.line, "  ");
        mmgr_line_put(&table->text.line, row->field[2].text);
        mmgr_line_put(&table->text.line, ": alike, ");
        mmgr_line_decimal(&table->text.line, row->least, 1u);
        mmgr_line_put(&table->text.line, " clocks over ");
        mmgr_line_decimal(&table->text.line, COST_REPEATS, 1u);
        mmgr_line_put(&table->text.line, ", the clock alone ");
        mmgr_line_decimal(&table->text.line, clock, 1u);
        mmgr_line_put(&table->text.line, ": ");
        mmgr_line_put(&table->text.line, row->field[3].text);
        mmgr_line_ch(&table->text.line, '\n');
        costed += 1u;
    }
    identity_sorted_in_place(reasons, *left, [](const IdentityName &one, const IdentityName &other) {
        return identity_order_text(one.text, other.text) < 0;
    });
    return costed;
}

// the bytes of one cost row of the .ksc, its terminator among them
#define COST_ROW_BYTES 192u

struct CostKscRow
{
    char text[COST_ROW_BYTES];
};

// Each form's cost and spread in the part's clock count onto `table` and as a row of the .ksc. Every cost row the .ksc
// contained let go for them. The answer is the count of forms costed
static unsigned int forms_costed_written(const CostHeld *held, unsigned long long clock_alone, const char *ksc,
                                         RunWritten *table)
{
    unsigned int forms_costed = 0u;
    CostKscRow *const rows = (CostKscRow *)platform_cell_taken(((held->form_count != 0ULL) ? held->form_count : 1ULL) *
                                                                   EMBED_SIZEOF(CostKscRow),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const char **const texts = (const char **)platform_cell_taken(
        ((held->form_count != 0ULL) ? held->form_count : 1ULL) * EMBED_SIZEOF(const char *),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int row_count = 0u;
    for (unsigned long long at = 0ULL; (rows != EMBED_NULL) && (texts != EMBED_NULL) && (at < held->form_count);
         at += 1ULL)
    {
        const CostForm *const form = &held->form[at];
        const char *const verdict = form->verdict.text;
        if ((verdict[0] != '\0') || (form->least == 0xFFFFFFFFFFFFFFFFULL) || (clock_alone == 0xFFFFFFFFFFFFFFFFULL))
        {
            mmgr_line_put(&table->text.line, "  ");
            mmgr_line_put(&table->text.line, form->row.text);
            mmgr_line_put(&table->text.line, ": ");
            mmgr_line_put(&table->text.line, (verdict[0] == '\0') ? "untimed" : verdict);
            mmgr_line_ch(&table->text.line, '\n');
            continue;
        }
        const unsigned long long least = (form->least > clock_alone) ? (form->least - clock_alone) : 0ULL;
        const unsigned long long spread = form->max - form->least;
        VerbaLinea row_line = mmgr_line_over(rows[row_count].text, EMBED_SIZEOF(rows[row_count].text));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, least, 16u);
        mmgr_line_put(&row_line, " cost ");
        mmgr_line_hex(&row_line, form->row.low, 16u);
        mmgr_line_put(&row_line, " ");
        mmgr_line_hex(&row_line, form->row.high, 16u);
        mmgr_line_put(&row_line, " ");
        mmgr_line_hex(&row_line, spread, 16u);
        (void)mmgr_line_finish(&row_line);
        texts[row_count] = rows[row_count].text;
        row_count += 1u;
        mmgr_line_put(&table->text.line, "  ");
        mmgr_line_put(&table->text.line, form->row.text);
        mmgr_line_put(&table->text.line, ": ");
        mmgr_line_decimal(&table->text.line, form->least, 1u);
        mmgr_line_put(&table->text.line, " clocks over ");
        mmgr_line_decimal(&table->text.line, COST_REPEATS, 1u);
        mmgr_line_put(&table->text.line, ", the clock alone ");
        mmgr_line_decimal(&table->text.line, clock_alone, 1u);
        mmgr_line_put(&table->text.line, ", the spread ");
        mmgr_line_decimal(&table->text.line, spread, 1u);
        mmgr_line_ch(&table->text.line, '\n');
        forms_costed += 1u;
    }
    if ((row_count != 0u) && !ksc_answers_write(ksc, "cost", texts, row_count))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity cost: the forms' costs could not be written to ");
        mmgr_line_put(output_line, ksc);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(texts, platform_place_g_program_owner);
    platform_cell_released(rows, platform_place_g_program_owner);
    return forms_costed;
}

// The cost pass writes the .kdm's section, every line after its first to its tail with each row costed in place of
// the one before. Its tail stays as it was (kdm.h). 1, or 0 where the write failed
static int kdm_costs_written(const CostRows *rows, const char *kdm)
{
    KdmFile written = {};
    // the rows' lines go into the file in one put. A .kdm holds fewer lines than an unsigned int counts
    const unsigned int count = (unsigned int)rows->line_count;
    const char **const section =
        (const char **)platform_cell_taken(((count != 0u) ? count : 1u) * EMBED_SIZEOF(const char *),
                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned int at = 0u; (section != EMBED_NULL) && (at < count); at += 1u)
    {
        section[at] = rows->line[at].text;
    }
    int written_ok = (section != EMBED_NULL) && kfile_lines_replaced(&written, 0u, 0u, section, count);
    const unsigned int tail = written_ok ? kdm_tail_at(&written) : 0u;
    // the section is each line after the first to the tail, but a who line, put back in `section` from its start
    unsigned int section_count = 0u;
    Who who;
    int who_present = 0;
    for (unsigned int at = 1u; at < tail; at += 1u)
    {
        if (!kfile_lines_who_line(section[at], &who, &who_present))
        {
            section[section_count] = section[at];
            section_count += 1u;
        }
    }
    char part[CARRIER_TEXT_MAX];
    VerbaLinea part_line = mmgr_line_over(part, EMBED_SIZEOF(part));
    const char *const first_line = (rows->line_count != 0ULL) ? rows->line[0].text : "";
    mmgr_line_put(&part_line, EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = first_line,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "kdm ", .ci = EMBED_FALSE)
                                  ? (first_line + 4)
                                  : "-");
    (void)mmgr_line_finish(&part_line);
    written_ok = written_ok && (section != EMBED_NULL) && kdm_section_written(&written, part, section, section_count) &&
                 kdm_write(&written, kdm);
    platform_cell_released(section, platform_place_g_program_owner);
    kdm_free(&written);
    return written_ok;
}

// a line on the output stream: the mode's name, then `first`, then `second`
static void cost_said(const char *first, const char *second)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity cost: ");
    mmgr_line_put(output_line, first);
    mmgr_line_put(output_line, second);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The plan of every operator's arrangements, the link's clock alone with each, onto `held`. The link the machine
// file's forms go at, the first any operator's arrangements go at, into `forms_link`. The answer is 1 where one is
static int operators_planned(const Ruleset *sass, const char *machine_path, const Carriers *carriers,
                             unsigned long seed, CostRows *rows, RunWritten *table, CostHeld *held,
                             OperatorLink *forms_link, unsigned long long *forms_clock_at)
{
    int forms_linked = 0;
    for (unsigned long long at = 0ULL; at < rows->row_count;)
    {
        const unsigned long long end = operator_end(rows, at);
        const unsigned long long *const own = &rows->by_operator[at];
        const unsigned long long own_count = end - at;
        const char *const name = rows->row[own[0]].field[0].text;
        at = end;
        OperatorLink operator_at_link;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &operator_at_link, .bytes = EMBED_SIZEOF(operator_at_link), .val = 0);
        if (!operator_link(sass, carriers, seed, name, rows, own, own_count, &operator_at_link))
        {
            platform_text_ended(&operator_at_link.clock_cut);
            if (operator_at_link.word == EMBED_NULL)
            {
                table_said(table, name, ": its arrangements produce no word of two reads the ruleset writes", "");
                for (unsigned long long each = 0ULL; each < own_count; each += 1ULL)
                {
                    row_left(&rows->row[own[each]], "unwritable");
                }
                continue;
            }
            mmgr_line_put(&table->text.line, name);
            mmgr_line_put(&table->text.line, ": no link of ");
            mmgr_line_put(&table->text.line, operator_at_link.word->name);
            mmgr_line_put(&table->text.line, " carries the cases with registers alone and can be cut");
            mmgr_line_ch(&table->text.line, '\n');
            for (unsigned long long each = 0ULL; each < own_count; each += 1ULL)
            {
                row_left(&rows->row[own[each]], "no_link");
            }
            continue;
        }
        const CarrierChain *const chain = carrier_chain_of(carriers, operator_at_link.link.chain.text);
        char address[64];
        VerbaLinea address_line = mmgr_line_over(address, EMBED_SIZEOF(address));
        mmgr_line_put(&address_line, operator_at_link.link.chain.text);
        mmgr_line_put(&address_line, ":");
        // a carrier's lines are far below 2^28
        mmgr_line_hex(&address_line, 16u * (unsigned int)operator_at_link.link_at, 4u);
        (void)mmgr_line_finish(&address_line);
        const CarrierPiece found_text = found_group(&operator_at_link.link, 0u, chain->text);
        mmgr_line_put(&table->text.line, name);
        mmgr_line_put(&table->text.line, " at ");
        mmgr_line_put(&table->text.line, address);
        mmgr_line_put(&table->text.line, ", ");
        mmgr_line_put(&table->text.line, operator_at_link.word->name);
        mmgr_line_put(&table->text.line, " in place of ");
        (void)mmgr_line_put_n(&table->text.line, found_text.text, found_text.length);
        const int ends = (found_text.length != 0u) && (found_text.text[found_text.length - 1u] == '\n');
        mmgr_line_put(&table->text.line, ends ? "" : "\n");
        if (!forms_linked)
        {
            // the forms' link keeps its own copy of the clock's cut, and the plan reads this one
            *forms_link = operator_at_link;
            identity_text_begun(&forms_link->clock_cut);
            *forms_clock_at = held->clock_count;
            forms_linked = 1;
        }
        operator_planned(sass, machine_path, &operator_at_link, chain, rows, own, own_count, held);
        platform_text_ended(&operator_at_link.clock_cut);
    }
    return forms_linked;
}
// The arrangements of a part's .kdm costed on the part (P6, the rank). An operator's arrangements go at one link of a
// carrier of ours that stores the word they produce (word_web.h). The first link in the pair's order whose result a
// later link reads, that carries the cases, and whose operands and result are registers. The link's
// operands are the arrangement's and its result the arrangement's root's. The ruleset writes an arrangement node by
// node where each of its nodes is the precept of a word it writes. The cost leaves one with a node no such word
// writes.
//
// Each queries two questions over every case the host computes the carrier on. The first is the carrier with the
// arrangement in the link's place, checked against the host's answers. The second is the part's clock read before and
// after the arrangement written COST_REPEATS times, each time over the last time's result. The difference goes in
// place of the carrier's answer.
//
// Each link queries its clock read twice with nothing between, the clock's own. No question waits on another's
// answer, and the cost writes every one before it puts any. All go in one round, in an order drawn from the run's
// IDENTITY_SEED. The round after puts again only those the part refused, and declares every register its file uses
// (cuts_queried). The clock's reading is the words the part stores and no launch's time. Each is a query the query
// record answers once queried, and the cost never puts again a question the record contains.
//
// An arrangement the part answers apart or refuses records no cost. Its cost is the least difference any case read,
// less the least its link's clock read alone, over COST_REPEATS, in the part's clock count. It goes in its row of the
// .kdm with 1 run, the one reading. The run's blob cost.txt contains every arrangement with its link and what came of
// it.
//
// The pass costs the machine file's forms the same way where `forms` names the blob the vendor's writer placed them
// in (orior_khw_machine_write, krs). Each is a line `<relation> <signed> <low> <high> <text>`, the text with each
// operand of the relation's tuple as its place. A form with the three places of a two-word relation goes at the first
// link any operator's arrangements go at. It goes COST_REPEATS times over its own result between the clock reads, and
// queries its clock alone. No host computes it, since the protocol classified it.
//
// Its cost is the least difference any case read less the link's clock read alone. Its spread is the max difference
// less the least, both in the part's clock count over COST_REPEATS. Each goes as the part's .ksc stores a cost, `run
// answers <least> cost <low> <high> <spread>`. The pass lets go every cost row the file contained before, since one
// reading is for every form
int identity_cost(const char *engine, const char *answers, const char *ksc, const char *folder, const char *kdm,
                  const char *machine_path, const char *forms, const char *const *carrier)
{
    const Ruleset *const sass = identity_ruleset();
    if (sass == EMBED_NULL)
    {
        cost_said("the ruleset ", IDENTITY_RULESET " names is not read");
        return 1;
    }
    HostAnswers host;
    Carriers carriers;
    CostRows rows;
    CostHeld held;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &carriers, .bytes = EMBED_SIZEOF(carriers), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rows, .bytes = EMBED_SIZEOF(rows), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &held, .bytes = EMBED_SIZEOF(held), .val = 0);
    if (!host_answers_read(answers, 1, &host) || !carriers_read(engine, &host, &carriers) ||
        !kdm_rows_read(kdm, &rows) || !cost_held_taken(forms, &rows, &held))
    {
        cost_said(kdm, ": the pool cannot meet the cost's cells");
        cost_held_ended(&held);
        cost_rows_ended(&rows);
        carriers_ended(&carriers);
        host_answers_ended(&host);
        return 1;
    }
    const unsigned long seed = identity_seed();
    if (!run_channel_open(carrier, 60000000ULL))
    {
        cost_held_ended(&held);
        cost_rows_ended(&rows);
        carriers_ended(&carriers);
        host_answers_ended(&host);
        return 1;
    }
    record_open(ksc, "cost");
    {
        char seed_text[24];
        VerbaLinea seed_line = mmgr_line_over(seed_text, EMBED_SIZEOF(seed_text));
        mmgr_line_decimal(&seed_line, seed, 1u);
        (void)mmgr_line_finish(&seed_line);
        kqr_mark(&s_query_record, KQR_SEED_RECORD, seed_text);
    }
    RunWritten table;
    run_written_begun(&table, identity_path_joined(folder, "/cost.txt").text, 0);
    // an arrangement's chain contains no probe place, and the cross reads it whole (measuring_stick_query.c)
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    RunQuestion *const question = &s_question;
    question->place = RUN_PLACE_NONE;
    stall_cases(question, s_cost_places);
    unsigned long long queries = 0ULL;
    // the link the machine file's forms go at: the first any operator's arrangements go at, and its clock alone
    OperatorLink forms_link;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &forms_link, .bytes = EMBED_SIZEOF(forms_link), .val = 0);
    unsigned long long forms_clock_at = 0ULL;
    const int forms_linked =
        operators_planned(sass, machine_path, &carriers, seed, &rows, &table, &held, &forms_link, &forms_clock_at);
    forms_planned(sass, machine_path, &carriers, &forms_link, forms_linked, &held);
    if (forms_linked)
    {
        platform_text_ended(&forms_link.clock_cut);
    }
    // every question in one round, in an order drawn from the seed
    {
        // the seed cut to the word the sequence takes
        const unsigned int words[1] = {(unsigned int)seed};
        TableDraw drawn;
        table_draw_sequenced(&drawn, words, 1u);
        table_shuffled(held.planned, held.planned_count, &drawn);
    }
    IdentityCode *const round = (IdentityCode *)platform_cell_taken(
        ((held.planned_count != 0ULL) ? held.planned_count : 1ULL) * EMBED_SIZEOF(IdentityCode),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int mark = 0u;
    for (unsigned long long at = 0ULL; (round != EMBED_NULL) && (at < held.planned_count); at += 1ULL)
    {
        round[at] = held.planned[at].code;
        mark = (held.planned[at].mark > mark) ? held.planned[at].mark : mark;
    }
    // the plan passed as the teacher passes one, for the panel: the questions of the one round
    char plan[64];
    VerbaLinea plan_line = mmgr_line_over(plan, EMBED_SIZEOF(plan));
    mmgr_line_put(&plan_line, "cost ");
    mmgr_line_decimal(&plan_line, held.planned_count, 1u);
    mmgr_line_put(&plan_line, "\n");
    const embed_word plan_length = mmgr_line_finish(&plan_line);
    if ((plan_length > 0u) && (qry_member_run() != EMBED_NULL))
    {
        qry_member_append("plan.txt", plan, (unsigned long long)plan_length, QRY_ORDINARY);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  plan: cost ");
        mmgr_line_decimal(output_line, held.planned_count, 1u);
        mmgr_line_ch(output_line, '\n');
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, held.planned_count, 1u);
        mmgr_line_put(output_line, " questions written, put in one round");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    PlatformArray questions;
    platform_array_begun(&questions, EMBED_SIZEOF(RunQuestion), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    if (round != EMBED_NULL)
    {
        cuts_queried(round, held.planned_count, EMBED_NULL, EMBED_NULL, question, &queries, mark, &questions);
    }
    platform_cell_released(round, platform_place_g_program_owner);
    round_read(&held, &questions, question, &host, &rows, held.form, held.clock_least);
    platform_array_ended(&questions);
    run_channel_close();
    IdentityName *const reasons = (IdentityName *)platform_cell_taken(
        (rows.row_count + 1ULL) * EMBED_SIZEOF(IdentityName), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long left = 0ULL;
    const unsigned int costed = (reasons != EMBED_NULL) ? rows_costed(&rows, &held, &table, reasons, &left) : 0u;
    const unsigned long long clock_alone = forms_linked ? held.clock_least[forms_clock_at] : 0xFFFFFFFFFFFFFFFFULL;
    const unsigned int forms_costed = forms_costed_written(&held, clock_alone, ksc, &table);
    const unsigned long long form_count = held.form_count;
    cost_held_ended(&held);
    carriers_ended(&carriers);
    host_answers_ended(&host);
    const int closed = run_closed(&table);
    run_written_ended(&table);
    if (!closed)
    {
        cost_said(folder, "/cost.txt could not be written");
        platform_cell_released(reasons, platform_place_g_program_owner);
        cost_rows_ended(&rows);
        return 1;
    }
    const int kdm_ok = kdm_costs_written(&rows, kdm);
    const unsigned long long row_count = rows.row_count;
    cost_rows_ended(&rows);
    if (!kdm_ok)
    {
        cost_said(kdm, " could not be written");
        platform_cell_released(reasons, platform_place_g_program_owner);
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity cost: ");
        mmgr_line_decimal(output_line, row_count, 1u);
        mmgr_line_put(output_line, " arrangements, ");
        mmgr_line_decimal(output_line, costed, 1u);
        mmgr_line_put(output_line, " costed over ");
        mmgr_line_decimal(output_line, queries, 1u);
        mmgr_line_put(output_line, " queries and written to ");
        mmgr_line_put(output_line, kdm);
        mmgr_line_put(output_line, "; ");
        mmgr_line_decimal(output_line, form_count, 1u);
        mmgr_line_put(output_line, " forms, ");
        mmgr_line_decimal(output_line, forms_costed, 1u);
        mmgr_line_put(output_line, " costed in the part's clock and written to ");
        mmgr_line_put(output_line, ksc);
        platform_line_out_ended();
    }
    if (reasons != EMBED_NULL)
    {
        reasons_said(reasons, left);
    }
    platform_cell_released(reasons, platform_place_g_program_owner);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}

// the first word of the line `line`, into `word`: 1, or 0 where it holds none
static int line_first_word(CarrierPiece line, char *word, embed_word capacity)
{
    static TablePatternOnce s_first_word;
    TableMatch found;
    if (!table_search(table_once(&s_first_word, "^\\s*(\\S+)", 0), line.text, line.length, &found))
    {
        return 0;
    }
    embed_word length = 0u;
    const char *const bytes = table_group(&found, 1u, line.text, &length);
    VerbaLinea word_line = mmgr_line_over(word, capacity);
    (void)mmgr_line_put_n(&word_line, bytes, length);
    (void)mmgr_line_finish(&word_line);
    return 1;
}

// one pair the arrangements probe and how many probes it has
struct PairProbed
{
    StallPair pair;
    unsigned long long probes;
};

// the count of probes `probed`, a PlatformArray of PairProbed, holds of `pair`, and its record, EMBED_NULL where it
// holds none
static PairProbed *pair_probed(PlatformArray *probed, const StallPair *pair)
{
    for (unsigned long long at = 0ULL; at < probed->count; at += 1ULL)
    {
        PairProbed *const each = (PairProbed *)platform_array_at(probed, at);
        if (identity_same(each->pair.text, pair->text))
        {
            return each;
        }
    }
    return EMBED_NULL;
}

// 1 where the `count` keys at `excluded`, in the order of their bytes, hold `pair`
static int pair_excluded(const StallPair *excluded, unsigned long long count, const StallPair *pair)
{
    const unsigned long long at = identity_lower(
        excluded, count, [pair](const StallPair &one) { return identity_order_text(one.text, pair->text) < 0; });
    return (at < count) && identity_same(excluded[at].text, pair->text);
}

// Each pair of one arrangement's nodes, the writer the node before the reader, probed at every stall of the writer.
// Onto `queries` and `codes`, each count of `probed` at max `max`
static void arrangement_pairs_probed(const char *machine_path, const OperatorLink *at_link, const CostRow *row,
                                     const char *before, const char *ones_text, CarrierPiece located, const char *past,
                                     unsigned int ahead, StallField stall, unsigned long long longest,
                                     const StallPair *excluded, unsigned long long excluded_count,
                                     unsigned long long max, PlatformArray *probed, PlatformArray *queries,
                                     PlatformArray *codes)
{
    // the arrangement's lines, one a node, each a piece of its text
    PlatformArray node_lines;
    identity_pieces_begun(&node_lines);
    embed_word cut = 0u;
    CarrierPiece piece;
    while (carrier_piece_next(located, '\n', &cut, &piece))
    {
        if (trimmed(piece).length != 0u)
        {
            (void)platform_array_appended(&node_lines, &piece);
        }
    }
    if ((ahead == 0u) || (ones_text[0] == '\0') || (node_lines.count != row->tree.count))
    {
        platform_array_ended(&node_lines);
        return;
    }
    for (unsigned int node = 1u; node < row->tree.count; node += 1u)
    {
        // a node's place is below PRECEPT_NODES, which an unsigned char holds
        const unsigned char writer = (unsigned char)(node - 1u);
        const PreceptNode reading = row->tree.node[node];
        char writer_word[CARRIER_TEXT_MAX];
        char reader_word[CARRIER_TEXT_MAX];
        if (((reading.left != writer) && (reading.right != writer)) ||
            !line_first_word(identity_piece_at(&node_lines, node - 1u), writer_word, EMBED_SIZEOF(writer_word)) ||
            !line_first_word(identity_piece_at(&node_lines, node), reader_word, EMBED_SIZEOF(reader_word)))
        {
            continue;
        }
        const StallPair pair = stall_pair_key(writer_word, reader_word);
        PairProbed *const counted = pair_probed(probed, &pair);
        if (pair_excluded(excluded, excluded_count, &pair) || ((counted != EMBED_NULL) && (counted->probes >= max)))
        {
            continue;
        }
        PlatformText whole_text;
        identity_text_begun(&whole_text);
        mmgr_line_put(&whole_text.line, before);
        mmgr_line_put(&whole_text.line, ones_text);
        (void)mmgr_line_put_n(&whole_text.line, located.text, located.length);
        mmgr_line_put(&whole_text.line, past);
        IdentityCode written;
        identity_code_begun(&written, PLATFORM_TIER_TEMPORARY);
        vendor_assembled(machine_path, platform_text_bytes(&whole_text), &written);
        platform_text_ended(&whole_text);
        const unsigned long long count = written.count / 16ULL;
        if (count == 0ULL)
        {
            platform_array_ended(&written);
            continue;
        }
        for (unsigned long long index = 0ULL; index < count; index += 1ULL)
        {
            stall_bits_write(&written, index, stall, longest);
        }
        for (unsigned long long step = 0ULL; step <= longest; step += 1ULL)
        {
            IdentityCode turned;
            identity_code_begun(&turned, codes->tier);
            (void)identity_code_copied(&turned, &written);
            stall_bits_write(&turned, ahead + node - 1u, stall, step);
            (void)platform_array_appended(codes, &turned);
            StallQuery query;
            query.pair = pair;
            query.number = at_link->link.chain;
            query.step = step;
            (void)platform_array_appended(queries, &query);
        }
        platform_array_ended(&written);
        if (counted != EMBED_NULL)
        {
            counted->probes += 1ULL;
        }
        else
        {
            const PairProbed added = {pair, 1ULL};
            (void)platform_array_appended(probed, &added);
        }
    }
    platform_array_ended(&node_lines);
}

void arrangement_probes(const char *engine, const HostAnswers *host, const char *kdm, const Ruleset *sass,
                        const char *machine_path, StallField stall, unsigned long long longest,
                        const StallPair *excluded, unsigned long long excluded_count, unsigned long long max,
                        PlatformArray *queries, PlatformArray *codes)
{
    Carriers carriers;
    CostRows rows;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &carriers, .bytes = EMBED_SIZEOF(carriers), .val = 0);
    if (!carriers_read(engine, host, &carriers) || !kdm_rows_read(kdm, &rows))
    {
        carriers_ended(&carriers);
        return;
    }
    const unsigned long seed = identity_seed();
    PlatformArray probed;
    platform_array_begun(&probed, EMBED_SIZEOF(PairProbed), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; at < rows.row_count;)
    {
        const unsigned long long end = operator_end(&rows, at);
        const unsigned long long *const own = &rows.by_operator[at];
        const unsigned long long own_count = end - at;
        at = end;
        OperatorLink at_link;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &at_link, .bytes = EMBED_SIZEOF(at_link), .val = 0);
        const int linked =
            operator_link(sass, &carriers, seed, rows.row[own[0]].field[0].text, &rows, own, own_count, &at_link);
        platform_text_ended(&at_link.clock_cut);
        if (!linked)
        {
            continue;
        }
        const CarrierChain *const chain = carrier_chain_of(&carriers, at_link.link.chain.text);
        const RegexpSpan whole = at_link.link.group[0];
        PlatformText before;
        identity_text_begun(&before);
        (void)mmgr_line_put_n(&before.line, chain->text, (embed_word)whole.from);
        const char *const past = chain->text + whole.to;
        const IdentityName ones = ruleset_register_name(sass, "file", at_link.base);
        PlatformText ones_written;
        identity_text_begun(&ones_written);
        (void)node_written(sass, PRECEPT_NOT, PRECEPT_ZERO, PRECEPT_NONE, EMBED_NULL, 0u, "", ones.text,
                           at_link.base + 4u, &ones_written);
        const char *const ones_bytes = platform_text_bytes(&ones_written);
        const char *const ones_text = (ones_bytes != EMBED_NULL) ? ones_bytes : "";
        const char *const before_bytes = platform_text_bytes(&before);
        const char *const before_text = (before_bytes != EMBED_NULL) ? before_bytes : "";
        // the instructions before the arrangement's first node
        PlatformText ahead_text;
        identity_text_begun(&ahead_text);
        mmgr_line_put(&ahead_text.line, before_text);
        mmgr_line_put(&ahead_text.line, ones_text);
        IdentityCode ahead_code;
        identity_code_begun(&ahead_code, PLATFORM_TIER_TEMPORARY);
        vendor_assembled(machine_path, platform_text_bytes(&ahead_text), &ahead_code);
        platform_text_ended(&ahead_text);
        // a code's instructions are far below 2^32
        const unsigned int ahead = (unsigned int)(ahead_code.count / 16ULL);
        platform_array_ended(&ahead_code);
        const char *const operands[2] = {at_link.operands[0].text, at_link.operands[1].text};
        for (unsigned long long own_at = 0ULL; own_at < own_count; own_at += 1ULL)
        {
            const CostRow *const row = &rows.row[own[own_at]];
            PlatformText located;
            identity_text_begun(&located);
            if (row->verdict.text[0] == '\0')
            {
                (void)arrangement_written(sass, &row->tree, operands, 2u, ones.text, at_link.to.text, at_link.base + 4u,
                                          &located);
            }
            const unsigned long long located_size = platform_text_size(&located);
            const char *const located_bytes = platform_text_bytes(&located);
            const CarrierPiece located_piece = {(located_bytes != EMBED_NULL) ? located_bytes : "",
                                                (embed_word)located_size};
            arrangement_pairs_probed(machine_path, &at_link, row, before_text, ones_text, located_piece, past, ahead,
                                     stall, longest, excluded, excluded_count, max, &probed, queries, codes);
            platform_text_ended(&located);
        }
        platform_text_ended(&ones_written);
        platform_text_ended(&before);
    }
    platform_array_ended(&probed);
    cost_rows_ended(&rows);
    carriers_ended(&carriers);
}

// The pair: each pair of the bridge put to the part through the carriers, its verdict written beneath it

// Every choice a put makes at a link, written to the log as `choice <flags> <link>`. The flags of the trace's table set
// there, ORed into one word (query_trace.tsv). Why the put passed over a link, how the part answered it, or why the put
// ended at it. The flags an open pair's links carry are the questions a further pass takes up
void PairWork::chosen(const char *const *names, unsigned int count, const char *link) const
{
    if (s_query_log == EMBED_NULL)
    {
        return;
    }
    unsigned long long word = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        word |= query_trace_flag(&s_query_trace, names[at]);
    }
    VerbaLinea *const line = query_log_line(s_query_log);
    mmgr_line_put(line, "choice 0x");
    mmgr_line_hex(line, word, 1u);
    mmgr_line_put(line, " ");
    mmgr_line_put(line, link);
    mmgr_line_ch(line, '\n');
}

// one choice written, by its flag's name
void PairWork::chose(const char *name, const char *link) const
{
    const char *const names[1] = {name};
    chosen(names, 1u, link);
}

// The conference a refused put calls, convened on the pair's thread once the teacher called it (overseer.h). The
// learner passes its statement: what it put, the carrier, what the stand-in does and the stand-in as written. The
// coherence sets hand what the put queried the pair as: the sets the bridge reads it into and what its texts show of
// it. The counterexample passes the first case apart the pair contains, this run's or the bridge's. The OverseerRuling
// goes to the trace and its choice to the log, and its guidance comes back: OVERSEER_HANDS_OFF where no party called a
// conference of `statement`
unsigned int PairWork::conferred(const char *from, const char *to, const char *statement, const char *located,
                                 const char *carrier_name, unsigned int scratch, const RunQuestion *question,
                                 const char *closed_here, const char *link_address)
{
    QryShared *const run = qry_member_run();
    char identity[96];
    question_identity(question, identity, EMBED_SIZEOF(identity));
    char joined[OVERSEER_STANDING_MAX_LEN];
    overseer_located_joined(located, joined);
    PlatformText said;
    identity_text_begun(&said);
    mmgr_line_put(&said.line, statement);
    mmgr_line_put(&said.line, "; carrier ");
    mmgr_line_put(&said.line, carrier_name);
    mmgr_line_put(&said.line, form_addresses(located) ? "; stand-in addresses" : "");
    mmgr_line_put(&said.line, form_controls(located) ? "; stand-in controls" : "");
    mmgr_line_put(&said.line, (scratch != 0u) ? "; stand-in scratch" : "");
    mmgr_line_put(&said.line, "; located ");
    mmgr_line_put(&said.line, joined);
    overseer_account(run, identity, "learner", platform_text_bytes(&said));
    PlatformArray beneath;
    identity_pieces_begun(&beneath);
    pair_beneath(bridge, bridge_count, from, to, &beneath);
    PlatformText sets;
    identity_text_begun(&sets);
    PlatformText counterexample;
    identity_text_begun(&counterexample);
    mmgr_line_put(&counterexample.line, closed_here);
    for (unsigned long long at = 0ULL; at < beneath.count; at += 1ULL)
    {
        const CarrierPiece line = identity_piece_at(&beneath, at);
        const int closed = piece_starts(line, "closed ");
        const int open = piece_starts(line, "open ");
        if (closed && (platform_text_size(&counterexample) == 0ULL))
        {
            (void)mmgr_line_put_n(&counterexample.line, line.text, line.length);
        }
        else if (!open && !closed)
        {
            mmgr_line_put(&sets.line, (platform_text_size(&sets) == 0ULL) ? "" : " ");
            (void)mmgr_line_put_n(&sets.line, line.text, line.length);
        }
    }
    platform_array_ended(&beneath);
    const PairCategories categories = pair_categories(sass, from, to);
    platform_text_reset(&said);
    mmgr_line_put(&said.line, "the pair ");
    mmgr_line_put(&said.line, from);
    mmgr_line_put(&said.line, " ");
    mmgr_line_put(&said.line, to);
    mmgr_line_put(&said.line, "; learning ");
    if (platform_text_size(&sets) == 0ULL)
    {
        mmgr_line_put(&said.line, "no set an answer reads it into yet");
    }
    else
    {
        identity_text_put(&said, &sets);
    }
    if (categories.text[0] != '\0')
    {
        mmgr_line_put(&said.line, ", its texts reading it");
        mmgr_line_put(&said.line, categories.text);
    }
    overseer_account(run, identity, "coherence", platform_text_bytes(&said));
    platform_text_reset(&said);
    if (platform_text_size(&counterexample) == 0ULL)
    {
        mmgr_line_put(&said.line, "the pair contains no case apart yet");
    }
    else
    {
        mmgr_line_put(&said.line, "the pair contains its first case apart; counterexample ");
        identity_text_put(&said, &counterexample);
    }
    overseer_account(run, identity, "counterexample", platform_text_bytes(&said));
    platform_text_ended(&counterexample);
    platform_text_ended(&sets);
    platform_text_ended(&said);
    OverseerRuling ruling;
    if (!overseer_convened(run, identity, t_other_way, &ruling))
    {
        return OVERSEER_HANDS_OFF;
    }
    conferences += 1u;
    lessons_taught += ruling.taught ? 1u : 0u;
    chose("conference", link_address);
    if (s_trace_log != EMBED_NULL)
    {
        VerbaLinea *const line = query_log_line(s_trace_log);
        mmgr_line_put(line, "conference ");
        mmgr_line_put(line, identity);
        mmgr_line_put(line, ": ");
        mmgr_line_put(line, ruling.text);
        mmgr_line_ch(line, '\n');
        query_log_flushed(s_trace_log);
    }
    return ruling.guidance;
}

// the bytes of the hash of what a pair's put reads, its terminator among them: sixteen hexadecimal digits
#define PAIR_READS_BYTES 17u

// every pair of the bridge, in its order. The question and places its put queries with, the hash of what its put reads,
// and the verdict it came to
struct PairPut
{
    IdentityName first;
    IdentityName second;
    PairVerdict verdict;
    int put_whole;
    RunQuestion *question;
    unsigned int places[RUN_CASES_MAX];
    char reads[PAIR_READS_BYTES];
};

// what a pair's thread reads: the work, every pair, and the place of its own
struct PairThread
{
    PairWork *work;
    PairPut *pairs;
    unsigned int at;
};

// what the texts of a pair's two forms show of it before any query, written to the log
static void pair_facts(const PairWork *work, const char *first, const char *second)
{
    const PairCategories categories = pair_categories(work->sass, first, second);
    VerbaLinea *const line = query_log_line(s_query_log);
    mmgr_line_put(line, "facts ");
    mmgr_line_put(line, first);
    mmgr_line_put(line, " ");
    mmgr_line_put(line, second);
    mmgr_line_put(line, categories.text);
    mmgr_line_ch(line, '\n');
}

// One pair put in its thread, run only in its turn. Its facts, its put, and the stand-in the other way round where the
// form's own way answered nothing. Its trace and its log are logs of its own, stored in memory. They pass whole to the
// query's writer once its put ends, after what the thread that carries the queries wrote before it
static void pair_thread_run(void *context)
{
    PairThread *const thread = (PairThread *)context;
    PairWork *const work = thread->work;
    // a pair's place is far below 2^31
    const int at = (int)thread->at;
    identity_turn_awaited(at);
    t_pair = at;
    QueryLog pair_trace = {s_trace_whole.name};
    QueryLog pair_log = {s_log_whole.name};
    if (s_query_run != EMBED_NULL)
    {
        s_trace_log = &pair_trace;
        s_query_log = &pair_log;
    }
    PairPut *const pair = &thread->pairs[at];
    t_question = pair->question;
    t_places = pair->places;
    stall_cases(t_question, t_places);
    if (s_query_log != EMBED_NULL)
    {
        pair_facts(work, pair->first.text, pair->second.text);
    }
    // the form's own way first, then the other way round where it answered nothing or a conference turned it. Last,
    // the lower witness where neither answered
    t_turned = 0;
    t_other_way = 0;
    PairVerdict verdict = pair->verdict;
    const int one_way = work->put(pair->first.text, pair->second.text, &verdict);
    int either_way = one_way;
    if (!one_way || t_turned)
    {
        t_other_way = 1;
        PairVerdict other_verdict;
        other_verdict.text[0] = '\0';
        const int other_way = work->put(pair->second.text, pair->first.text, &other_verdict);
        verdict = one_way ? pair_verdicts_joined(verdict.text, other_verdict.text) : other_verdict;
        either_way = one_way || other_way;
    }
    if (!either_way)
    {
        (void)work->witness_lower(pair->first.text, pair->second.text, &verdict);
    }
    // a pair that no put and no witness wrote a verdict of, its forms unread in the ruleset, is open with 0
    if (verdict.text[0] == '\0')
    {
        (void)IDENTITY_SET_TEXT(verdict, "open 0");
    }
    pair->verdict = verdict;
    if (s_query_log != EMBED_NULL)
    {
        s_trace_log = EMBED_NULL;
        s_query_log = EMBED_NULL;
        // the thread that carries the queries waits out this pair's turn: what it wrote before the pair goes first
        query_log_passed(&s_trace_whole);
        query_log_passed(&s_log_whole);
        query_log_passed(&pair_trace);
        query_log_passed(&pair_log);
    }
    if (pair_trace.begun)
    {
        platform_text_ended(&pair_trace.bytes);
    }
    if (pair_log.begun)
    {
        platform_text_ended(&pair_log.bytes);
    }
    pair->put_whole = 1;
    identity_turn_given(-1);
}

// the number `value` in decimal as a terminated text in `text`
static void decimal_text(unsigned long long value, char *text, embed_word capacity)
{
    VerbaLinea line = mmgr_line_over(text, capacity);
    mmgr_line_decimal(&line, value, 1u);
    (void)mmgr_line_finish(&line);
}

// 1 where the terminated `text` begins with the terminated `head`
static int text_starts(const char *text, const char *head)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = head,
                      .ci = EMBED_FALSE);
}

// The bridge's lines and its keys, the schema's forms in its order, into `work`, each a piece of the bridge's text,
// which the work keeps read. 1, or 0 where the pool cannot meet a cell
static int bridge_read(const char *klq, PairWork *work)
{
    embed_word size = 0u;
    work->bridge_text = run_file_read(klq, &size);
    const CarrierPiece text = {(work->bridge_text != EMBED_NULL) ? work->bridge_text : "", size};
    unsigned long long lines = 1ULL;
    for (embed_word at = 0u; at < size; at += 1u)
    {
        lines += (text.text[at] == '\n') ? 1ULL : 0ULL;
    }
    work->bridge = (CarrierPiece *)platform_cell_taken(lines * EMBED_SIZEOF(CarrierPiece),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    work->keys = (CarrierPiece *)platform_cell_taken(lines * EMBED_SIZEOF(CarrierPiece), platform_place_g_program_owner,
                                                     PLATFORM_TIER_PERSISTENT);
    if ((work->bridge == EMBED_NULL) || (work->keys == EMBED_NULL))
    {
        return 0;
    }
    embed_word cut = 0u;
    CarrierPiece line;
    while (carrier_piece_next(text, '\n', &cut, &line))
    {
        if ((line.length != 0u) && (line.text[line.length - 1u] == '\r'))
        {
            line.length -= 1u;
        }
        work->bridge[work->bridge_count] = line;
        work->bridge_count += 1ULL;
        if (piece_starts(line, "key "))
        {
            work->keys[work->key_count] = carrier_after(line, 4u);
            work->key_count += 1ULL;
        }
    }
    return 1;
}

// the work's cells given back
static void pair_work_ended(PairWork *work)
{
    platform_cell_released(work->keys, platform_place_g_program_owner);
    platform_cell_released(work->bridge, platform_place_g_program_owner);
    platform_cell_released(work->bridge_text, platform_place_g_program_owner);
    carriers_ended(&work->carriers);
    host_answers_ended(&work->host);
}

// what every put reads of the engine: each chain's text and the host's answers to its cases, by its question
static unsigned long long engine_read_hashed(const PairWork *work)
{
    unsigned long long engine_read = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < work->carriers.count; at += 1ULL)
    {
        const CarrierChain *const chain = &work->carriers.chain[at];
        const char *const key = chain->number.text;
        engine_read = record_hash(
            key, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
            engine_read);
        const char *const text = chain->text;
        engine_read = record_hash(
            text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
            engine_read);
        const HostCases *const cases = host_cases_of(&work->host, key);
        for (unsigned int answer = 0u; (cases != EMBED_NULL) && (answer < cases->count); answer += 1u)
        {
            const char *const answer_text = cases->answer[answer];
            engine_read = record_hash(
                answer_text,
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = answer_text, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
                engine_read);
        }
    }
    return engine_read;
}

// a path the record holds, by its two forms apart by a space
struct RecordedPath
{
    char key[EMBED_SIZEOF(((KqrPath *)0)->first) + EMBED_SIZEOF(((KqrPath *)0)->second) + 2u];
    KqrPath path;
};

// The paths the query record holds, into a cell of the temporary tier the caller gives back, ordered by key. A key
// given twice keeps its last path. EMBED_NULL where the pool cannot meet the cell
static RecordedPath *recorded_paths_read(unsigned long long *count)
{
    *count = 0ULL;
    static KqrPath s_recorded;
    unsigned long long paths = 0ULL;
    while (kqr_path_read(&s_query_record, (unsigned int)paths, &s_recorded))
    {
        paths += 1ULL;
    }
    RecordedPath *const recorded =
        (RecordedPath *)platform_cell_cleared((paths != 0ULL) ? paths : 1ULL, EMBED_SIZEOF(RecordedPath),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (recorded == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    for (unsigned long long at = 0ULL; at < paths; at += 1ULL)
    {
        // the record's paths are far below 2^32
        (void)kqr_path_read(&s_query_record, (unsigned int)at, &recorded[at].path);
        VerbaLinea key_line = mmgr_line_over(recorded[at].key, EMBED_SIZEOF(recorded[at].key));
        mmgr_line_put(&key_line, recorded[at].path.first);
        mmgr_line_ch(&key_line, ' ');
        mmgr_line_put(&key_line, recorded[at].path.second);
        (void)mmgr_line_finish(&key_line);
    }
    (void)identity_sorted(recorded, paths, [](const RecordedPath &one, const RecordedPath &other) {
        return identity_order_text(one.key, other.key) < 0;
    });
    for (unsigned long long at = 0ULL; at < paths; at += 1ULL)
    {
        if ((*count != 0ULL) && identity_same(recorded[*count - 1ULL].key, recorded[at].key))
        {
            recorded[*count - 1ULL] = recorded[at];
            continue;
        }
        recorded[*count] = recorded[at];
        *count += 1ULL;
    }
    return recorded;
}

// the path of the key `key` among the `count` sorted paths, or EMBED_NULL where none holds it
static const KqrPath *recorded_path_of(const RecordedPath *recorded, unsigned long long count, const char *key)
{
    const unsigned long long at = identity_lower(
        recorded, count, [key](const RecordedPath &one) { return identity_order_text(one.key, key) < 0; });
    return ((at < count) && identity_same(recorded[at].key, key)) ? &recorded[at].path : EMBED_NULL;
}

// The pairs of the bridge, `pair <form> <form>`, into `pairs`, each with its question and the hash of what its put
// reads. Then the record's verdict where the record settled it. The answer is the count the record settled
static unsigned long long pairs_read(PairWork *work, unsigned long long engine_read, PairPut *pairs,
                                     RunQuestion *questions)
{
    unsigned long long recorded_count = 0ULL;
    RecordedPath *const recorded = recorded_paths_read(&recorded_count);
    unsigned long long settled = 0ULL;
    unsigned long long filled = 0ULL;
    FormNames names;
    for (unsigned long long at = 0ULL; at < work->bridge_count; at += 1ULL)
    {
        const CarrierPiece words = work->bridge[at];
        if (!piece_starts(words, "pair "))
        {
            continue;
        }
        embed_word word_at = 0u;
        CarrierPiece type = {words.text, 0u};
        CarrierPiece first = {words.text, 0u};
        CarrierPiece second = {words.text, 0u};
        (void)(identity_word_next(words, &word_at, &type) && identity_word_next(words, &word_at, &first) &&
               identity_word_next(words, &word_at, &second));
        PairPut *const pair = &pairs[filled];
        filled += 1ULL;
        (void)IDENTITY_SET(pair->first, first.text, first.length);
        (void)IDENTITY_SET(pair->second, second.text, second.length);
        (void)IDENTITY_SET_TEXT(pair->verdict, "open 0");
        pair->question = &questions[filled - 1ULL];
        PlatformText first_text;
        PlatformText second_text;
        identity_text_begun(&first_text);
        identity_text_begun(&second_text);
        (void)marked(work->sass, pair->first.text, &names, &first_text);
        (void)marked(work->sass, pair->second.text, &names, &second_text);
        const char *const first_bytes = platform_text_bytes(&first_text);
        const char *const first_marked = (first_bytes != EMBED_NULL) ? first_bytes : "";
        unsigned long long reads = record_hash(
            first_marked,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = first_marked, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
            engine_read);
        const char *const second_bytes = platform_text_bytes(&second_text);
        const char *const second_marked = (second_bytes != EMBED_NULL) ? second_bytes : "";
        reads = record_hash(
            second_marked,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = second_marked, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
            reads);
        platform_text_ended(&second_text);
        platform_text_ended(&first_text);
        VerbaLinea hashed_line = mmgr_line_over(pair->reads, EMBED_SIZEOF(pair->reads));
        mmgr_line_hex(&hashed_line, reads, 16u);
        (void)mmgr_line_finish(&hashed_line);
        char key[CARRIER_TEXT_MAX * 2u];
        VerbaLinea key_line = mmgr_line_over(key, EMBED_SIZEOF(key));
        mmgr_line_put(&key_line, pair->first.text);
        mmgr_line_ch(&key_line, ' ');
        mmgr_line_put(&key_line, pair->second.text);
        (void)mmgr_line_finish(&key_line);
        const KqrPath *const path =
            (recorded != EMBED_NULL) ? recorded_path_of(recorded, recorded_count, key) : EMBED_NULL;
        if ((path != EMBED_NULL) && path->read &&
            (EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = pair->reads, .end = EMBED_NULL, .base = 16) ==
             path->reads) &&
            text_starts(path->verdict, "closed "))
        {
            (void)IDENTITY_SET_TEXT(pair->verdict, path->verdict);
            pair->put_whole = 1;
            settled += 1ULL;
        }
    }
    platform_cell_released(recorded, platform_place_g_program_owner);
    return settled;
}

// The rounds. Each pair not yet put runs in its turn until it queries or its put ends. The round answers the queries it
// took together. The rounds loop while any pair's put goes on, and end once every pair's put ends
static void pairs_rounds(PairPut *pairs, unsigned long long pair_count, unsigned long long left)
{
    unsigned int round = 0u;
    PlatformArray carried;
    platform_array_begun(&carried, EMBED_SIZEOF(CarriedQuery), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    while (left != 0ULL)
    {
        const unsigned long long round_began = platform_clock_ns();
        const unsigned long long passed_before = s_round_passed;
        const unsigned long long recalled_before = s_round_recalled;
        const unsigned long long processes_before = s_round_processes;
        round += 1u;
        {
            char round_text[24];
            decimal_text(round, round_text, EMBED_SIZEOF(round_text));
            kqr_mark(&s_query_record, KQR_ROUND_RECORD, round_text);
        }
        (void)platform_array_counted(&carried, 0ULL);
        unsigned int in_flight = 0u;
        for (unsigned long long at = 0ULL; at < pair_count; at += 1ULL)
        {
            if (pairs[at].put_whole)
            {
                continue;
            }
            // a pair's place is far below 2^31
            identity_turn_given((int)at);
            identity_turn_awaited(-1);
            CarriedQueries *const queued = (CarriedQueries *)platform_array_at(&s_round_queries, at);
            in_flight += (queued->count == 0ULL) ? 0u : 1u;
            for (unsigned long long query = 0ULL; query < queued->count; query += 1ULL)
            {
                CarriedQuery passed;
                if (platform_array_read(queued, query, &passed))
                {
                    (void)platform_array_appended(&carried, &passed);
                }
            }
            (void)platform_array_counted(queued, 0ULL);
        }
        queries_answered(&carried);
        left = 0ULL;
        for (unsigned long long at = 0ULL; at < pair_count; at += 1ULL)
        {
            left += pairs[at].put_whole ? 0ULL : 1ULL;
        }
        const unsigned long long elapsed = platform_clock_ns() - round_began;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity round ");
        mmgr_line_decimal(output_line, round, 1u);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, in_flight, 1u);
        mmgr_line_put(output_line, " pairs queried, ");
        mmgr_line_decimal(output_line, s_round_passed - passed_before, 1u);
        mmgr_line_put(output_line, " queries passed, ");
        mmgr_line_decimal(output_line, s_round_recalled - recalled_before, 1u);
        mmgr_line_put(output_line, " answered from what was recorded, ");
        mmgr_line_decimal(output_line, s_round_processes - processes_before, 1u);
        mmgr_line_put(output_line, " processes, ");
        mmgr_line_decimal(output_line, pair_count - left, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, pair_count, 1u);
        mmgr_line_put(output_line, " pairs put, ");
        mmgr_line_fixed(output_line, (double)elapsed / 1e9, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " seconds");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        platform_line_flushed();
    }
    platform_array_ended(&carried);
}

// The bridge written with each pair's verdict beneath it, in place of the verdict it recorded, and each verdict counted
// into `open`, `closed` and `unqueried`. 1, or 0 where the write failed
static int bridge_written(const PairWork *work, const char *klq, const PairPut *pairs, unsigned int *open,
                          unsigned int *closed, unsigned int *unqueried)
{
    RunWritten file;
    run_written_begun(&file, klq, 1);
    VerbaLinea *const out = &file.text.line;
    int beneath = 0;
    unsigned long long paired = 0ULL;
    for (unsigned long long at = 0ULL; at < work->bridge_count; at += 1ULL)
    {
        const CarrierPiece entry = work->bridge[at];
        const int verdict_line = piece_starts(entry, "open ") || piece_starts(entry, "closed ");
        const int is_pair = piece_starts(entry, "pair ");
        beneath = is_pair || (beneath && verdict_line);
        if (verdict_line && beneath)
        {
            continue;
        }
        (void)mmgr_line_put_n(out, entry.text, entry.length);
        mmgr_line_ch(out, '\n');
        if (!is_pair)
        {
            continue;
        }
        const PairPut *const pair = &pairs[paired];
        paired += 1ULL;
        const int unqueried_here = identity_same(pair->verdict.text, "open 0");
        *open += (text_starts(pair->verdict.text, "open ") && !unqueried_here) ? 1u : 0u;
        *closed += text_starts(pair->verdict.text, "closed ") ? 1u : 0u;
        *unqueried += unqueried_here ? 1u : 0u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, pair->first.text);
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, pair->second.text);
            mmgr_line_put(output_line, ": ");
            mmgr_line_put(output_line, pair->verdict.text);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        mmgr_line_put(out, pair->verdict.text);
        mmgr_line_ch(out, '\n');
    }
    const int written = run_closed(&file);
    run_written_ended(&file);
    return written;
}

// a line on the output stream: the mode's name, then `first`, then `second`
static void pair_said(const char *first, const char *second)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity pair: ");
    mmgr_line_put(output_line, first);
    mmgr_line_put(output_line, second);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The bridge's pairs put to the part, `pair <form> <form>` in Lstar.klq: two forms whose sameness the text leaves open.
// A pair goes in a carrier, a chain of ours the host computes that contains one form's text as the ruleset writes it.
// The put reads the form's arguments off the chain's lines, and writes the other form in its place with the arguments
// of its parameters' names. The put assembles the chain as the engine assembles it, and puts it to the part over every
// case the host computes the carrier on.
//
// The pair is open with its count of cases where the part answers the changed chain as the host answers the carrier
// on every one. It closes at the carrier's address, the question and the position of the link, and the first case it
// answers apart. The put tries each form in the other's place, the first in the second's first. A pair is open with 0
// where neither form can go in for it in any carrier. The second names a parameter the first does not, neither's text
// is in a chain, or the ruleset writes neither form. A pair the part refuses in every carrier is open with 0 as well.
//
// Each verdict goes beneath its pair in the bridge in place of the one it recorded. Where the run keeps the log, the
// values the form reads there on every case follow each put, the carrier cut at the form. `orior_klq_decoder` reads
// its product off them
int identity_pair(const char *engine, const char *answers, const char *ksc, const char *klq, const char *machine_path,
                  const char *const *carrier)
{
    static PairWork s_work;
    PairWork *const work = &s_work;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work, .bytes = EMBED_SIZEOF(*work), .val = 0);
    work->seed = 1UL;
    work->sass = identity_ruleset();
    work->machine = machine_path;
    if (work->sass == EMBED_NULL)
    {
        pair_said("the ruleset ", IDENTITY_RULESET " names is not read");
        return 1;
    }
    if (!host_answers_read(answers, 1, &work->host) || !carriers_read(engine, &work->host, &work->carriers) ||
        !bridge_read(klq, work))
    {
        pair_said(klq, ": the pool cannot meet the pairs' cells");
        pair_work_ended(work);
        return 1;
    }
    // the seed the order of the links of one magnitude draws from, with each put's two forms, the run's IDENTITY_SEED
    // where the run gives it
    work->seed = identity_seed();
    if (!run_channel_open(carrier, 60000000ULL))
    {
        pair_work_ended(work);
        return 1;
    }
    record_open(ksc, "pair");
    char trace_path[PLATFORM_PATH_BYTES];
    char trace_why[QUERY_TRACE_GLOSS_BYTES];
    VerbaLinea trace_error = mmgr_line_over(trace_why, EMBED_SIZEOF(trace_why));
    const int trace_read = query_trace_path(trace_path, EMBED_SIZEOF(trace_path)) &&
                           query_trace_read(trace_path, &s_query_trace, &trace_error);
    (void)mmgr_line_finish(&trace_error);
    if (!trace_read)
    {
        pair_said(trace_why, "");
        run_channel_close();
        pair_work_ended(work);
        return 1;
    }
    {
        char seed_text[24];
        decimal_text(work->seed, seed_text, EMBED_SIZEOF(seed_text));
        kqr_mark(&s_query_record, KQR_SEED_RECORD, seed_text);
    }
    // the lessons a run before this one taught, carried into this run (overseer.h)
    overseer_lessons_cleared();
    const unsigned int lessons_carried = overseer_lessons_read(qry_member_run());
    // the queries the query record contained before this cycle, read with R
    const unsigned int recorded_before = s_query_record.query_count;
    static RunQuestion s_stalled;
    static RunRows s_stalled_rows;
    s_stalled.word = s_stalled_rows.word;
    s_stalled.answered = s_stalled_rows.answered;
    static unsigned int s_stalled_places[RUN_CASES_MAX];
    stall_cases(&s_stalled, s_stalled_places);
    // the values of the cases: the three operands of every case, as the log's cases write them
    static unsigned long long s_operands[RUN_CASES_MAX * 3u];
    unsigned long long operand_count = 0ULL;
    for (unsigned int place = 0u; place < s_stalled.cases; place += 1u)
    {
        for (unsigned int operand = 0u; operand < 3u; operand += 1u)
        {
            s_operands[operand_count] = ((unsigned long long)s_stalled.word[place][2u * operand + 1u] << 32u) |
                                        s_stalled.word[place][2u * operand];
            operand_count += 1ULL;
        }
    }
    concept_values(s_operands, operand_count, &work->cased);
    unsigned int open = 0u;
    unsigned int closed = 0u;
    unsigned int unqueried = 0u;
    query_logs_opened();
    // The scheduler: the record's gray entries are the queue. A pair closed on the record's path, whose reads are as
    // they were, settles. Its verdict is the record's, and no put runs on it, since a put runs again only where what it
    // reads changed. Every other pair, open, with no path, or reading what changed, is gray, and the rounds put the
    // gray pairs alone
    unsigned long long pair_count = 0ULL;
    for (unsigned long long at = 0ULL; at < work->bridge_count; at += 1ULL)
    {
        pair_count += piece_starts(work->bridge[at], "pair ") ? 1ULL : 0ULL;
    }
    // the pairs and their questions, each in one cell for the run, so that no pointer to one moves. The cell of the
    // questions holds the records and then the rows of each, at the max count of cases. Both stall_cases and
    // whole_cases fill the rows before they know the count. The thread of each pair reads both to the end of the run.
    // The rows can pass the room of a region: the persistent tier
    const unsigned long long pair_cells = (pair_count != 0ULL) ? pair_count : 1ULL;
    PairPut *const pairs = (PairPut *)platform_cell_cleared(pair_cells, EMBED_SIZEOF(PairPut),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    static_assert((EMBED_SIZEOF(RunQuestion) % EMBED_SIZEOF(unsigned long long)) == 0u,
                  "RunQuestion: the rows after the records must start on an 8-byte boundary");
    RunQuestion *const questions =
        (RunQuestion *)platform_cell_cleared(pair_cells, EMBED_SIZEOF(RunQuestion) + EMBED_SIZEOF(RunRows),
                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((pairs == EMBED_NULL) || (questions == EMBED_NULL))
    {
        platform_cell_released(pairs, platform_place_g_program_owner);
        platform_cell_released(questions, platform_place_g_program_owner);
        run_channel_close();
        pair_work_ended(work);
        return 1;
    }
    RunRows *const question_rows = (RunRows *)&questions[pair_cells];
    for (unsigned long long at = 0ULL; at < pair_cells; at += 1ULL)
    {
        questions[at].word = question_rows[at].word;
        questions[at].answered = question_rows[at].answered;
    }
    const unsigned long long settled = pairs_read(work, engine_read_hashed(work), pairs, questions);
    // Each pair put in a thread of its own, run only in its turn. Every worker and every list of the round is in place
    // before the first thread starts, and none moves while a thread runs. This call gives them back after the last
    // thread ends: the temporary tier. The list of a pair grows across the rounds, in its thread: the movable tier
    platform_array_begun(&s_round_queries, EMBED_SIZEOF(CarriedQueries), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    (void)platform_array_counted(&s_round_queries, pair_count);
    for (unsigned long long at = 0ULL; at < s_round_queries.count; at += 1ULL)
    {
        platform_array_begun((CarriedQueries *)platform_array_at(&s_round_queries, at), EMBED_SIZEOF(CarriedQuery),
                             platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    }
    PlatformWorker *const workers =
        (PlatformWorker *)platform_cell_cleared((pair_count != 0ULL) ? pair_count : 1ULL, EMBED_SIZEOF(PlatformWorker),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    PairThread *const threads =
        (PairThread *)platform_cell_cleared((pair_count != 0ULL) ? pair_count : 1ULL, EMBED_SIZEOF(PairThread),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (workers != EMBED_NULL) && (threads != EMBED_NULL) && (at < pair_count);
         at += 1ULL)
    {
        if (pairs[at].put_whole)
        {
            continue;
        }
        threads[at].work = work;
        threads[at].pairs = pairs;
        // a pair's place is far below 2^32
        threads[at].at = (unsigned int)at;
        if (!platform_worker_started(&workers[at], pair_thread_run, &threads[at]))
        {
            // a pair whose thread the system refused stays open with nothing queried
            pairs[at].put_whole = 1;
        }
    }
    unsigned long long left = 0ULL;
    for (unsigned long long at = 0ULL; at < pair_count; at += 1ULL)
    {
        left += pairs[at].put_whole ? 0ULL : 1ULL;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity pair: ");
        mmgr_line_decimal(output_line, settled, 1u);
        mmgr_line_put(output_line, " pairs settled on the record, ");
        mmgr_line_decimal(output_line, left, 1u);
        mmgr_line_put(output_line, " gray in the queue");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    pairs_rounds(pairs, pair_count, left);
    for (unsigned long long at = 0ULL; (workers != EMBED_NULL) && (at < pair_count); at += 1ULL)
    {
        platform_worker_joined(&workers[at]);
    }
    platform_cell_released(threads, platform_place_g_program_owner);
    platform_cell_released(workers, platform_place_g_program_owner);
    for (unsigned long long at = 0ULL; at < s_round_queries.count; at += 1ULL)
    {
        platform_array_ended((CarriedQueries *)platform_array_at(&s_round_queries, at));
    }
    platform_array_ended(&s_round_queries);
    run_channel_close();
    const int written = bridge_written(work, klq, pairs, &open, &closed, &unqueried);
    if (!written)
    {
        pair_said(klq, " could not be written");
        platform_cell_released(questions, platform_place_g_program_owner);
        platform_cell_released(pairs, platform_place_g_program_owner);
        pair_work_ended(work);
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity pair: ");
        mmgr_line_decimal(output_line, work->queries, 1u);
        mmgr_line_put(output_line, " queries, ");
        mmgr_line_decimal(output_line, open, 1u);
        mmgr_line_put(output_line, " open, ");
        mmgr_line_decimal(output_line, closed, 1u);
        mmgr_line_put(output_line, " closed, ");
        mmgr_line_decimal(output_line, unqueried, 1u);
        mmgr_line_put(output_line, " not queried, written to ");
        mmgr_line_put(output_line, klq);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the lessons stored, those carried in and those taught, passed to the run for the next run to carry
    overseer_lessons_passed(qry_member_run());
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity pair: ");
        mmgr_line_decimal(output_line, work->conferences, 1u);
        mmgr_line_put(output_line, " conferences called by refusals, ");
        mmgr_line_decimal(output_line, work->lessons_taught, 1u);
        mmgr_line_put(output_line, " lessons taught, ");
        mmgr_line_decimal(output_line, lessons_carried, 1u);
        mmgr_line_put(output_line, " carried in");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // The path this cycle read off the queries, each pair and its verdict, an open pair the question a further pass
    // takes up. It goes to the query record with every query it contained and every query this cycle put once the run
    // writes R back
    kqr_paths_clear(&s_query_record);
    static KqrPath s_path;
    for (unsigned long long at = 0ULL; at < pair_count; at += 1ULL)
    {
        const PairPut *const pair = &pairs[at];
        (void)identity_name_set(s_path.first, EMBED_SIZEOF(s_path.first), pair->first.text,
                                PLATFORM_TEXT_TO_TERMINATOR);
        (void)identity_name_set(s_path.second, EMBED_SIZEOF(s_path.second), pair->second.text,
                                PLATFORM_TEXT_TO_TERMINATOR);
        s_path.read = (pair->reads[0] == '\0') ? 0 : 1;
        s_path.reads =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = pair->reads, .end = EMBED_NULL, .base = 16);
        (void)identity_name_set(s_path.verdict, EMBED_SIZEOF(s_path.verdict), pair->verdict.text,
                                PLATFORM_TEXT_TO_TERMINATOR);
        kqr_path_add(&s_query_record, &s_path);
        pair_row_passed(pair->first.text, pair->second.text, s_path.read, s_path.reads, pair->verdict.text);
    }
    platform_cell_released(questions, platform_place_g_program_owner);
    platform_cell_released(pairs, platform_place_g_program_owner);
    pair_work_ended(work);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_klq_identity pair: ");
        mmgr_line_decimal(output_line, s_query_record.query_count, 1u);
        mmgr_line_put(output_line, " queries stored in the query record, ");
        mmgr_line_decimal(output_line, s_query_record.query_count - recorded_before, 1u);
        mmgr_line_put(output_line, " of them put this cycle");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// The put beneath its query in the log, and the product queried over the cases at its link. The
// product is what the form reads there, and what it and its stand-in write.

// the piece written onto `line` with each line's end a space
static void line_ends_spaced(VerbaLinea *line, CarrierPiece piece)
{
    for (embed_word at = 0u; at < piece.length; at += 1u)
    {
        mmgr_line_ch(line, (piece.text[at] == '\n') ? ' ' : piece.text[at]);
    }
}

// 1 where the terminated `value` is a number as a literal operand writes it. That is a sign at its start, and then
// hex digits after 0x or decimal digits
static int literal_number(const char *value)
{
    static TablePatternOnce s_number;
    TableMatch match;
    return table_matched(table_once(&s_number, "-?(0x[0-9a-fA-F]+|[0-9]+)", 1), value,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                         &match);
}

// the terminated `value` read as std::stoll reads it with base 0: a sign, then hex after 0x, octal after a 0, decimal
static unsigned long long literal_value(const char *value)
{
    const int negative = value[0] == '-';
    const char *digits = negative ? (value + 1) : value;
    unsigned int base = 10u;
    if ((digits[0] == '0') && ((digits[1] == 'x') || (digits[1] == 'X')))
    {
        base = 16u;
        digits += 2;
    }
    else if (digits[0] == '0')
    {
        base = 8u;
    }
    const unsigned long long magnitude =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = EMBED_NULL, .base = base);
    // a negative literal goes as its two's complement, as the cast of a negative long long does
    return negative ? (0ULL - magnitude) : magnitude;
}

// a read the chain binds to a literal, and the literal's value
struct LiteralRead
{
    CarrierName name;
    unsigned long long value;
};

// the reads the chain binds to literals, each once
struct LiteralReads
{
    LiteralRead read[CARRIER_FORM_READS_MAX];
    unsigned int count;
};

// the value `literals` holds of the terminated `name`, or EMBED_NULL where it holds none
static const unsigned long long *literal_of(const LiteralReads *literals, const char *name)
{
    for (unsigned int at = 0u; at < literals->count; at += 1u)
    {
        if (carrier_is(&literals->read[at].name, name))
        {
            return &literals->read[at].value;
        }
    }
    return EMBED_NULL;
}

// `value` given to `name` in `literals`, in place of what it gave the name before, where they hold room for it
static void literal_set(LiteralReads *literals, const CarrierName *name, unsigned long long value)
{
    unsigned int at = 0u;
    while ((at < literals->count) && !carrier_is(&literals->read[at].name, name->text))
    {
        at += 1u;
    }
    if (at >= CARRIER_FORM_READS_MAX)
    {
        return;
    }
    literals->read[at].name = *name;
    literals->read[at].value = value;
    literals->count += (at == literals->count) ? 1u : 0u;
}

// what one round of the product queries of the link, and what came back of it. It holds the link and the work,
// and the reads in the order the round queries them. Then the literal value of each read the chain binds to one
struct ProductRound
{
    const PutLink *link;
    PairWork *work;
    const char *chain_text;
    CarrierPiece found;
    long form_lines;
    const CarrierReads *reads_named;
    const LiteralReads *literal_reads;
};

// what each side of a put wrote on every case, in cells of the temporary tier at the question's count of cases. Then
// how many each holds
struct ProductWrites
{
    unsigned long long *side[2];
    unsigned long long count[2];
};

// the writes' cells given back
static void product_writes_ended(ProductWrites *writes)
{
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        platform_cell_released(writes->side[side], platform_place_g_program_owner);
        writes->side[side] = EMBED_NULL;
        writes->count[side] = 0ULL;
    }
}

// a line of the trace: `head`, the name, the cut's place, its count of links, then the cut's text
static void cut_traced(const char *head, const char *name, const char *place, const char *address,
                       unsigned long long links, const char *cut)
{
    VerbaLinea *const line = query_log_line(s_trace_log);
    mmgr_line_put(line, head);
    mmgr_line_put(line, name);
    mmgr_line_put(line, place);
    mmgr_line_put(line, address);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, links, 1u);
    mmgr_line_put(line, " links:\n");
    mmgr_line_put(line, cut);
    query_log_flushed(s_trace_log);
}

// the cut into `code`, which this begins, assembled where its text is not empty, and the count of its links
static unsigned long long cut_assembled(const PairWork *work, PlatformText *cut, IdentityCode *code)
{
    identity_code_begun(code, PLATFORM_TIER_TEMPORARY);
    if (platform_text_size(cut) != 0ULL)
    {
        vendor_assembled(work->machine, platform_text_bytes(cut), code);
    }
    return code->count / 16ULL;
}

// a read's values: a cell of the temporary tier at `cases` values [OWNS], or EMBED_NULL where the pool cannot meet it
static unsigned long long *read_values(unsigned int cases)
{
    return (unsigned long long *)platform_cell_taken(((cases != 0u) ? cases : 1u) * EMBED_SIZEOF(unsigned long long),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
}

// the cuts a put requires at max: one for each read and one for each side
#define PRODUCT_CUTS_MAX (CARRIER_FORM_READS_MAX + 2u)

// The cuts the product requires, put together. One goes before the form for each value it reads that a register
// contains, and one after it for each side's product. Each is the carrier with the value stored in place of its
// answer, and nothing between. A cut the part refuses costs no other cut its answer. What each read came to goes
// into `put_reads`, and what each side wrote into `put_writes`
static void product_put(const ProductRound *round, ConceptReads *put_reads, ProductWrites *put_writes)
{
    const PutLink *const link = round->link;
    PairWork *const work = round->work;
    RunQuestion *const question = link->question;
    IdentityCode cut_codes[PRODUCT_CUTS_MAX];
    int cut_dangerous[PRODUCT_CUTS_MAX];
    // the stand-in's cut stores it at the form's link, its probe place; every other cut is the carrier's own and
    // contains none
    unsigned int cut_places[PRODUCT_CUTS_MAX];
    unsigned int cut_count = 0u;
    for (unsigned int at = 0u; at < round->reads_named->count; at += 1u)
    {
        const char *const read_text = round->reads_named->name[at].text;
        if ((literal_of(round->literal_reads, read_text) != EMBED_NULL) || (read_text[0] == '['))
        {
            continue;
        }
        PlatformText cut;
        identity_text_begun(&cut);
        (void)carrier_cut_at_read(&link->flow->links, link->flow->cases_defined, round->chain_text, link->link_at,
                                  round->form_lines, read_text, "", 0, &cut);
        const unsigned long long links = cut_assembled(work, &cut, &cut_codes[cut_count]);
        if (s_trace_log != EMBED_NULL)
        {
            cut_traced("reads ", read_text, ", the carrier cut at ", link->address, links,
                       (platform_text_size(&cut) != 0ULL) ? platform_text_bytes(&cut) : "");
        }
        platform_text_ended(&cut);
        cut_dangerous[cut_count] = 0;
        cut_places[cut_count] = (unsigned int)RUN_PLACE_NONE;
        cut_count += 1u;
    }
    // the form's product and its stand-in's, each the value it writes on every case as the part stores it at the
    // form. The carrier cut just after it gives the value: the links after the form are a delta of their own
    PlatformText found_copy;
    identity_text_begun(&found_copy);
    (void)mmgr_line_put_n(&found_copy.line, round->found.text, round->found.length);
    const char *const found_bytes = platform_text_bytes(&found_copy);
    const char *const sides[2] = {(found_bytes != EMBED_NULL) ? found_bytes : "", link->located};
    const char *const side_names[2] = {"from", "to"};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        int wide = 0;
        CarrierName product;
        carrier_form_product(carrier_piece_of(sides[side]), &wide, &product);
        // the stand-in's side goes unwritten where a lesson blocks the stand-in from the part
        PlatformText cut;
        identity_text_begun(&cut);
        if ((product.text[0] != '\0') && !((side == 1u) && link->are_in_blocked))
        {
            (void)carrier_cut_at_read(&link->flow->links, link->flow->cases_defined, round->chain_text, link->link_at,
                                      round->form_lines, product.text, sides[side], wide, &cut);
        }
        const unsigned long long links = cut_assembled(work, &cut, &cut_codes[cut_count]);
        if (s_trace_log != EMBED_NULL)
        {
            char name[CARRIER_NAME_BYTES + 8u];
            VerbaLinea name_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&name_line, side_names[side]);
            mmgr_line_put(&name_line, " ");
            mmgr_line_put(&name_line, product.text);
            (void)mmgr_line_finish(&name_line);
            cut_traced("writes ", name, ", the carrier cut after ", link->address, links,
                       (platform_text_size(&cut) != 0ULL) ? platform_text_bytes(&cut) : "");
        }
        platform_text_ended(&cut);
        cut_dangerous[cut_count] = (side == 1u) ? t_dangerous : 0;
        // a carrier's lines are far below 2^32
        cut_places[cut_count] = (side == 1u) ? (unsigned int)link->link_at : (unsigned int)RUN_PLACE_NONE;
        cut_count += 1u;
    }
    platform_text_ended(&found_copy);
    PlatformArray cut_answers;
    platform_array_begun(&cut_answers, EMBED_SIZEOF(RunQuestion), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    cuts_queried(cut_codes, cut_count, cut_dangerous, cut_places, question, &work->queries, link->flow->registers,
                 &cut_answers);
    VerbaLinea *const line = query_log_line(s_query_log);
    unsigned long long cut_at = 0ULL;
    for (unsigned int at = 0u; (at < round->reads_named->count) && (put_reads->count < CONCEPT_READS_MAX); at += 1u)
    {
        const CarrierName *const read = &round->reads_named->name[at];
        const unsigned long long *const literal = literal_of(round->literal_reads, read->text);
        ConceptRead *const concept_read = &put_reads->read[put_reads->count];
        put_reads->count += 1u;
        concept_read->name = *read;
        concept_read->values = EMBED_NULL;
        concept_read->count = 0ULL;
        // a parameter the chain binds to a literal is that literal on every case, and requires nothing
        if (literal != EMBED_NULL)
        {
            mmgr_line_put(line, "reads ");
            mmgr_line_put(line, read->text);
            concept_read->values = read_values(question->cases);
            for (unsigned int place = 0u; (concept_read->values != EMBED_NULL) && (place < question->cases);
                 place += 1u)
            {
                mmgr_line_put(line, " ");
                mmgr_line_hex(line, *literal, 1u);
                concept_read->values[place] = *literal;
                concept_read->count += 1ULL;
            }
            mmgr_line_ch(line, '\n');
            continue;
        }
        // an operand of a case the form loads itself reads as the question contains it, and requires nothing
        if (read->text[0] == '[')
        {
            // the operand's number follows `[case `, six bytes, and is far below 2^32
            const unsigned int operand = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                  .src = read->text + 6, .end = EMBED_NULL, .base = 10);
            mmgr_line_put(line, "reads [");
            mmgr_line_decimal(line, operand, 1u);
            mmgr_line_put(line, "]");
            char name[32];
            VerbaLinea name_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_ch(&name_line, '[');
            mmgr_line_decimal(&name_line, operand, 1u);
            mmgr_line_ch(&name_line, ']');
            const embed_word name_length = mmgr_line_finish(&name_line);
            carrier_named(&concept_read->name, name, name_length);
            concept_read->values = read_values(question->cases);
            for (unsigned int place = 0u; (concept_read->values != EMBED_NULL) && (place < question->cases);
                 place += 1u)
            {
                const unsigned int *const words = question->word[place];
                const unsigned long long value =
                    ((2u * operand + 1u) < RUN_IN_WORDS)
                        ? (((unsigned long long)words[2u * operand + 1u] << 32u) | words[2u * operand])
                        : 0ULL;
                mmgr_line_put(line, " ");
                mmgr_line_hex(line, value, 1u);
                concept_read->values[place] = value;
                concept_read->count += 1ULL;
            }
            mmgr_line_ch(line, '\n');
            continue;
        }
        const RunQuestion *const cut = (const RunQuestion *)platform_array_at(&cut_answers, cut_at);
        const int unwritten = cut_codes[cut_at].count == 0ULL;
        cut_at += 1ULL;
        mmgr_line_put(line, "reads ");
        mmgr_line_put(line, read->text);
        if (unwritten || (cut->outcome != RUN_ANSWERED))
        {
            mmgr_line_put(line, " refused ");
            mmgr_line_put(line, unwritten ? "unwritten" : cut->refused);
            mmgr_line_ch(line, '\n');
            continue;
        }
        concept_read->values = read_values(question->cases);
        for (unsigned int place = 0u; (concept_read->values != EMBED_NULL) && (place < question->cases); place += 1u)
        {
            mmgr_line_put(line, " ");
            mmgr_line_hex(line, cut->answered[place], 1u);
            concept_read->values[place] = cut->answered[place];
            concept_read->count += 1ULL;
        }
        mmgr_line_ch(line, '\n');
    }
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const RunQuestion *const cut = (const RunQuestion *)platform_array_at(&cut_answers, cut_at);
        const int unwritten = cut_codes[cut_at].count == 0ULL;
        cut_at += 1ULL;
        mmgr_line_put(line, "writes ");
        mmgr_line_put(line, side_names[side]);
        if (unwritten || (cut->outcome != RUN_ANSWERED))
        {
            mmgr_line_put(line, " refused ");
            mmgr_line_put(line, unwritten ? "unwritten" : cut->refused);
            mmgr_line_ch(line, '\n');
            continue;
        }
        put_writes->side[side] = read_values(question->cases);
        for (unsigned int place = 0u; (put_writes->side[side] != EMBED_NULL) && (place < question->cases); place += 1u)
        {
            mmgr_line_put(line, " ");
            mmgr_line_hex(line, cut->answered[place], 1u);
            put_writes->side[side][place] = cut->answered[place];
            put_writes->count[side] += 1ULL;
        }
        mmgr_line_ch(line, '\n');
    }
    query_log_flushed(s_query_log);
    platform_array_ended(&cut_answers);
    for (unsigned int at = 0u; at < cut_count; at += 1u)
    {
        platform_array_ended(&cut_codes[at]);
    }
}

// the put's product made of its reads and writes, over the cases both sides wrote
static void product_made(const ConceptReads *reads, const ProductWrites *writes, const ConceptCased *cased,
                         ConceptProduct *product)
{
    const unsigned long long count = (writes->count[0] < writes->count[1]) ? writes->count[0] : writes->count[1];
    concept_product_made(reads, writes->side[0], writes->side[1], count, cased, product);
}

// the values the pair's forms write of their own on the query's log: `head`, then each value
static void qualifiers_logged(const char *head, const CarrierNumbers *qualifiers)
{
    VerbaLinea *const line = query_log_line(s_query_log);
    mmgr_line_put(line, head);
    for (unsigned int at = 0u; at < qualifiers->count; at += 1u)
    {
        mmgr_line_put(line, " ");
        mmgr_line_hex(line, qualifiers->number[at], 1u);
    }
    mmgr_line_ch(line, '\n');
}

// 1 where the terminated `value` is the terminated `other`
static int value_is(const char *value, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .ci = EMBED_FALSE);
}

// What the form reads, in the order it names its parameters, into `form_reads`, and the literal of each read the chain
// binds to one into `literal_reads`. A parameter inside `[` and `]` shows where the form reads and is no value it
// reads. The registers the form reads follow, each once
static void form_reads_named(const PutLink *link, const Ruleset *sass, const CarrierReads *registers_named,
                             CarrierReads *form_reads, LiteralReads *literal_reads)
{
    PlatformArray tokens;
    identity_pieces_begun(&tokens);
    form_tokens(carrier_piece_of(link->from_text), &tokens);
    const IdentityName zero = ruleset_fixed_name(sass, "zero");
    int addressed = 0;
    for (unsigned long long at = 0ULL; at < tokens.count; at += 1ULL)
    {
        const CarrierPiece token = identity_piece_at(&tokens, at);
        addressed += identity_piece_is(token, "[") ? 1 : identity_piece_is(token, "]") ? -1 : 0;
        const unsigned int parameter =
            (token.length >= 3u) ? (unsigned int)(unsigned char)(token.text[1] - 'A') : link->from_names->count;
        const IdentityName *const value_name = (parameter < link->from_names->count)
                                                   ? pair_given_of(link->given, link->from_names->name[parameter].text)
                                                   : EMBED_NULL;
        if ((token.text[0] != '\x01') || (addressed > 0) || (value_name == EMBED_NULL))
        {
            continue;
        }
        const CarrierPiece part = carrier_after(token, 3u);
        const char *const value = value_name->text;
        char named[CARRIER_TEXT_MAX * 2u];
        VerbaLinea named_line = mmgr_line_over(named, EMBED_SIZEOF(named));
        mmgr_line_put(&named_line, value);
        (void)mmgr_line_put_n(&named_line, part.text, part.length);
        const embed_word named_length = mmgr_line_finish(&named_line);
        CarrierName read;
        read.text[0] = '\0';
        const int flag = value_is(value, "PT") || value_is(value, "!PT");
        if (carrier_reads_hold(registers_named, named))
        {
            carrier_named(&read, named, named_length);
        }
        else if (value_is(value, zero.text) || flag || literal_number(value))
        {
            // a flag bound to a literal reads as a flag, `P` before its name
            char literal_name[CARRIER_TEXT_MAX * 2u];
            VerbaLinea literal_line = mmgr_line_over(literal_name, EMBED_SIZEOF(literal_name));
            mmgr_line_put(&literal_line, flag ? "P=" : "=");
            mmgr_line_put(&literal_line, link->from_names->name[parameter].text);
            (void)mmgr_line_put_n(&literal_line, part.text, part.length);
            const embed_word literal_length = mmgr_line_finish(&literal_line);
            carrier_named(&read, literal_name, literal_length);
            const unsigned long long literal = value_is(value, "PT") ? 1ULL
                                               : (value_is(value, zero.text) || value_is(value, "!PT"))
                                                   ? 0ULL
                                                   : literal_value(value);
            literal_set(literal_reads, &read, literal);
        }
        if ((read.text[0] != '\0') && !carrier_reads_hold(form_reads, read.text))
        {
            carrier_reads_added(form_reads, &read);
        }
    }
    platform_array_ended(&tokens);
    for (unsigned int at = 0u; at < registers_named->count; at += 1u)
    {
        if (!carrier_reads_hold(form_reads, registers_named->name[at].text))
        {
            carrier_reads_added(form_reads, &registers_named->name[at]);
        }
    }
}

// 1 where every read of `reads` holds a value
static int reads_whole(const ConceptReads *reads)
{
    int whole = reads->count != 0u;
    for (unsigned int at = 0u; at < reads->count; at += 1u)
    {
        whole &= (reads->read[at].count != 0ULL) ? 1 : 0;
    }
    return whole;
}

// The put beneath its query in the log. The link as it was, and the link located in its place, each on one line of
// the log. Then, as names, the operands only the form it was gives. Then the product: what the form reads at the
// link, and what it and its stand-in write. The put queries them over the cases and puts them to the product.
//
// A product the question's cases leave short of whole goes again over every combination of the values the cases
// hold. 1 where a put added a row that came back one way, signal, 0 where it added none or only rows that came
// back both ways
int PutLink::logged(PairWork *work) const
{
    const char *const chain_text = flow->text;
    const CarrierPiece found_text = found_group(found, 0u, chain_text);
    VerbaLinea *const line = query_log_line(s_query_log);
    mmgr_line_put(line, "pair ");
    mmgr_line_put(line, to);
    mmgr_line_put(line, " in place of ");
    mmgr_line_put(line, from);
    mmgr_line_put(line, " at ");
    mmgr_line_put(line, address);
    mmgr_line_put(line, "\nfrom ");
    line_ends_spaced(line, found_text);
    mmgr_line_put(line, "\nto ");
    line_ends_spaced(line, carrier_piece_of(located));
    mmgr_line_put(line, "\nonly");
    for (unsigned int at = 0u; at < from_names->count; at += 1u)
    {
        const char *const name = from_names->name[at].text;
        const IdentityName *const value = pair_given_of(given, name);
        if ((value != EMBED_NULL) && !pair_name_held(read_by_to, name))
        {
            mmgr_line_put(line, " ");
            mmgr_line_put(line, value->text);
        }
    }
    // each of the form's parameters the stand-in writes a literal in place of: one structure, bound
    if (unified && (fixed->count != 0u))
    {
        mmgr_line_put(line, "\nbinds");
        for (unsigned int marker = 0u; marker < FORM_MARKERS; marker += 1u)
        {
            if (fixed->held[marker] == 0u)
            {
                continue;
            }
            const unsigned int parameter = marker - (unsigned int)'A';
            mmgr_line_put(line, " ");
            mmgr_line_put(line, (parameter < from_names->count) ? from_names->name[parameter].text : "?");
            mmgr_line_put(line, "=");
            (void)mmgr_line_put_n(line, fixed->value[marker].text, fixed->value[marker].length);
        }
    }
    mmgr_line_put(line, "\nvector registers ");
    mmgr_line_decimal(line, question->registers, 1u);
    mmgr_line_put(line, " lanes ");
    mmgr_line_decimal(line, question->cases, 1u);
    mmgr_line_put(line, " operands ");
    mmgr_line_decimal(line, flow->operands, 1u);
    mmgr_line_put(line, " delta ");
    mmgr_line_decimal_signed(line, delta);
    mmgr_line_put(line, " seed ");
    mmgr_line_decimal(line, work->seed, 1u);
    mmgr_line_ch(line, '\n');
    // what the form's product holds. Each register it reads that a case reaches, and its value on every case as the
    // part stores it at the form. The carrier cut there stores the value in its place
    long form_lines = 0;
    for (embed_word at = 0u; at < found_text.length; at += 1u)
    {
        form_lines += (found_text.text[at] == '\n') ? 1 : 0;
    }
    form_lines += ((found_text.length != 0u) && (found_text.text[found_text.length - 1u] == '\n')) ? 0 : 1;
    // What the form reads, in the order it names its parameters. A parameter the chain binds to a literal reads as
    // that literal on every case. So every carrier of the form reads it as one set of values. With none bound, the
    // registers go in the order the form names them
    static thread_local CarrierReads t_registers_named;
    static thread_local CarrierReads t_form_reads;
    static thread_local LiteralReads t_literal_reads;
    t_registers_named.count = 0u;
    t_form_reads.count = 0u;
    t_literal_reads.count = 0u;
    carrier_form_reads(&flow->links, flow->cases_defined, found_text, link_at, &t_registers_named);
    form_reads_named(this, work->sass, &t_registers_named, &t_form_reads, &t_literal_reads);
    const CarrierReads *const reads_named = (t_literal_reads.count == 0u) ? &t_registers_named : &t_form_reads;
    const ProductRound round = {this, work, chain_text, found_text, form_lines, reads_named, &t_literal_reads};
    // the values the pair's forms write of their own, each put to the product with every case value
    qualifiers_logged("qualifies", qualifiers);
    const unsigned long long signal_before = concept_signal(product);
    static thread_local ConceptReads t_put_reads;
    t_put_reads.count = 0u;
    ProductWrites put_writes = {{EMBED_NULL, EMBED_NULL}, {0ULL, 0ULL}};
    product_put(&round, &t_put_reads, &put_writes);
    product_made(&t_put_reads, &put_writes, pair_cased, product);
    // A product the question's cases leave short of whole goes over every combination of the values the cases hold.
    // That happens at each put of a shape no link read before whose every read the part answered. It goes run by
    // run, until the product is whole or the runs end
    const int read_whole = reads_whole(&t_put_reads);
    concept_reads_ended(&t_put_reads);
    product_writes_ended(&put_writes);
    if (shape_new && read_whole && !concept_whole(product, pair_cased))
    {
        const unsigned int runs = whole_cases(question, qualifiers->number, qualifiers->count, 0u);
        for (unsigned int run = 0u; (run < runs) && !concept_whole(product, pair_cased); run += 1u)
        {
            (void)whole_cases(question, qualifiers->number, qualifiers->count, run);
            VerbaLinea *const head = query_log_line(s_query_log);
            mmgr_line_put(head, "pair ");
            mmgr_line_put(head, to);
            mmgr_line_put(head, " in place of ");
            mmgr_line_put(head, from);
            mmgr_line_put(head, " at ");
            mmgr_line_put(head, address);
            mmgr_line_ch(head, '\n');
            qualifiers_logged("qualified", qualifiers);
            t_put_reads.count = 0u;
            ProductWrites whole_writes = {{EMBED_NULL, EMBED_NULL}, {0ULL, 0ULL}};
            product_put(&round, &t_put_reads, &whole_writes);
            product_made(&t_put_reads, &whole_writes, pair_cased, product);
            concept_reads_ended(&t_put_reads);
            product_writes_ended(&whole_writes);
        }
        stall_cases(question, places);
    }
    return (concept_signal(product) > signal_before) ? 1 : 0;
}

// The put: one form was in for by the other at each of its links in each carrier, until the
// part answers one apart

// a line of the trace: `pair <to> in place of <from> at <address>: <tail>`
static void put_traced(const char *to, const char *from, const char *address, const char *tail)
{
    VerbaLinea *const line = query_log_line(s_trace_log);
    mmgr_line_put(line, "pair ");
    mmgr_line_put(line, to);
    mmgr_line_put(line, " in place of ");
    mmgr_line_put(line, from);
    mmgr_line_put(line, " at ");
    mmgr_line_put(line, address);
    mmgr_line_put(line, ": ");
    mmgr_line_put(line, tail);
    mmgr_line_ch(line, '\n');
    query_log_flushed(s_trace_log);
}

// What a put reads before any link. The two forms marked, their names, and the stand-in read against the form. Then
// the form's parameters the stand-in reads, the values the forms write of their own and the values the product is
// whole over
struct PutForms
{
    FormNames from_names;
    FormNames to_names;
    PlatformText from_text;
    PlatformText to_text;
    FormBinding bound;
    FormBinding fixed;
    int unified;
    int const_loaded;
    PairNames read_by_to;
    CarrierNumbers qualifiers;
    ConceptCased pair_cased;
};

// the forms of the put of `to` in place of `from` read into `forms`: 1, or 0 where the ruleset does not write either
// form
static int put_forms_read(const Ruleset *sass, const ConceptCased *cased, const char *from, const char *to,
                          PutForms *forms)
{
    identity_text_begun(&forms->from_text);
    identity_text_begun(&forms->to_text);
    (void)marked(sass, from, &forms->from_names, &forms->from_text);
    (void)marked(sass, to, &forms->to_names, &forms->to_text);
    const char *const from_bytes = platform_text_bytes(&forms->from_text);
    const char *const to_bytes = platform_text_bytes(&forms->to_text);
    const char *const from_written = (from_bytes != EMBED_NULL) ? from_bytes : "";
    const char *const to_written = (to_bytes != EMBED_NULL) ? to_bytes : "";
    // the stand-in read against the form token by token. What the form writes in place of the stand-in's parameters,
    // and each of the form's parameters the stand-in writes a literal in place of
    forms->unified = form_unified(sass, to_written, from_written, &forms->bound, &forms->fixed);
    // a const load and a plain one. The first link alike is the part's answer, and the question stays open for the
    // chain to settle. Or it stays open for a lower identity to witness where the rest of the chain fails
    forms->const_loaded = form_const_loaded(from_written, to_written);
    // the form's parameters the stand-in reads: by name, or in place of one of its own
    forms->read_by_to.count = 0u;
    for (unsigned int at = 0u; at < forms->to_names.count; at += 1u)
    {
        pair_name_added(&forms->read_by_to, forms->to_names.name[at].text);
    }
    for (unsigned int marker = 0u; marker < FORM_MARKERS; marker += 1u)
    {
        const CarrierPiece aligned = forms->bound.value[marker];
        if ((forms->bound.held[marker] == 0u) || !forms->unified || (aligned.length < 2u) ||
            (aligned.text[0] != '\x01'))
        {
            continue;
        }
        const unsigned int parameter = (unsigned int)(unsigned char)(aligned.text[1] - 'A');
        if (parameter < forms->from_names.count)
        {
            pair_name_added(&forms->read_by_to, forms->from_names.name[parameter].text);
        }
    }
    // the values the two forms write of their own, as the ruleset gives them, and the values the pair's product is
    // whole over with them
    forms->qualifiers.count = 0u;
    carrier_literals(carrier_piece_of(from_written), &forms->qualifiers);
    carrier_literals(carrier_piece_of(to_written), &forms->qualifiers);
    concept_cased_ended(&forms->pair_cased);
    concept_values_qualified(cased, &forms->qualifiers, &forms->pair_cased);
    return (from_written[0] != '\0') && (to_written[0] != '\0');
}

// What a link gives each parameter of the form by name, into `given`: what the group of its marker matched
static void link_given(const FormGroups *group, const FormNames *from_names, const FoundLink *found_link,
                       const char *chain_text, PairGiven *given)
{
    given->count = 0u;
    for (unsigned int marker = (unsigned int)'A'; marker < FORM_MARKERS; marker += 1u)
    {
        const unsigned int at_group = group->group[marker];
        const unsigned int parameter = marker - (unsigned int)'A';
        if ((at_group != 0u) && (parameter < from_names->count) && (at_group < FOUND_GROUPS))
        {
            const CarrierPiece value = found_group(found_link, at_group, chain_text);
            pair_given_set(given, from_names->name[parameter].text, value.text, value.length);
        }
    }
}

// Each of the stand-in's parameters given by name, or where the link gives none, by what the form writes in its place,
// token by token. That is an argument of the form, or a literal the form writes there. Each goes into `arguments`. 1,
// or 0 where one is unbound
static int stand_in_arguments(const PutForms *forms, const PairGiven *given, IdentityName *arguments)
{
    for (unsigned int parameter = 0u; parameter < forms->to_names.count; parameter += 1u)
    {
        const char *const name = forms->to_names.name[parameter].text;
        const unsigned int marker = (unsigned int)'A' + parameter;
        const int aligned = (marker < FORM_MARKERS) && (forms->bound.held[marker] != 0u);
        const CarrierPiece aligned_piece = aligned ? forms->bound.value[marker] : CarrierPiece{"", 0u};
        const IdentityName *const direct = pair_given_of(given, name);
        // a marker's letter lies past its first byte, and an empty binding names none
        const unsigned int through =
            (aligned_piece.length >= 2u) ? (unsigned int)(unsigned char)(aligned_piece.text[1] - 'A') : FORM_NAMES_MAX;
        const int marked_binding = aligned && (aligned_piece.length != 0u) && (aligned_piece.text[0] == '\x01');
        const IdentityName *const by_form = (forms->unified && marked_binding && (through < forms->from_names.count))
                                                ? pair_given_of(given, forms->from_names.name[through].text)
                                                : EMBED_NULL;
        if (direct != EMBED_NULL)
        {
            arguments[parameter] = *direct;
        }
        else if (by_form != EMBED_NULL)
        {
            arguments[parameter] = *by_form;
        }
        else if (forms->unified && aligned && !marked_binding)
        {
            (void)IDENTITY_SET(arguments[parameter], aligned_piece.text, aligned_piece.length);
        }
        else
        {
            return 0;
        }
    }
    return 1;
}

// `from` was in for by `to` at each of its links in each carrier, until the part answers one apart. 1 with its
// verdict, closed at the first link apart or open with the cases alike at every link the part answered. 0 where the
// part answered none
int PairWork::put(const char *from, const char *to, PairVerdict *verdict)
{
    RunQuestion *const question = t_question;
    unsigned int *const places = t_places;
    static thread_local PutForms t_forms;
    PutForms &forms = t_forms;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &forms, .bytes = EMBED_SIZEOF(forms), .val = 0);
    if (!put_forms_read(sass, &cased, from, to, &forms))
    {
        platform_text_ended(&forms.to_text);
        platform_text_ended(&forms.from_text);
        return 0;
    }
    const char *const from_written = platform_text_bytes(&forms.from_text);
    static thread_local FormGroups t_group;
    FormGroups &group = t_group;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &group, .bytes = EMBED_SIZEOF(group), .val = 0);
    PlatformArray found_links;
    platform_array_begun(&found_links, EMBED_SIZEOF(FoundLink), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    char drawn_for[CARRIER_TEXT_MAX * 2u];
    {
        VerbaLinea drawn_line = mmgr_line_over(drawn_for, EMBED_SIZEOF(drawn_for));
        mmgr_line_put(&drawn_line, from);
        mmgr_line_ch(&drawn_line, ' ');
        mmgr_line_put(&drawn_line, to);
        (void)mmgr_line_finish(&drawn_line);
    }
    links_of(&carriers, seed, from_written, &group, drawn_for, &found_links);
    // the pair's product over every put, the shapes of what the form read at each, and its verdict where a put
    // closed it
    unsigned int alike_cases = 0u;
    int answered = 0;
    ConceptProduct product;
    concept_product_begun(&product);
    PlatformText shapes;
    identity_text_begun(&shapes);
    char closed[CARRIER_TEXT_MAX];
    closed[0] = '\0';
    // the least long: the largest long, all its bits but the sign set, negated, less one
    long band = -(long)(~0UL >> 1u) - 1L;
    int band_truthy = 0;
    int ended = 0;
    int result = -1;
    if (found_links.count == 0ULL)
    {
        chose("no_link", "-");
    }
    static thread_local PairGiven t_given;
    PairGiven &given = t_given;
    for (unsigned long long found_at = 0ULL; !ended && (found_at < found_links.count); found_at += 1ULL)
    {
        const FoundLink *const found_link = (const FoundLink *)platform_array_at(&found_links, found_at);
        const CarrierChain *const flow = carrier_chain_of(&carriers, found_link->chain.text);
        const char *const chain_text = (flow != EMBED_NULL) ? flow->text : "";
        const embed_word chain_size = (flow != EMBED_NULL) ? flow->length : 0u;
        const CarrierPiece found = found_group(found_link, 0u, chain_text);
        const long link_at = found_link->link_at;
        char link_address[CARRIER_TEXT_MAX];
        link_address_written(found_link->chain.text, link_at, link_address, EMBED_SIZEOF(link_address));
        link_given(&group, &forms.from_names, found_link, chain_text, &given);
        // A carrier is one that reads what the form writes: its first parameter, the register it writes, named again
        // after it. It reads a pair's high word where the chain names the pair. A link nothing reads answers alike
        // whatever is in for it
        const unsigned int first_group = group.group[(unsigned int)'A'];
        const CarrierPiece written = ((first_group != 0u) && (first_group < FOUND_GROUPS))
                                         ? found_group(found_link, first_group, chain_text)
                                         : CarrierPiece{chain_text, 0u};
        const CarrierPiece written_register = register_of(written);
        const CarrierPiece after = {found.text + found.length,
                                    chain_size - (embed_word)(found.text + found.length - chain_text)};
        if ((flow == EMBED_NULL) || (written_register.length == 0u) || !register_named_after(after, written_register))
        {
            chose("unread", link_address);
            continue;
        }
        // a link of the carrier's own, the thread's index, the case's index, the bound or an address, moves the case
        // every thread reads. A form goes in only where its link carries the cases (carrier_flow.h)
        if (!carrier_form_carries(&flow->links, flow->cases_defined, found, link_at))
        {
            chose("carrier_own", link_address);
            continue;
        }
        IdentityName arguments[FORM_NAMES_MAX];
        const char *argument_texts[FORM_NAMES_MAX];
        if (!stand_in_arguments(&forms, &given, arguments))
        {
            chose("parameter_unbound", link_address);
            result = 0;
            ended = 1;
            continue;
        }
        for (unsigned int at = 0u; at < forms.to_names.count; at += 1u)
        {
            argument_texts[at] = arguments[at].text;
        }
        // a stand-in the ruleset cannot write is a malformed question: the put exits, settled. Its scratch is
        // registers past the chain's own
        PlatformText located_text;
        identity_text_begun(&located_text);
        unsigned int scratch_taken = 0u;
        ScratchPast past = {sass, flow->registers, &scratch_taken};
        const RulesetNamedScratch scratch = scratch_past(&past);
        if (!ruleset_form_put(sass, to, argument_texts, forms.to_names.count, &scratch, &located_text))
        {
            chose("unwritable", link_address);
            platform_text_ended(&located_text);
            result = 0;
            ended = 1;
            continue;
        }
        const unsigned long long located_size = platform_text_size(&located_text);
        const char *const located_bytes = platform_text_bytes(&located_text);
        const char *const located = (located_bytes != EMBED_NULL) ? located_bytes : "";
        // a link the stand-in writes as it was is no query
        if ((located_size == found.length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = located, .other = found.text, .bytes = found.length) == 0))
        {
            chose("unchanged", link_address);
            platform_text_ended(&located_text);
            continue;
        }
        t_dangerous = form_dangerous(located);
        PlatformText changed;
        identity_text_begun(&changed);
        // the link's first byte lies within the chain
        (void)mmgr_line_put_n(&changed.line, chain_text, (embed_word)(found.text - chain_text));
        (void)mmgr_line_put_n(&changed.line, located, (embed_word)located_size);
        (void)mmgr_line_put_n(&changed.line, after.text, after.length);
        IdentityCode code;
        identity_code_begun(&code, PLATFORM_TIER_TEMPORARY);
        vendor_assembled(machine, platform_text_bytes(&changed), &code);
        platform_text_ended(&changed);
        if ((code.count / 16ULL) == 0ULL)
        {
            chose("unassembled", link_address);
            platform_array_ended(&code);
            platform_text_ended(&located_text);
            continue;
        }
        // the link's place, its lines before it, is the line it was at
        const unsigned int link = (unsigned int)link_at;
        const char *const address = link_address;
        const HostCases *const expected = host_cases_of(&host, found_link->chain.text);
        // a stand-in a lesson of the overseer blocks answers as blocked at this link, and the part never sees it
        char overseen[160];
        const char *const chain_name = found_link->chain.text;
        if (overseer_blocks(located, chain_name, overseen, EMBED_SIZEOF(overseen)))
        {
            chose("overseen", link_address);
            if (s_trace_log != EMBED_NULL)
            {
                put_traced(to, from, address, overseen);
            }
            platform_array_ended(&code);
            platform_text_ended(&located_text);
            continue;
        }
        // Past the first case apart a link adds to the product alone, only where the form reads in a shape no
        // link read before it. A link of a shape read before contains the same rows, and is no branch of its own. The
        // cycle loops while the product is not whole and a branch stays. It ends at a whole product or with every
        // branch put or steered off. Its verdict is, and it requires nothing
        const int past_closed = closed[0] != '\0';
        // The steer: the links of one delta are one band, the nearest first. A band is truthy where a put in it adds a
        // row that came back one way, signal. It is falsy where its puts add none or only rows that came back both
        // ways, noise. A truthy band steers on to the next. Past the first case apart, a falsy band steers off every
        // farther one. Their links are farther from the cases and read them through more links
        if (found_link->delta != band)
        {
            if (past_closed && (band != (-(long)(~0UL >> 1u) - 1L)) && !band_truthy)
            {
                if (s_query_log != EMBED_NULL)
                {
                    chose("steered_off", link_address);
                }
                platform_array_ended(&code);
                platform_text_ended(&located_text);
                break;
            }
            band = found_link->delta;
            band_truthy = 0;
        }
        PlatformText shape;
        identity_text_begun(&shape);
        read_shape(&flow->links, CarrierPiece{chain_text, chain_size}, flow->cases_defined, found, link_at, &shape);
        const int shape_new = shape_added(&shapes, &shape);
        platform_text_ended(&shape);
        if (past_closed && !shape_new)
        {
            chose("shape_read", link_address);
            platform_array_ended(&code);
            platform_text_ended(&located_text);
            continue;
        }
        // the stand-in is the question's probe place: the cross reads it as the probe it is (measuring_stick_query.c)
        question->place = link;
        const int alike = past_closed ? 0 : vector_alike(&code, expected, places, question, &queries, flow->registers);
        const unsigned int put_outcome = past_closed ? (unsigned int)RUN_GATED : question->outcome;
        platform_array_ended(&code);
        if (!past_closed)
        {
            chose(alike ? "alike" : (put_outcome == RUN_ANSWERED) ? "apart" : "refused", link_address);
        }
        if ((s_trace_log != EMBED_NULL) && !past_closed)
        {
            put_traced(to, from, address,
                       alike                           ? "alike"
                       : (put_outcome == RUN_ANSWERED) ? "apart"
                                                       : question->refused);
        }
        // a put the part refused, or a carrier ended on, calls a conference. Its guidance is what the learner puts
        // next, and a lesson it teaches blocks the stand-in's own product below from the part
        unsigned int guidance = OVERSEER_HANDS_OFF;
        if (!past_closed && !alike && (put_outcome != RUN_ANSWERED) && (put_outcome != RUN_GATED))
        {
            char statement[CARRIER_TEXT_MAX * 4u];
            VerbaLinea statement_line = mmgr_line_over(statement, EMBED_SIZEOF(statement));
            mmgr_line_put(&statement_line, "the pair ");
            mmgr_line_put(&statement_line, from);
            mmgr_line_put(&statement_line, " ");
            mmgr_line_put(&statement_line, to);
            mmgr_line_put(&statement_line, ", ");
            mmgr_line_put(&statement_line, to);
            mmgr_line_put(&statement_line, " put in place of ");
            mmgr_line_put(&statement_line, from);
            mmgr_line_put(&statement_line, " at ");
            mmgr_line_put(&statement_line, address);
            (void)mmgr_line_finish(&statement_line);
            guidance =
                conferred(from, to, statement, located, chain_name, scratch_taken, question, closed, link_address);
        }
        const int are_in_blocked = overseer_blocks(located, chain_name, overseen, EMBED_SIZEOF(overseen));
        // the put beneath its query in the log. The link as it was, the link located in its place, each on one line
        // of the log. Then, as names, the operands only the form it was gives
        if (s_query_log != EMBED_NULL)
        {
            const PutLink put_link = {from,
                                      to,
                                      &forms.from_names,
                                      from_written,
                                      &forms.read_by_to,
                                      forms.unified,
                                      &forms.fixed,
                                      &forms.qualifiers,
                                      &forms.pair_cased,
                                      question,
                                      places,
                                      &product,
                                      found_link->chain.text,
                                      found_link,
                                      &given,
                                      flow,
                                      link_at,
                                      link_address,
                                      located,
                                      address,
                                      found_link->delta,
                                      are_in_blocked,
                                      shape_new};
            band_truthy |= put_link.logged(this);
        }
        platform_text_ended(&located_text);
        // the conference's guidance: the stand-in brought it on, and the pair goes the other way round, or its
        // relation waits. Otherwise the put goes on to its next link as it would
        if (guidance == OVERSEER_OTHER_WAY)
        {
            t_turned = 1;
            break;
        }
        if (guidance == OVERSEER_WAITS)
        {
            break;
        }
        if (past_closed && concept_whole(&product, &forms.pair_cased))
        {
            (void)IDENTITY_SET_TEXT(*verdict, closed);
            result = 1;
            ended = 1;
            continue;
        }
        if (alike)
        {
            for (unsigned int at = 0u; at < question->cases; at += 1u)
            {
                alike_cases += identity_same(host_case(expected, places[at]), "-") ? 0u : 1u;
            }
            answered = 1;
            if (forms.const_loaded)
            {
                const char *const stop[2] = {"const_stop", "alike"};
                chosen(stop, 2u, link_address);
                break;
            }
            continue;
        }
        if (put_outcome == RUN_ANSWERED)
        {
            // the verdict is the first case apart. Where the run keeps the log, the put goes on until the pair's
            // product is whole
            if (closed[0] == '\0')
            {
                VerbaLinea closed_line = mmgr_line_over(closed, EMBED_SIZEOF(closed));
                mmgr_line_put(&closed_line, "closed ");
                mmgr_line_put(&closed_line, address);
                mmgr_line_put(&closed_line, " ");
                case_text(s_apart_at, &closed_line);
                mmgr_line_put(&closed_line, "->");
                mmgr_line_put(&closed_line, host_case(expected, s_apart_at));
                (void)mmgr_line_finish(&closed_line);
            }
            if ((s_query_log == EMBED_NULL) || concept_whole(&product, &forms.pair_cased))
            {
                (void)IDENTITY_SET_TEXT(*verdict, closed);
                result = 1;
                ended = 1;
            }
        }
    }
    platform_text_ended(&forms.to_text);
    platform_text_ended(&forms.from_text);
    concept_product_ended(&product);
    platform_text_ended(&shapes);
    platform_array_ended(&found_links);
    if (result >= 0)
    {
        return result;
    }
    if (closed[0] != '\0')
    {
        (void)IDENTITY_SET_TEXT(*verdict, closed);
        return 1;
    }
    VerbaLinea open_line = mmgr_line_over(verdict->text, EMBED_SIZEOF(verdict->text));
    mmgr_line_put(&open_line, "open ");
    mmgr_line_decimal(&open_line, alike_cases, 1u);
    (void)mmgr_line_finish(&open_line);
    return answered;
}

// The lower witness: a pair whose puts queried nothing, put at the links of a third form. Both forms
// sit in there, and the program checks the two answers of the part against each other.

// the arguments of a form at max, each a name, and how many it holds
struct WitnessArguments
{
    IdentityName argument[FORM_NAMES_MAX];
    const char *text[FORM_NAMES_MAX];
    unsigned int count;
};

// The arguments of a form of parameters `names`, into `arguments`. Each is its operand of the third form's link where
// `given` names it. Or else it is what the other form writes in its place, the operand `given` names of the other's
// parameter there or the literal it writes. 1 where every parameter has an argument
static int arguments_of(const FormNames *names, int unified, const FormBinding *bound, const FormNames *other_names,
                        const PairGiven *given, WitnessArguments *arguments)
{
    arguments->count = 0u;
    for (unsigned int at = 0u; at < names->count; at += 1u)
    {
        IdentityName *const argument = &arguments->argument[at];
        arguments->text[at] = argument->text;
        arguments->count += 1u;
        const IdentityName *const direct = pair_given_of(given, names->name[at].text);
        const unsigned int marker = (unsigned int)'A' + at;
        const int aligned = (marker < FORM_MARKERS) && (bound->held[marker] != 0u);
        if (direct != EMBED_NULL)
        {
            *argument = *direct;
            continue;
        }
        if (!unified || !aligned)
        {
            return 0;
        }
        const CarrierPiece aligned_piece = bound->value[marker];
        if ((aligned_piece.length == 0u) || (aligned_piece.text[0] != '\x01'))
        {
            (void)IDENTITY_SET(*argument, aligned_piece.text, aligned_piece.length);
            continue;
        }
        // a marker's letter lies past its first byte
        const unsigned int other =
            (aligned_piece.length >= 2u) ? (unsigned int)(unsigned char)(aligned_piece.text[1] - 'A') : FORM_NAMES_MAX;
        const IdentityName *const through =
            (other < other_names->count) ? pair_given_of(given, other_names->name[other].text) : EMBED_NULL;
        if (through == EMBED_NULL)
        {
            return 0;
        }
        *argument = *through;
    }
    return 1;
}

// the pair read for the witness. Each form marked and its names, and each read against the other, its binding a piece
// of the other's text
struct WitnessForms
{
    FormNames first_names;
    FormNames second_names;
    PlatformText first_text;
    PlatformText second_text;
    FormBinding first_bound;
    FormBinding second_bound;
    FormBinding fixed;
    int first_unified;
    int second_unified;
};

// what the witness writes at one link: each form located there, its scratch, the two chains assembled, and the two
// questions put
struct WitnessSides
{
    PlatformText located[2];
    unsigned int scratch[2];
    PlatformArray codes;
};

// the sides' texts and codes given back
static void witness_sides_ended(WitnessSides *sides)
{
    identity_codes_ended(&sides->codes);
    platform_text_ended(&sides->located[1]);
    platform_text_ended(&sides->located[0]);
}

// The two forms written at the link `found` of `flow`, into `sides`, with the arguments `given` names. The answer is
// EMBED_NULL where the ruleset writes both and both assemble, else the choice that passes the link over
static const char *witness_written(const PairWork *work, const WitnessForms *forms, const char *const names[2],
                                   const CarrierChain *flow, CarrierPiece found, CarrierPiece after,
                                   const PairGiven *given, WitnessSides *sides)
{
    // each form written in the link's place with the arguments the third form's link gives by name. Where it gives
    // none, through the pair's binding
    static thread_local WitnessArguments t_arguments[2];
    (void)arguments_of(&forms->first_names, forms->first_unified, &forms->first_bound, &forms->second_names, given,
                       &t_arguments[0]);
    (void)arguments_of(&forms->second_names, forms->second_unified, &forms->second_bound, &forms->first_names, given,
                       &t_arguments[1]);
    int writable = 1;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        sides->scratch[side] = 0u;
        ScratchPast past = {work->sass, flow->registers, &sides->scratch[side]};
        const RulesetNamedScratch taken = scratch_past(&past);
        writable = writable && ruleset_form_put(work->sass, names[side], t_arguments[side].text,
                                                t_arguments[side].count, &taken, &sides->located[side]);
    }
    if (!writable)
    {
        return "unwritable";
    }
    const unsigned long long first_size = platform_text_size(&sides->located[0]);
    const unsigned long long second_size = platform_text_size(&sides->located[1]);
    const char *const first_text = platform_text_bytes(&sides->located[0]);
    const char *const second_text = platform_text_bytes(&sides->located[1]);
    // two stand-ins of one text, the pair's binding writing each as the other, query the part for nothing
    if ((first_size == second_size) &&
        ((first_size == 0ULL) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = first_text, .other = second_text,
                                             .bytes = (embed_word)first_size) == 0)))
    {
        return "unchanged";
    }
    PlatformText standing[2];
    const char *standing_texts[2];
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        identity_text_begun(&standing[side]);
        // the link's first byte lies within the chain
        (void)mmgr_line_put_n(&standing[side].line, flow->text, (embed_word)(found.text - flow->text));
        (void)mmgr_line_put_n(&standing[side].line, platform_text_bytes(&sides->located[side]),
                              (embed_word)platform_text_size(&sides->located[side]));
        (void)mmgr_line_put_n(&standing[side].line, after.text, after.length);
        standing_texts[side] = platform_text_bytes(&standing[side]);
    }
    vendor_assembled(work->machine, standing_texts, 2ULL, &sides->codes);
    platform_text_ended(&standing[1]);
    platform_text_ended(&standing[0]);
    if ((sides->codes.count < 2ULL) ||
        (((const IdentityCode *)platform_array_at(&sides->codes, 0ULL))->count == 0ULL) ||
        (((const IdentityCode *)platform_array_at(&sides->codes, 1ULL))->count == 0ULL))
    {
        return "unassembled";
    }
    return EMBED_NULL;
}

// The lower witness. A pair whose puts queried nothing, neither form located at a link that carries the cases, goes at
// the links of a third form. That form is the first of the bridge's keys whose parameters name every parameter of both
// and that is at such a link. Both forms are in at each of its links, and the part answers both over the cases. The
// witness checks the two answers against each other. The first case apart closes the pair as two operations, and
// alike on every case leaves it open with its count of cases.
//
// The witness passes over a link of a shape read before. It passes over one whose writing reaches nothing the part
// answers, where both stand-ins answer as the chain did as it was. The part answers two forms that read nothing but the
// register they write at the first link left. 1 with the verdict where the part answered both at a link, 0 otherwise
int PairWork::witness_lower(const char *first, const char *second, PairVerdict *verdict)
{
    static thread_local WitnessForms t_forms;
    WitnessForms &forms = t_forms;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &forms, .bytes = EMBED_SIZEOF(forms), .val = 0);
    identity_text_begun(&forms.first_text);
    identity_text_begun(&forms.second_text);
    (void)marked(sass, first, &forms.first_names, &forms.first_text);
    (void)marked(sass, second, &forms.second_names, &forms.second_text);
    const char *const first_bytes = platform_text_bytes(&forms.first_text);
    const char *const second_bytes = platform_text_bytes(&forms.second_text);
    if ((first_bytes == EMBED_NULL) || (second_bytes == EMBED_NULL) || (first_bytes[0] == '\0') ||
        (second_bytes[0] == '\0'))
    {
        platform_text_ended(&forms.second_text);
        platform_text_ended(&forms.first_text);
        return 0;
    }
    // each form read against the other token by token, as a put reads a stand-in against its form. What the other
    // writes in place of each of its parameters, the other's operand or a literal
    forms.first_unified = form_unified(sass, first_bytes, second_bytes, &forms.first_bound, &forms.fixed);
    forms.second_unified = form_unified(sass, second_bytes, first_bytes, &forms.second_bound, &forms.fixed);
    const char *const names[2] = {first, second};
    unsigned int alike_cases = 0u;
    int answered = 0;
    int closed = 0;
    static thread_local FormNames t_third_names;
    static thread_local FormGroups t_group;
    static thread_local PairGiven t_given;
    static thread_local WitnessArguments t_unused;
    for (unsigned long long key_at = 0ULL; !closed && (key_at < key_count); key_at += 1ULL)
    {
        IdentityName third_name;
        (void)IDENTITY_SET(third_name, keys[key_at].text, keys[key_at].length);
        if (identity_same(third_name.text, first) || identity_same(third_name.text, second))
        {
            continue;
        }
        PlatformText third_text;
        identity_text_begun(&third_text);
        (void)marked(sass, third_name.text, &t_third_names, &third_text);
        const char *const third_bytes = platform_text_bytes(&third_text);
        // the third form's parameters, each given its own name
        t_given.count = 0u;
        for (unsigned int at = 0u; at < t_third_names.count; at += 1u)
        {
            const char *const name = t_third_names.name[at].text;
            pair_given_set(&t_given, name, name,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        const int arguable = (third_bytes != EMBED_NULL) && (third_bytes[0] != '\0') &&
                             arguments_of(&forms.first_names, forms.first_unified, &forms.first_bound,
                                          &forms.second_names, &t_given, &t_unused) &&
                             arguments_of(&forms.second_names, forms.second_unified, &forms.second_bound,
                                          &forms.first_names, &t_given, &t_unused);
        if (!arguable)
        {
            platform_text_ended(&third_text);
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &t_group, .bytes = EMBED_SIZEOF(t_group), .val = 0);
        PlatformArray found_links;
        platform_array_begun(&found_links, EMBED_SIZEOF(FoundLink), platform_place_g_program_owner,
                             PLATFORM_TIER_TEMPORARY);
        char drawn_for[CARRIER_TEXT_MAX * 3u];
        VerbaLinea drawn_line = mmgr_line_over(drawn_for, EMBED_SIZEOF(drawn_for));
        mmgr_line_put(&drawn_line, first);
        mmgr_line_ch(&drawn_line, ' ');
        mmgr_line_put(&drawn_line, second);
        mmgr_line_ch(&drawn_line, ' ');
        mmgr_line_put(&drawn_line, third_name.text);
        (void)mmgr_line_finish(&drawn_line);
        links_of(&carriers, seed, third_bytes, &t_group, drawn_for, &found_links);
        platform_text_ended(&third_text);
        PlatformText shapes;
        identity_text_begun(&shapes);
        int witnessed = 0;
        int stop = 0;
        for (unsigned long long found_at = 0ULL; !stop && !closed && (found_at < found_links.count); found_at += 1ULL)
        {
            const FoundLink *const found_link = (const FoundLink *)platform_array_at(&found_links, found_at);
            const CarrierChain *const flow = carrier_chain_of(&carriers, found_link->chain.text);
            if (flow == EMBED_NULL)
            {
                continue;
            }
            const char *const chain_text = flow->text;
            const embed_word chain_size = flow->length;
            const CarrierPiece found = found_group(found_link, 0u, chain_text);
            const long link_at = found_link->link_at;
            char link_address[CARRIER_TEXT_MAX];
            link_address_written(found_link->chain.text, link_at, link_address, EMBED_SIZEOF(link_address));
            const char *lower[2] = {"lower", EMBED_NULL};
            t_given.count = 0u;
            for (unsigned int marker = (unsigned int)'A'; marker < FORM_MARKERS; marker += 1u)
            {
                const unsigned int at_group = t_group.group[marker];
                const unsigned int parameter = marker - (unsigned int)'A';
                if ((at_group != 0u) && (parameter < t_third_names.count) && (at_group < FOUND_GROUPS))
                {
                    const CarrierPiece value = found_group(found_link, at_group, chain_text);
                    pair_given_set(&t_given, t_third_names.name[parameter].text, value.text, value.length);
                }
            }
            const unsigned int first_group = t_group.group[(unsigned int)'A'];
            const CarrierPiece written = ((first_group != 0u) && (first_group < FOUND_GROUPS))
                                             ? found_group(found_link, first_group, chain_text)
                                             : CarrierPiece{chain_text, 0u};
            const CarrierPiece written_register = register_of(written);
            const CarrierPiece after = {found.text + found.length,
                                        chain_size - (embed_word)(found.text + found.length - chain_text)};
            const char *verdict_choice = EMBED_NULL;
            if ((written_register.length == 0u) || !register_named_after(after, written_register))
            {
                verdict_choice = "unread";
            }
            else if (!carrier_form_carries(&flow->links, flow->cases_defined, found, link_at))
            {
                verdict_choice = "carrier_own";
            }
            else
            {
                PlatformText shape;
                identity_text_begun(&shape);
                read_shape(&flow->links, CarrierPiece{chain_text, chain_size}, flow->cases_defined, found, link_at,
                           &shape);
                verdict_choice = shape_added(&shapes, &shape) ? EMBED_NULL : "shape_read";
                platform_text_ended(&shape);
            }
            if (verdict_choice != EMBED_NULL)
            {
                lower[1] = verdict_choice;
                chosen(lower, 2u, link_address);
                continue;
            }
            if (!witnessed && (s_query_log != EMBED_NULL))
            {
                VerbaLinea *const line = query_log_line(s_query_log);
                mmgr_line_put(line, "witness ");
                mmgr_line_put(line, first);
                mmgr_line_put(line, " ");
                mmgr_line_put(line, second);
                mmgr_line_put(line, " ");
                mmgr_line_put(line, third_name.text);
                mmgr_line_ch(line, '\n');
            }
            witnessed = 1;
            WitnessSides sides;
            identity_text_begun(&sides.located[0]);
            identity_text_begun(&sides.located[1]);
            platform_array_begun(&sides.codes, EMBED_SIZEOF(IdentityCode), platform_place_g_program_owner,
                                 PLATFORM_TIER_TEMPORARY);
            const char *refusal = witness_written(this, &forms, names, flow, found, after, &t_given, &sides);
            const char *const first_text = platform_text_bytes(&sides.located[0]);
            const char *const second_text = platform_text_bytes(&sides.located[1]);
            // a stand-in a lesson of the overseer blocks answers as blocked, and neither goes to the part
            char overseen[160];
            const char *const chain_name = found_link->chain.text;
            if ((refusal == EMBED_NULL) && (overseer_blocks(first_text, chain_name, overseen, EMBED_SIZEOF(overseen)) ||
                                            overseer_blocks(second_text, chain_name, overseen, EMBED_SIZEOF(overseen))))
            {
                refusal = "overseen";
            }
            // both put over the pair's cases at the carrier's registers. Where the part refuses one, it goes again and
            // declares every register. Both read the cases of the pair's question. One cell holds the two records and
            // then the answers of each, as many as the cases
            const embed_word sides_bytes = (2u * EMBED_SIZEOF(RunQuestion)) +
                                           (2u * (embed_word)t_question->cases * EMBED_SIZEOF(t_question->answered[0]));
            RunQuestion *const put_sides =
                (refusal == EMBED_NULL)
                    ? (RunQuestion *)platform_cell_cleared(1ULL, sides_bytes, platform_place_g_program_owner,
                                                           PLATFORM_TIER_TEMPORARY)
                    : EMBED_NULL;
            if ((refusal == EMBED_NULL) && (put_sides == EMBED_NULL))
            {
                refusal = "unassembled";
            }
            if (refusal != EMBED_NULL)
            {
                lower[1] = refusal;
                chosen(lower, 2u, link_address);
                witness_sides_ended(&sides);
                continue;
            }
            const int dangerous[2] = {form_dangerous(first_text), form_dangerous(second_text)};
            RunQuestion *sides_put[2] = {&put_sides[0], &put_sides[1]};
            // the answers start past the two records, which end on an 8-byte boundary
            static_assert((EMBED_SIZEOF(RunQuestion) % EMBED_SIZEOF(unsigned long long)) == 0u,
                          "RunQuestion: the answers after two records must start on an 8-byte boundary");
            unsigned long long *const sides_answered = (unsigned long long *)&put_sides[2];
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                const IdentityCode *const code = (const IdentityCode *)platform_array_at(&sides.codes, side);
                put_sides[side].code = (const unsigned char *)platform_array_at(code, 0ULL);
                put_sides[side].code_size = code->count;
                // each stand-in is its side's probe place, at the third form's link; a carrier's lines are far below
                // 2^32
                put_sides[side].place = (unsigned int)link_at;
                put_sides[side].registers = flow->registers;
                put_sides[side].cases = t_question->cases;
                put_sides[side].word = t_question->word;
                put_sides[side].answered = &sides_answered[side * t_question->cases];
            }
            queries += 2ULL;
            queries_carried(sides_put, dangerous, 2u);
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                if ((put_sides[side].outcome != RUN_ANSWERED) && (put_sides[side].registers != 255u))
                {
                    put_sides[side].registers = 255u;
                    queries += 1ULL;
                    queries_carried(&sides_put[side], &dangerous[side], 1u);
                }
            }
            if ((put_sides[0].outcome != RUN_ANSWERED) || (put_sides[1].outcome != RUN_ANSWERED))
            {
                // each side the part refused, or a carrier ended on, calls a conference of its own. A lesson it
                // teaches blocks the stand-in at the links after this one
                const char *const standings_of[2] = {first_text, second_text};
                for (unsigned int side = 0u; side < 2u; side += 1u)
                {
                    if ((put_sides[side].outcome != RUN_ANSWERED) && (put_sides[side].outcome != RUN_GATED))
                    {
                        char statement[CARRIER_TEXT_MAX * 6u];
                        VerbaLinea statement_line = mmgr_line_over(statement, EMBED_SIZEOF(statement));
                        mmgr_line_put(&statement_line, "the pair ");
                        mmgr_line_put(&statement_line, first);
                        mmgr_line_put(&statement_line, " ");
                        mmgr_line_put(&statement_line, second);
                        mmgr_line_put(&statement_line, " witnessed at the link ");
                        mmgr_line_put(&statement_line, link_address);
                        mmgr_line_put(&statement_line, " of ");
                        mmgr_line_put(&statement_line, third_name.text);
                        mmgr_line_put(&statement_line, ", ");
                        mmgr_line_put(&statement_line, names[side]);
                        mmgr_line_put(&statement_line, " located there");
                        (void)mmgr_line_finish(&statement_line);
                        (void)conferred(first, second, statement, standings_of[side], chain_name, sides.scratch[side],
                                        &put_sides[side], "", link_address);
                    }
                }
                lower[1] = "refused";
                chosen(lower, 2u, link_address);
                platform_cell_released(put_sides, platform_place_g_program_owner);
                witness_sides_ended(&sides);
                continue;
            }
            answered = 1;
            unsigned int place = 0u;
            while ((place < put_sides[0].cases) && (put_sides[0].answered[place] == put_sides[1].answered[place]))
            {
                place += 1u;
            }
            const HostCases *const expected = host_cases_of(&host, chain_name);
            if (place < put_sides[0].cases)
            {
                lower[1] = "apart";
                chosen(lower, 2u, link_address);
                VerbaLinea closing_line = mmgr_line_over(verdict->text, EMBED_SIZEOF(verdict->text));
                mmgr_line_put(&closing_line, "closed ");
                mmgr_line_put(&closing_line, link_address);
                mmgr_line_put(&closing_line, " ");
                case_text(t_places[place], &closing_line);
                mmgr_line_put(&closing_line, "->");
                mmgr_line_hex(&closing_line, put_sides[0].answered[place], 1u);
                mmgr_line_put(&closing_line, "/");
                mmgr_line_hex(&closing_line, put_sides[1].answered[place], 1u);
                (void)mmgr_line_finish(&closing_line);
                closed = 1;
            }
            else
            {
                // the link reaches what the part answers where a stand-in's answer leaves the host's for the chain as
                // it was at a case. A link whose writing reaches nothing answers alike whatever is there
                int reaches = 0;
                for (unsigned int at = 0u; (expected != EMBED_NULL) && (at < put_sides[0].cases); at += 1u)
                {
                    const char *const bracket = host_case(expected, t_places[at]);
                    reaches |= ((bracket_contains(bracket, put_sides[0].answered[at]) == 0) ||
                                (bracket_contains(bracket, put_sides[1].answered[at]) == 0))
                                   ? 1
                                   : 0;
                }
                lower[1] = reaches ? "alike" : "unread";
                chosen(lower, 2u, link_address);
                if (reaches)
                {
                    alike_cases += put_sides[0].cases;
                    // two forms that read nothing but the register they write answer the same at every link. The
                    // first link that reaches what the part answers, where the part answers both, answers the question
                    stop = (forms.first_names.count == 1u) && (forms.second_names.count == 1u);
                }
            }
            platform_cell_released(put_sides, platform_place_g_program_owner);
            witness_sides_ended(&sides);
        }
        platform_text_ended(&shapes);
        platform_array_ended(&found_links);
        if (witnessed)
        {
            break;
        }
    }
    platform_text_ended(&forms.second_text);
    platform_text_ended(&forms.first_text);
    if (closed)
    {
        return 1;
    }
    if (answered)
    {
        VerbaLinea open_line = mmgr_line_over(verdict->text, EMBED_SIZEOF(verdict->text));
        mmgr_line_put(&open_line, "open ");
        mmgr_line_decimal(&open_line, alike_cases, 1u);
        (void)mmgr_line_finish(&open_line);
    }
    return answered;
}
