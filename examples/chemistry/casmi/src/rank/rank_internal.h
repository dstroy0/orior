// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_internal.h: what the ranker's parts share. The spectra as the ranker stores them, the record machine's loaded
// programs, and the sweep that runs one over host records on the device
#ifndef CASMI_RANK_INTERNAL_H
#define CASMI_RANK_INTERNAL_H

#include "../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../includes/base/exact_types/integers/exact_record/exact_record.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "../mass/mass.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

// the ion modes, and the four fields of a mode's envelope
#define RANK_MODES 2u
#define RANK_ENVELOPE_FIELDS 4u
#define RANK_LOW_D 0u
#define RANK_LOW_N 1u
#define RANK_HIGH_D 2u
#define RANK_HIGH_N 3u

// 10^-16 Da in one dalton, the ion's unit
#define RANK_PER_DALTON 10000000000000000ULL

// a double's fields as IEEE 754 binary64 positions them, and the exponent of its integer mantissa. `x = m 2^(E -
// 1075)`, E the stored exponent, 1 for a subnormal. m is its fraction with the leading 1 where the stored E is above
// 0. A record stores E in RANK_EXPONENT_BITS bits
#define RANK_MANTISSA_BITS 52u
#define RANK_EXPONENT_MASK 0x7FFULL
#define RANK_UNIT_EXPONENT 1075u
#define RANK_EXPONENT_BITS 12u
#define RANK_SIGN_BIT 63u

// a mantissa's bits, the leading 1 above the 52 stored
#define RANK_MANTISSA_FIELD_BITS 53u

// the text columns the ranker reads
#define RANK_TEXTS 8u
#define RANK_LIBRARY 0u
#define RANK_MODE 1u
#define RANK_ADDUCT 2u
#define RANK_FORMULA 3u
#define RANK_KEY 4u
#define RANK_SMILES 5u
#define RANK_MOLECULE 6u
#define RANK_INSTRUMENT 7u

// the places of a molecule's list
#define RANK_LIST_MAX 25u

// an absent entry of a list of record numbers
#define RANK_ABSENT 0xFFFFFFFFu

// the max device bytes a piece of a sweep occupies: the records its lanes read, its index and the records it writes
#define RANK_SWEEP_BYTES (512ULL << 20u)

// The most lanes of a chunk of the match, and so the most reference peaks and spectra that it holds. A spectrum whose
// lanes pass it goes alone, in slices of the query's peaks. The cells of a chunk and of a sweep of RANK_SWEEP_BYTES fit
// the pool of the driver
#define RANK_CHUNK_LANES (1ULL << 22u)

// the files a set reads at max: the train file, and in test the test file after it
#define RANK_FILES 2u

// the outputs a loaded program lists at max
#define RANK_OUTPUTS_MAX 4u

// the values of a block of a double column: 2^27 of them, 1 GB, inside the bytes that one cell of the pool holds
#define RANK_BLOCK_SHIFT 27u
#define RANK_BLOCK_VALUES (1ULL << RANK_BLOCK_SHIFT)

// the blocks a double column holds at max, 2^33 values
#define RANK_BLOCKS_MAX 64u

// One double column as the files store it: each value's 64 bits, `values` of them, value v at bit v % RANK_BLOCK_VALUES
// of block v / RANK_BLOCK_VALUES. Row r's values go from row_start[r] up to row_start[r + 1], `rows` rows. The cells
// are on the persistent tier, at the bounds of the files' footers, `values_room` and `rows_room` + 1
typedef struct
{
    unsigned long long *block[RANK_BLOCKS_MAX];
    unsigned int blocks;
    unsigned long long values;
    unsigned long long values_room;
    unsigned long long *row_start;
    unsigned long long rows;
    unsigned long long rows_room;
} RankColumn;

// The distinct strings of one text column, `count` of them in the order of their first row. String s is the terminated
// text at bytes + offset[s]. It is offset[s + 1] - offset[s] - 1 bytes long. order holds the ids in the order of their
// bytes. The cells are on the persistent tier
typedef struct
{
    char *bytes;
    unsigned long long *offset;
    unsigned int *order;
    unsigned int count;
} RankStrings;

// value `at` of a double column, its stored 64 bits
static inline unsigned long long rank_value(const RankColumn *column, unsigned long long at)
{
    return column->block[at >> RANK_BLOCK_SHIFT][at & (RANK_BLOCK_VALUES - 1ULL)];
}

// The spectra of every file read. Each spectrum has its text ids, one a text column and RANK_ABSENT where the row has
// none. It has five double columns: the precursor, the m/z, the intensities, the collision energies in eV and the
// precursor's error in ppm. The last two are none or more a spectrum. Each text column's distinct strings over every
// row group of every file. The spectra of file f end at file_spectra[f]
typedef struct
{
    unsigned long long spectra;
    unsigned long long file_spectra[RANK_FILES];
    unsigned int *text[RANK_TEXTS];
    RankStrings strings[RANK_TEXTS];
    RankColumn precursor;
    RankColumn mz;
    RankColumn intensity;
    RankColumn energy;
    RankColumn error;
    unsigned int row_groups;
} RankSet;

// a program loaded on the record machine, its outputs, `output_count` of them, and its members' limbs
typedef struct
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
    unsigned int members;
    unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX];
    unsigned int outputs[RANK_OUTPUTS_MAX];
    unsigned int output_count;
    int loaded;
} RankMachine;

// one output's place in a loaded program's records
typedef struct
{
    unsigned int offset;
    unsigned int bits;
} RankField;

void rank_line_decimal(SimResults *results, const char *before, unsigned long long value);

void rank_line_end(SimResults *results);

void rank_error_line(SimResults *results, const char *what, const EngineError *error);

// The `files` parquet files at `paths` read into the set in order, every row group of each in order. The first pass
// reads each footer and bounds the cells, and the second fills them. 0 where a file or a row group did not read, or a
// file holds no spectrum, the reason printed
int rank_set_load(SimResults *results, const char *const *paths, unsigned int files, RankSet *out);

// string `id` of text column `text`, terminated
const char *rank_string(const RankSet *set, unsigned int text, unsigned int id);

// the bytes of string `id` of text column `text`, its terminator not counted
unsigned long long rank_string_length(const RankSet *set, unsigned int text, unsigned int id);

// a text's id in the set's strings of that column, RANK_ABSENT where the set holds no such string
unsigned int rank_string_find(const RankSet *set, unsigned int text, const char *wanted);

// A cell of `count` elements of `size` bytes, each byte 0, on the temporary tier where `ephemeral` is 1 and else on the
// persistent tier. EMBED_NULL where the pool cannot meet it, and rank_cells_refused then answers 1
void *rank_cell(unsigned long long count, unsigned long long size, int ephemeral);

// The max bytes of a list that grows by the device's verdicts and outlasts its stage. Each such list is a text of the
// platform on the movable tier, where a grown cell leaves no hole (platform.h)
#define RANK_LIST_BYTES (1ULL << 36u)

// 1 where the pool refused a cell of the ranker, the reason printed, and 0 where it refused none
int rank_cells_refused(SimResults *results);

// a cell of the ranker given back. Nothing goes back where the cell is EMBED_NULL
void rank_cell_released(void *cell);

// a built program loaded with `members` members of the limbs given; 0 where it errored, the error printed
int rank_machine_load(SimResults *results, const char *name, ExactRecordProgram *program, const unsigned int *outputs,
                      unsigned int output_count, unsigned int members, const unsigned int *limbs, RankMachine *machine);

void rank_machine_release(RankMachine *machine);

RankField rank_output(const RankMachine *machine, unsigned int output);

// A device cell of `bytes` on the temporary tier where *buffer is EMBED_NULL, its bytes in *room. A cell that is there
// already does not grow: 1 where it holds `bytes`, and 0 where it holds fewer. 0 also where the pool cannot meet the
// take. The caller takes each cell at its bound once and gives its cells back newest first
int rank_device_taken(void **buffer, embed_word *room, embed_word bytes);

// The program run on the device over `lanes` lanes, a piece of lanes at a time. Each member's `bodies` records go from
// host memory, the index where it is not EMBED_NULL, and the records come back to `out`. 0 where a copy or the run
// errored
int rank_sweep(SimResults *results, const char *name, const RankMachine *machine, const unsigned int *const *members,
               const unsigned long long *bodies, const unsigned int *index, unsigned long long lanes, unsigned int *out,
               unsigned long long *microseconds);

// The match's cells on the device, each taken once at its bound for the stage. The envelopes, a query's peaks, a
// chunk's reference peaks and its spectra's first lanes, first peaks and peak counts. Its lanes' index, records,
// order and retained records. rank_match_close gives them back newest first
typedef struct
{
    unsigned int *envelope;
    unsigned int *query;
    unsigned int *reference;
    unsigned long long *lane_first;
    unsigned int *atom_first;
    unsigned int *peaks;
    unsigned int *index;
    unsigned int *out;
    unsigned int *order;
    unsigned int *matched;
    embed_word envelope_room;
    embed_word query_room;
    embed_word reference_room;
    embed_word lane_first_room;
    embed_word atom_first_room;
    embed_word peaks_room;
    embed_word index_room;
    embed_word out_room;
    embed_word order_room;
    embed_word matched_room;
} RankMatchDevice;

// One chunk of the match: `query_peaks` of the query's peaks from its peak `query_first`, against each of the chunk's
// spectra in turn. Spectrum s's lanes go from lane_first[s] up to lane_first[s + 1]. The chunk's query peak q meets its
// peak p at lane lane_first[s] + q peaks[s] + p. Its peaks start at atom_first[s] in reference_atoms. `matched` is
// the program's output that is 1 where a lane's weight is above 0
typedef struct
{
    const RankMachine *machine;
    RankField matched;
    const unsigned int *reference_atoms;
    unsigned long long reference_peaks;
    const unsigned long long *lane_first;
    const unsigned int *atom_first;
    const unsigned int *peaks;
    embed_word spectra;
    unsigned long long query_first;
    unsigned long long query_peaks;
    unsigned long long envelopes;
    unsigned int mode;
    unsigned long long lanes;
} RankMatchChunk;

// the envelopes' records copied to the device once; 0 where a copy failed
int rank_match_open(RankMatchDevice *device, const unsigned int *envelope, embed_word envelope_limbs);

void rank_match_close(RankMatchDevice *device);

// Every cell of the match taken at its bound, before the first query. `query_peaks_max` the most peaks of a query and
// RANK_CHUNK_LANES the most lanes, reference peaks and spectra of a chunk. 0 where the pool of the device cannot meet a
// cell
int rank_match_sized(RankMatchDevice *device, unsigned long long query_peaks_max, unsigned int peak_limbs,
                     unsigned int out_limbs);

// a query's peak records copied to the device, the query member of every chunk until the next. 0 where they pass the
// cell's bound or the copy failed
int rank_match_query(RankMatchDevice *device, const unsigned int *atoms, embed_word limbs);

// The chunk run on the device: its index built there, the program run over every lane. Only the retained lanes'
// numbers and records brought back, least lane first, *matched_count of them. The caller's cells hold
// RANK_CHUNK_LANES lanes and records. 0 where a chunk passes a bound, or a copy, a run or a cell failed
int rank_match_chunk(SimResults *results, RankMatchDevice *device, const RankMatchChunk *chunk,
                     unsigned int *matched_lanes, unsigned int *matched_records, unsigned long long *matched_count,
                     unsigned long long *microseconds);

// a field of a record read as two's complement into an exact integer
void rank_field_read(const unsigned int *record, RankField field, OriorExactInteger *value);

// the sign of a field: -1, 0 or 1
int rank_field_sign(const unsigned int *record, RankField field);

// an exact integer written into a record's field, two's complement
void rank_field_put(unsigned int *record, unsigned int offset, unsigned int bits, const OriorExactInteger *value);

// a value below 2^bits written into a record's field that contains 0
void rank_put_unsigned(unsigned int *record, unsigned int offset, unsigned int bits, unsigned long long value);

// `bits` bits of `limbs` from bit 0 or'ed into a record at `offset`, the field there 0
void rank_bits_copy(unsigned int *record, unsigned int offset, const unsigned int *limbs, unsigned int bits);
unsigned int rank_bits(const OriorExactInteger *value);

void rank_exact_of(unsigned long long value, OriorExactInteger *out);

// a signed value as an exact integer
void rank_exact_signed(long long value, OriorExactInteger *out);

// the order of two record numbers, for memor.sort
int rank_number_order(const void *left, const void *right);

// A double's 64 stored bits as its mantissa m and exponent E, x = m 2^(E - 1075); a zero is m = 0 at E = 1075, over 1
void rank_double(unsigned long long stored, unsigned long long *mantissa, unsigned int *exponent);

// a double's denominator 2^(1075 - E), 1075 - E known below 2^two_bits
unsigned int rank_denominator_steps(ExactRecordProgram *program, unsigned int exponent, unsigned int two_bits);

// the envelope's fields, their offsets and widths in its record
typedef struct
{
    unsigned int offset[RANK_ENVELOPE_FIELDS];
    unsigned int bits[RANK_ENVELOPE_FIELDS];
    unsigned int limbs;
} RankEnvelopeLayout;

// the envelope's four fields as fields of a program
void rank_envelope_fields(ExactRecordProgram *program, const RankEnvelopeLayout *envelope, unsigned int *fields);

// groups of record numbers: group g contains entry[first[g] .. first[g] + count[g])
typedef struct
{
    const unsigned long long *first;
    const unsigned long long *count;
    const unsigned int *entry;
    unsigned long long group_count;
} RankGroups;

// Sums each group's records on the device, three to a lane, pass after pass, until each group is one record. Every
// group takes every pass, and zero records fill a short lane. Every sum ends in one layout. A pass positions its lanes'
// records as three planes, lane l's three records record l of each: the sweep reads them with no index. `summed` is the
// caller's empty text on the movable tier. It takes group g's sum at record g, then a zero record
int rank_group_sum(SimResults *results, const char *name, RankField value, unsigned int value_limbs,
                   const unsigned int *records, unsigned long long record_count, const RankGroups *groups,
                   PlatformText *summed, RankField *summed_field, unsigned int *summed_limbs,
                   unsigned long long *microseconds);

// the value order program: COMPARE(v_a, v_b), one field read from two records
int rank_value_order_position(SimResults *results, RankField value, unsigned int limbs, RankMachine *machine);

// What the sift reads of the run. That is the set, the reserved queries, their modes and adducts, and the train's
// formulas. It also reads the window stage's verdicts, the envelopes, and the bounds that arrange the programs
typedef struct
{
    const RankSet *set;
    const unsigned int *query;
    unsigned long long query_count;
    const unsigned int *mode;
    const unsigned int *query_adduct;
    const CasmiAdduct *adduct;
    unsigned int adduct_count;
    const CasmiFormula *formula;
    unsigned long long formula_count;
    const unsigned int *formula_text_of_structure;
    const unsigned int *formula_of_structure;
    const unsigned int *inside;
    const unsigned long long *inside_first;
    const unsigned long long *inside_count;
    const unsigned int *envelope_records;
    const RankEnvelopeLayout *envelope_layout;
    const unsigned int *intensity_floor;
    unsigned int two_bits;
    unsigned int shift_bits;
    const unsigned char *reference;
    int overlap;
    struct RankGraphLists *lists;
} RankSiftRun;

// the bytes of one written SMILES, its '\0' among them
#define RANK_GRAPH_SMILES_BYTES 4096u

// the most candidates of one query from all of its neighbors, and the most entries of one molecule's pool
#define RANK_GRAPH_POOL_MAX 4096u

// What the graph stage gives back to the ranker. It is EMBED_NULL in RankSiftRun where the run does not take it. It
// holds each query's candidates of at most one edit, each of its list. Their SMILES go into `smiles`, each ended by
// '\0', on the movable tier. Candidate c of query q starts at byte offset[(q * RANK_GRAPH_POOL_MAX) + c], and query q
// has count[q]. The caller takes the two cells at the run's count of queries and begins the text
typedef struct RankGraphLists
{
    PlatformText *smiles;
    unsigned long long *offset;
    unsigned int *count;
} RankGraphLists;

// What the graph stage reads of one query and its neighbor. That is the neighbor's SMILES, each element's mass in the
// order of the sift's table, and the ion's charge. It also reads the query's peaks as ranges of the ion's atoms, and 1
// in peak_lit where a peak is lit. It also reads the query's neutral mass range. Each end of a range is a mass of
// `mass_limbs` limbs, two's complement, the lowest limb first. The caller's room of RANK_GRAPH_HOST_MASSES masses,
// where the stage does its sums on the host
#define RANK_GRAPH_HOST_MASSES 8u

typedef struct
{
    const char *smiles;
    unsigned int smiles_length;
    const long long *element_mass;
    long long charge;
    const unsigned int *peak_low;
    const unsigned int *peak_high;
    const unsigned char *peak_lit;
    unsigned int peaks;
    const unsigned int *mass_low;
    const unsigned int *mass_high;
    unsigned int mass_limbs;
    unsigned int *mass_room;
} RankGraphNeighbor;

// What the graph stage found for one query: the neighbors whose SMILES did not read and those whose fragments
// passed their bound. The fragments, the query peaks that stay and that move, and the candidates. 1 in
// `candidates_full` where they passed their bound, and 1 in `answer_read` where the answer read. The answer's place
// from 1, 0 where no candidate is the answer.
//
// The answer's neighbor, RANK_ABSENT where none, and its place from 1 among that neighbor's candidates. The
// candidates of that neighbor ahead of it of as many votes. The least count of edits whose formulas reach the
// answer's from some neighbor's, 0 to RANK_GRAPH_REACH_NONE. The candidates of two
// edits, and 1 in `answer_paired` where the answer is one of them. The time of the edits and the close
typedef struct
{
    unsigned int unread;
    unsigned int full;
    unsigned long long fragments;
    unsigned int stayed_peaks;
    unsigned int moved_peaks;
    unsigned int candidates;
    unsigned int candidates_full;
    unsigned int answer_read;
    unsigned int answer_place;
    unsigned int answer_neighbor;
    unsigned int answer_inside;
    unsigned int answer_tied;
    unsigned int answer_reach;
    unsigned int paired;
    unsigned int answer_paired;
    unsigned int answer_weighted[4];
    unsigned int canon_refused;
    unsigned int weight_past;
    unsigned long long edit_microseconds;
    unsigned long long close_microseconds;
} RankGraphFound;

// the most atoms of one structure
#define RANK_GRAPH_ATOMS 256u

// the reach of an answer whose formula no count of edits to 2 reaches
#define RANK_GRAPH_REACH_NONE 3u

// What the cut gives back for one neighbor. The caller puts its query's number, the same for each neighbor of one
// query, and the neighbors of one query are next to each other. The cut puts 1 in `read` where its SMILES read and 1
// in `full` where its fragments passed their bound. Then its fragments, and the query peaks that a fragment explains
// stayed and moved. Then each atom's votes from the peaks, and its votes from the decoys, all of them summed. Then the
// pairs of edits whose sum of differences is inside the range of Δ, `pairs` of them, the best by score
#define RANK_GRAPH_PAIRS 64u

// Two edits of a neighbor. Each edit has its number in the edit table and its site, an atom or a bond of the
// neighbor's graph. The pair has the sum of the two sites' scores, each site's votes times the decoys less its decoy
// votes
typedef struct
{
    unsigned char edit[2];
    unsigned short site[2];
    int score;
} RankGraphPair;

// The bits of the query's peaks that a neighbor's fragments explain, as an ion or as a loss, a bit a peak. There are
// at most RANK_GRAPH_PEAK_BITS peaks. `peaks_past` is 1 where the query has more, and the bits then hold none of them.
// Each measure of the cut over the explained peaks: `cut_sum` sums it and `cut_peaks` counts the peaks that it takes
#define RANK_GRAPH_PEAK_BITS 4096u
#define RANK_GRAPH_PEAK_WORDS (RANK_GRAPH_PEAK_BITS / 32u)

// The measures of the cut of each explained peak. RANK_GRAPH_CUT_LEAST: the least energy in kJ/mol of the bonds cut to
// explain it, over each peak. RANK_GRAPH_CUT_FEWEST: the fewest bonds cut to explain it, over each peak.
// RANK_GRAPH_CUT_PER_BOND: of the cuts of the fewest bonds, the least energy over the count of bonds, times
// RANK_GRAPH_CUT_SCALE. It goes over each peak of one bond or more. RANK_GRAPH_CUT_ONE: the least energy of one bond
// cut, over each peak that one bond explains and none fewer
#define RANK_GRAPH_CUT_LEAST 0u
#define RANK_GRAPH_CUT_FEWEST 1u
#define RANK_GRAPH_CUT_PER_BOND 2u
#define RANK_GRAPH_CUT_ONE 3u
#define RANK_GRAPH_CUT_MEASURES 4u
// a cut breaks 1 to 4 bonds, and 12 divides by each of them
#define RANK_GRAPH_CUT_SCALE 12u

// The bonds of a neighbor's graph that the voted record holds. `single_bonds` has a bit a bond. The bit is 1 where one
// bond of that number explains a peak and no cut of fewer bonds does. `bond_energy` has each bond's energy in kJ/mol
#define RANK_GRAPH_VOTED_BONDS 320u
#define RANK_GRAPH_VOTED_BOND_WORDS (RANK_GRAPH_VOTED_BONDS / 32u)

// The place of an explained peak's nearest fit in its bin, a byte a peak in `peak_offset`. The distance from the bin's
// center is in steps, RANK_GRAPH_OFFSET_SLOTS of them a half width, from bit 1. Bit 0 is 1 where the fit is below the
// center. RANK_GRAPH_OFFSET_NONE marks a peak of no fit
#define RANK_GRAPH_OFFSET_SLOTS 127u
#define RANK_GRAPH_OFFSET_NONE 0xFFFFFFFFu

typedef struct
{
    unsigned int query;
    unsigned int read;
    unsigned int full;
    unsigned int stayed_peaks;
    unsigned int moved_peaks;
    unsigned int pairs;
    unsigned int peaks_past;
    unsigned int cut_peaks[RANK_GRAPH_CUT_MEASURES];
    unsigned int unused;
    unsigned long long cut_sum[RANK_GRAPH_CUT_MEASURES];
    unsigned long long fragments;
    unsigned int votes[RANK_GRAPH_ATOMS];
    unsigned int decoy[RANK_GRAPH_ATOMS];
    unsigned int peak_bits[RANK_GRAPH_PEAK_WORDS];
    unsigned int single_bonds[RANK_GRAPH_VOTED_BOND_WORDS];
    unsigned short bond_energy[RANK_GRAPH_VOTED_BONDS];
    unsigned char peak_offset[RANK_GRAPH_PEAK_BITS];
    RankGraphPair pair[RANK_GRAPH_PAIRS];
} RankGraphVoted;

// The cut of every neighbor on the device, `jobs` of them. Neighbor j is neighbor[j], and its query's peaks and mass
// range are those of its record. Each neighbor's fragments, two steps deep, give its atoms' votes into voted[j], and
// then its best pairs of edits. The time adds into *microseconds, and that of the pairs into *pair_microseconds as
// well. 0 where a cell or the device failed
int rank_graph_cut(SimResults *results, const RankGraphNeighbor *neighbor, RankGraphVoted *voted, unsigned int jobs,
                   unsigned long long *microseconds, unsigned long long *pair_microseconds);

// A query's list of candidates opened empty
void rank_graph_opened(void);

// A8 on one neighbor of the query, the neighbors in their order. It reads its graph and the site's votes that the cut
// gave in `voted`. The candidates that the table's edits make go in the query's list. Each count adds into `found`. 1
// always
int rank_graph_candidates(const RankGraphNeighbor *neighbor, const RankGraphVoted *voted, RankGraphFound *found);

// The query's list closed: its candidates in order and each graph once. The place of the answer where `answer` is
// not EMBED_NULL. The answer is the count of candidates. They stay until the next open
unsigned int rank_graph_closed(const RankGraphNeighbor *query, const char *answer, unsigned int answer_length,
                               RankGraphFound *found);

// The SMILES of the candidate at `place` from 0 into `bytes`, its length into *length. 0 where it did not fit
int rank_graph_candidate_smiles(unsigned int place, char *bytes, unsigned int *length);

// the count of edits of the candidate at `place` from 0, 0 to 2
unsigned int rank_graph_candidate_edits(unsigned int place);

// 1 where two kept candidates tie in the order before the place made: one class of edits, as many neighbors and as
// many orbit makings
int rank_graph_candidates_tied(unsigned int one_place, unsigned int other_place);

// The change from a neighbor to the answer is the answer's count less the neighbor's. It comes first for each element
// of the formula with the hydrogens, then for each count of the graph's shape. The shape counts the atoms by element
// and hydrogens, the aromatic atoms, and the bonds by order. It counts the atoms by element and degree, the cycle rank,
// and the bonds by pair of elements and order. The neighbor's place, and the queries of the change
#define RANK_GRAPH_CHANGE_WORDS 1468u

typedef struct
{
    int count[RANK_GRAPH_CHANGE_WORDS];
    unsigned int neighbor;
    unsigned int queries;
} RankGraphChange;

// The answer of the last close against the nearest neighbor of its query. This is the least formula change, then the
// least shape change, each summed over the absolute counts. 0 where the answer did not read or no neighbor read
int rank_graph_change_read(RankGraphChange *change);

// a change written into `line`: each element's signed count, then '|', then each shape count that is not 0
void rank_graph_change_put(VerbaLinea *line, const RankGraphChange *change);

// The moves that keep each atom's valence, a bit each. M1 moves a bond from one atom to another, and M2 moves a
// hydrogen over a double bond. M3 trades a double bond for a ring bond, M4 bonds two atoms, and M5 breaks a single
// bond. M6 puts another element at an atom
#define RANK_GRAPH_MOVE_KINDS 6u

// The invariants that the last read change holds between the answer and its nearest neighbor, where the two share a
// formula. They are degrees, Zagreb sums, distances, eccentricities, distance degrees, shortest cycles, and blocks.
// They are also the polynomials of the adjacency and the Laplacian, spanning trees, the Kirchhoff index, and the
// polynomial of the bond orders. They are also element distances, the color refinement, the polynomial of the
// signless Laplacian, the canonical certificate, and the searches past their bound
#define RANK_GRAPH_INVARIANTS 17u

// the name of invariant `invariant`, below RANK_GRAPH_INVARIANTS
const char *rank_graph_invariant_name(unsigned int invariant);

// Bit k of `*differing` for each invariant k that differs between the answer and its nearest neighbor. Into `*round`
// goes the color refinement's first round that tells them apart, 0 where none does. 0 where the two do not share a
// formula or no answer read
int rank_graph_invariants_compared(unsigned int *differing, unsigned int *round);

// the time of the run's invariants into microseconds[0] to [3]: the tables, the polynomials, the color round and the
// canonical certificates
void rank_graph_invariant_microseconds_read(unsigned long long *microseconds);

// over the run, the second moves of two that pass the sift, and their time in the test against the answer
void rank_graph_two_tests_read(unsigned long long *tested, unsigned long long *microseconds);

// The search of two moves of M1 and M2 from each neighbor of the last close. The first move is at the least atom of
// its orbit and inside the bound of what one move changes. Bit 2 a + b where a first move of kind a and a second of
// kind b make the answer. A kind is 0 for M1 and 1 for M2. The result is 0 where none do. The first moves that passed
// the bound into *opened
unsigned int rank_graph_two_moves_reached(unsigned long long *opened);

// The moves that make the answer of the last close from one of its query's neighbors in one step, bit k for move
// M(k + 1). The search builds only a move whose change of formula and shape is the answer's change from that neighbor
unsigned int rank_graph_moves_reached(void);

// A molecule's pool: the structures of its lists, each graph once. A structure in the matching list comes from the
// ranker. A candidate comes from the graph stage of one of the molecule's queries, at its place in that query's list
void rank_graph_pool_opened(void);

// The SMILES put in the pool, from the matching list where `matched` is 1. The answer is its entry, or the entry of
// the same graph put before it. RANK_ABSENT where the SMILES did not read or the pool is full. The text stays where it
// lies until the pool opens again
unsigned int rank_graph_pool_put(const char *smiles, unsigned int length, int matched, unsigned int place);

// the entry of the same graph as the SMILES, RANK_ABSENT where the pool has none or the SMILES did not read
unsigned int rank_graph_pool_found(const char *smiles, unsigned int length);

// The pool's entries from the graph stage into `order`, the most queries first, then the best place, then the first
// put. The answer is their count
unsigned int rank_graph_pool_ranked(unsigned int *order);

// an entry's SMILES and its length
const char *rank_graph_pool_smiles(unsigned int entry, unsigned int *length);

// The sift and the pick on the reserved queries, each line printed. Where `overlap` is not 0, the overlap of each
// query with each reference spectrum in place of the sift and the pick. 0 where a cell, a program or a sweep failed
int rank_sift(SimResults *results, const RankSiftRun *run);

#endif
