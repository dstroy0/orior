// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_sound.cpp
 * @brief The digest heard against its own nonce, at two scales, with a spectrum and a wav file.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A histogram throws away the order in which its inputs arrive. H35 tests the arrangement of
 *       the holes across the value axis in all 4.29 billion linear directions, and finds nothing.
 *       But the value axis is not the only axis, and it is not the axis that the miner walks. **No
 *       histogram can look along the nonce axis.**
 * @note Nonce is time. The digest is the waveform. That makes this an audio problem.
 * @note The script examples/sound/1_represent/vocalization_scale.py carries the lesson. A choice of
 *       representation decides an answer, and can be wrong by four orders of magnitude. At 8 kHz
 *       per sample, the animals and the people interleave. At one symbol every 10 ms, they separate
 *       without overlap. The sample-scale statistic reads inside a single call, and never sees the
 *       arrangement of calls.
 * @note Thus two scales, the same as there. The sample scale is one digest, one symbol. The envelope
 *       scale is the root mean square over a block of nonces, spread back over a byte. It is the
 *       same envelope, applied to this signal without modification.
 * @note And a different transform. A Walsh test is linear over GF(2), and sees dyadic structure. A
 *       Fourier spectrum is linear over the integers, and sees periodic structure. The two are blind
 *       to different things. A Walsh test cannot see a comb.
 * @note Two controls, because one fails in only one direction. A splitmix64 chain must come out
 *       white. A signal with a period deliberately written into it must come out with that period
 *       visible. A spectrum tool that reports flat for everything is broken, and only the second
 *       control can catch that.
 * @warning The wav files are the purpose, and not a decoration. See the corpus audit posit in
 *          evidence/proofs/posits. A read of the output finds problems. A statistic that leaves its
 *          range does not. A spectrum plot is a statistic. To listen is to read the
 *          output.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/file_defs/qry/writer/qry_member.h"
#include "../../includes/platform/platform.h"
#include "bench_load_limit.h"
#include "bench_seed.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

namespace
{

/** @brief The padding word the standard appends after the message. */
const embed_u32 PADDING_LEAD_WORD = 0x80000000u;

/** @brief Length of a block header in bits. */
const embed_u32 HEADER_LENGTH_BITS = 0x00000280u;

/** @brief Length of a digest in bits. */
const embed_u32 DIGEST_LENGTH_BITS = 0x00000100u;

/** @brief Samples per second the wav files claim, chosen to match the vocalization corpora. */
const embed_u32 SAMPLE_RATE = 8000u;

/** @brief Where silence sits in an unsigned byte sample, as anchor_sift's envelope has it. */
const int MIDPOINT = 128;

/** @brief Which function fills the signal. */
enum Source
{
    SOURCE_SHA256D,  /**< The real thing. */
    SOURCE_SPLITMIX, /**< A good pseudorandom function, which must come out white. */
    SOURCE_COMB      /**< A deliberate period, which must come out with a peak. */
};

/** @brief The midstate and header tail for the hash of a nonce. */
struct Job
{
    Sha256State midstate;
    embed_u32 merkle_root_tail;
    embed_u32 ntime;
    embed_u32 nbits;
};

/**
 * @brief Reverses the byte order of a word.
 *
 * @param[in] value Word to reverse.
 * @return          The reversed word.
 */
embed_u32 reverse_word_bytes(embed_u32 value)
{
    return ((value & 0x000000ffu) << 24) | ((value & 0x0000ff00u) << 8) | ((value & 0x00ff0000u) >> 8) |
           ((value & 0xff000000u) >> 24);
}

/**
 * @brief Advances a splitmix64 state and returns its output.
 *
 * @param[in,out] state Generator state [BORROWS].
 * @return              Sixty-four output bits.
 */
embed_u64 splitmix64(embed_u64 *state)
{
    *state += 0x9e3779b97f4a7c15ULL;
    embed_u64 mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}

/**
 * @brief One sample of the signal: a byte read off the digest of one nonce.
 *
 * @param[in] job    Midstate and header tail [BORROWS].
 * @param[in] source Which function to evaluate.
 * @param[in] nonce  The nonce: the time index.
 * @return           One unsigned byte sample.
 * @note The function takes the last digest byte, and not the first. The protocol reads a digest
 *       little-endian, and a share threshold looks at the leading bits. A read of the other end keeps
 *       the signal away from the part of the digest that the threshold examines.
 */
void digest_for_nonce(const Job &job, Source source, embed_u32 nonce, unsigned char *digest)
{
    if (source == SOURCE_SPLITMIX)
    {
        embed_u64 state = (embed_u64)nonce;
        for (unsigned half = 0u; half < 4u; half += 1u)
        {
            const embed_u64 drawn = splitmix64(&state);
            for (unsigned byte = 0u; byte < 8u; byte += 1u)
            {
                digest[(half * 8u) + byte] = (unsigned char)(drawn >> (56u - (byte * 8u)));
            }
        }
        return;
    }

    if (source == SOURCE_COMB)
    {
        // Pseudorandom with a period written into it, faintly, and into one byte only. If the
        // spectrum cannot find this, it cannot find anything, and a flat reading on the real signal
        // would mean nothing. The period in one byte of thirty-two also grades the unit sweep. With a
        // fixed byte, a run will miss it thirty-one times out of thirty-two.
        embed_u64 state = (embed_u64)nonce;
        for (unsigned half = 0u; half < 4u; half += 1u)
        {
            const embed_u64 drawn = splitmix64(&state);
            for (unsigned byte = 0u; byte < 8u; byte += 1u)
            {
                digest[(half * 8u) + byte] = (unsigned char)(drawn >> (56u - (byte * 8u)));
            }
        }
        const double period = 137.0;
        const double wave = 6.0 * arith_sin(2.0 * 3.14159265358979 * (double)nonce / period);
        int mixed = (int)digest[19] + (int)wave;
        mixed = (mixed < 0) ? 0 : ((mixed > 255) ? 255 : mixed);
        digest[19] = (unsigned char)mixed;
        return;
    }

    embed_u32 message_block[SHA256_BLOCK_WORDS];
    Sha256State first_pass = job.midstate;

    message_block[0] = job.merkle_root_tail;
    message_block[1] = job.ntime;
    message_block[2] = job.nbits;
    message_block[3] = reverse_word_bytes(nonce);
    message_block[4] = PADDING_LEAD_WORD;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        message_block[slot] = 0u;
    }
    message_block[15] = HEADER_LENGTH_BITS;
    sha256_block_compress(&first_pass, message_block);

    Sha256State second_pass;
    sha256_state_init(&second_pass);
    for (unsigned slot = 0u; slot < SHA256_STATE_WORDS; slot += 1u)
    {
        message_block[slot] = first_pass.word[slot];
    }
    message_block[8] = PADDING_LEAD_WORD;
    for (unsigned slot = 9u; slot < 15u; slot += 1u)
    {
        message_block[slot] = 0u;
    }
    message_block[15] = DIGEST_LENGTH_BITS;
    sha256_block_compress(&second_pass, message_block);

    for (unsigned word = 0u; word < SHA256_STATE_WORDS; word += 1u)
    {
        digest[(word * 4u) + 0u] = (unsigned char)(second_pass.word[word] >> 24);
        digest[(word * 4u) + 1u] = (unsigned char)(second_pass.word[word] >> 16);
        digest[(word * 4u) + 2u] = (unsigned char)(second_pass.word[word] >> 8);
        digest[(word * 4u) + 3u] = (unsigned char)second_pass.word[word];
    }
}

/**
 * @brief Root mean square deviation from the midpoint per block, spread back over a byte.
 *
 * @param[in]  samples Sample-scale signal [BORROWS].
 * @param[in]  count   Samples of the signal.
 * @param[in]  block   Samples per envelope symbol.
 * @param[out] out     The envelope, room for `count / block` symbols [BORROWS].
 * @return             The symbols of the envelope, 0 where the signal is shorter than a block.
 * @note This is the envelope of the anchor sift sound representation, transcribed and not
 *       rewritten. It includes the spread over the range that the signal actually uses. Without the
 *       spread, a quiet signal falls into a few levels, and meets a loud one that does not.
 */
embed_word envelope(const unsigned char *samples, embed_word count, embed_word block, unsigned char *out)
{
    embed_word made = 0u;
    if (count < block)
    {
        return made;
    }

    for (embed_word start = 0u; (start + block) <= count; start += block)
    {
        double total = 0.0;
        for (embed_word at = start; at < (start + block); at += 1u)
        {
            const double offset = (double)samples[at] - (double)MIDPOINT;
            total += offset * offset;
        }
        out[made] = (unsigned char)(int)arith_root(total / (double)block);
        made += 1u;
    }

    unsigned char low = 255u;
    unsigned char high = 0u;
    for (embed_word at = 0u; at < made; at += 1u)
    {
        low = (out[at] < low) ? out[at] : low;
        high = (out[at] > high) ? out[at] : high;
    }
    if (high <= low)
    {
        return made;
    }
    for (embed_word at = 0u; at < made; at += 1u)
    {
        out[at] = (unsigned char)(1 + (int)(254.0 * ((double)out[at] - (double)low) / ((double)high - (double)low)));
    }
    return made;
}

/**
 * @brief Transforms a real signal in place, radix two, decimation in time.
 *
 * @param[in,out] real      Real parts, `length` of them [BORROWS].
 * @param[in,out] imaginary Imaginary parts, the same length [BORROWS].
 * @param[in]     length    The parts, a power of two.
 * @note Written out, and not pulled in. The only alternatives on this machine would drag a
 *       dependency into a tree that has none, and the transform is forty lines. The bench checks it
 *       against a signal with a known answer, and does not trust it.
 */
void fourier_transform(double *real, double *imaginary, embed_word length)
{
    for (embed_word index = 1u, position = 0u; index < length; index += 1u)
    {
        embed_word bit = length >> 1;
        for (; (position & bit) != 0u; bit >>= 1)
        {
            position ^= bit;
        }
        position ^= bit;
        if (index < position)
        {
            const double swap_real = real[index];
            const double swap_imaginary = imaginary[index];
            real[index] = real[position];
            imaginary[index] = imaginary[position];
            real[position] = swap_real;
            imaginary[position] = swap_imaginary;
        }
    }

    for (embed_word span = 2u; span <= length; span <<= 1)
    {
        const double angle = -2.0 * 3.14159265358979323846 / (double)span;
        const double step_real = arith_cos(angle);
        const double step_imaginary = arith_sin(angle);

        for (embed_word base = 0u; base < length; base += span)
        {
            double turn_real = 1.0;
            double turn_imaginary = 0.0;

            for (embed_word at = 0u; at < (span / 2u); at += 1u)
            {
                const double upper_real =
                    real[base + at + (span / 2u)] * turn_real - imaginary[base + at + (span / 2u)] * turn_imaginary;
                const double upper_imaginary =
                    real[base + at + (span / 2u)] * turn_imaginary + imaginary[base + at + (span / 2u)] * turn_real;
                real[base + at + (span / 2u)] = real[base + at] - upper_real;
                imaginary[base + at + (span / 2u)] = imaginary[base + at] - upper_imaginary;
                real[base + at] += upper_real;
                imaginary[base + at] += upper_imaginary;

                const double next_real = turn_real * step_real - turn_imaginary * step_imaginary;
                turn_imaginary = turn_real * step_imaginary + turn_imaginary * step_real;
                turn_real = next_real;
            }
        }
    }
}

/** @brief What a spectrum reading reports back. */
struct Peak
{
    double height;      /**< Largest bin, in multiples of the mean power. */
    embed_word bin;     /**< Which bin it sat in. */
    double period;      /**< The period that bin matches, in samples. */
    embed_word counted; /**< How many bins the search examined. */
};

/**
 * @brief Reads the power spectrum of a byte signal and returns its largest peak.
 *
 * @param[in]  samples   The signal [BORROWS].
 * @param[in]  count     Samples of the signal.
 * @param[out] real      Room for `count` real parts, which the transform writes [BORROWS].
 * @param[out] imaginary Room for `count` imaginary parts, which the transform writes [BORROWS].
 * @return               The largest peak, relative to the mean power.
 * @note The function centers the signal first. Thus bin zero carries no weight, and cannot look like
 *       structure. For a white signal, every other bin has an exponential distribution about the mean
 *       power. Thus the largest of n of them sits near ln(n) times the mean. The height reads against
 *       that reference, and not against a threshold that anybody picked.
 */
Peak spectrum_peak(const unsigned char *samples, embed_word count, double *real, double *imaginary)
{
    embed_word length = 1u;
    while ((length * 2u) <= count)
    {
        length *= 2u;
    }

    EMBED_CALL(memor.set, MemoriaCfg, .dst = imaginary, .bytes = length * EMBED_SIZEOF(double), .val = 0);

    double mean = 0.0;
    for (embed_word at = 0u; at < length; at += 1u)
    {
        mean += (double)samples[at];
    }
    mean /= (double)length;

    for (embed_word at = 0u; at < length; at += 1u)
    {
        real[at] = (double)samples[at] - mean;
    }

    fourier_transform(real, imaginary, length);

    // Only the first half is independent, and bin zero is zero by construction after the center step.
    const embed_word usable = length / 2u;
    double total = 0.0;
    for (embed_word bin = 1u; bin < usable; bin += 1u)
    {
        total += (real[bin] * real[bin]) + (imaginary[bin] * imaginary[bin]);
    }
    const double average = total / (double)(usable - 1u);

    Peak peak = {0.0, 0u, 0.0, usable - 1u};
    for (embed_word bin = 1u; bin < usable; bin += 1u)
    {
        const double power = ((real[bin] * real[bin]) + (imaginary[bin] * imaginary[bin])) / average;
        if (power > peak.height)
        {
            peak.height = power;
            peak.bin = bin;
        }
    }
    peak.period = (peak.bin > 0u) ? ((double)length / (double)peak.bin) : 0.0;
    return peak;
}

/** @brief The bytes of a wav header: the RIFF and format chunks, and the head of the data chunk. */
#define BENCH_WAV_HEAD_BYTES 44ULL

/**
 * @brief Writes an eight-bit unsigned mono wav file through the run's writer.
 *
 * @param[in] path    Where to write [BORROWS].
 * @param[in] samples The signal [BORROWS].
 * @param[in] count   Samples of the signal.
 * @param[in] rate    Samples per second to claim.
 * @return            Nonzero on success.
 */
int write_wav(const char *path, const unsigned char *samples, embed_word count, embed_u32 rate)
{
    const embed_u32 data_bytes = (embed_u32)count;
    const embed_u32 riff_bytes = 36u + data_bytes;
    const embed_u32 format_bytes = 16u;
    const embed_u16 format_tag = 1u;
    const embed_u16 channels = 1u;
    const embed_u32 byte_rate = rate;
    const embed_u16 block_align = 1u;
    const embed_u16 bits = 8u;

    // The file goes in one cell of the temporary tier, at the count of its bytes, as krep_file_begun takes a k-file.
    // The cell has one more byte for the terminator of the line. The run's writer then takes the file whole
    const unsigned long long bytes = BENCH_WAV_HEAD_BYTES + count;
    char *const file =
        (char *)platform_cell_taken(bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (file == nullptr)
    {
        return 0;
    }
    // each field in the order of the format, its bytes in the order of this machine, little end first
    VerbaLinea wave = mmgr_line_over(file, (embed_word)(bytes + 1ULL));
    (void)mmgr_line_put_n(&wave, "RIFF", 4u);
    (void)mmgr_line_put_n(&wave, (const char *)&riff_bytes, 4u);
    (void)mmgr_line_put_n(&wave, "WAVEfmt ", 8u);
    (void)mmgr_line_put_n(&wave, (const char *)&format_bytes, 4u);
    (void)mmgr_line_put_n(&wave, (const char *)&format_tag, 2u);
    (void)mmgr_line_put_n(&wave, (const char *)&channels, 2u);
    (void)mmgr_line_put_n(&wave, (const char *)&rate, 4u);
    (void)mmgr_line_put_n(&wave, (const char *)&byte_rate, 4u);
    (void)mmgr_line_put_n(&wave, (const char *)&block_align, 2u);
    (void)mmgr_line_put_n(&wave, (const char *)&bits, 2u);
    (void)mmgr_line_put_n(&wave, "data", 4u);
    (void)mmgr_line_put_n(&wave, (const char *)&data_bytes, 4u);
    (void)mmgr_line_put_n(&wave, (const char *)samples, count);
    const int written =
        (mmgr_line_ok(&wave) != 0) && (wave.at == bytes) && (qry_member_written(path, file, wave.at) != 0ULL);
    platform_cell_released(file, platform_place_g_program_owner);
    return written;
}

/** @brief Names a source, for a printed report. */
const char *source_name(Source source)
{
    return (source == SOURCE_SHA256D)
               ? "SHA256d"
               : ((source == SOURCE_SPLITMIX) ? "splitmix64 control" : "comb control, period 137");
}

} // namespace

/** @brief The pool of the program: room for the tracks, the envelope and the transform of 2^22 samples, and more. */
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

int program_main(int argc, char **argv)
{
    bench_lower_priority();

    const unsigned length_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 22u;
    const embed_word length = (embed_word)1u << length_bits;

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The digest heard against its own nonce\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Every statistic in this workbook is a histogram, and a histogram throws away\n");
    mmgr_line_put(platform_line_out(),
                  "  the order its inputs arrived in. The arrangement work in H35 walked the value\n");
    mmgr_line_put(platform_line_out(),
                  "  axis in all 4.29 billion linear directions. The nonce axis is a different axis\n");
    mmgr_line_put(platform_line_out(),
                  "  and it is the one the miner walks, and nothing here has ever looked along it,\n");
    mmgr_line_put(platform_line_out(), "  because no histogram can.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Nonce is time and the digest is the waveform. One sample is the last byte of\n");
    mmgr_line_put(platform_line_out(), "  one digest, which is the end of the digest the protocol reads as least\n");
    mmgr_line_put(platform_line_out(), "  significant and the part nothing else here has examined.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Two scales, after vocalization_scale.py, where reading at the wrong one was\n");
    mmgr_line_put(platform_line_out(),
                  "  wrong by four orders of magnitude. And a Fourier spectrum, which sees periodic\n");
    mmgr_line_put(platform_line_out(), "  structure where every Walsh test run here sees only dyadic.\n");
    mmgr_line_put(platform_line_out(), "\n  Samples: 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(length_bits), 1u);
    mmgr_line_put(platform_line_out(), " nonces from zero.\n");

    const embed_u8 header[BITCOIN_HEADER_BYTES] = {
        0x01, 0x00, 0x00, 0x00, 0x81, 0xcd, 0x02, 0xab, 0x7e, 0x56, 0x9e, 0x8b, 0xcd, 0x93, 0x17, 0xe2,
        0xfe, 0x99, 0xf2, 0xde, 0x44, 0xd4, 0x9a, 0xb2, 0xb8, 0x85, 0x1b, 0xa4, 0xa3, 0x08, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xe3, 0x20, 0xb6, 0xc2, 0xff, 0xfc, 0x8d, 0x75, 0x04, 0x23, 0xdb, 0x8b,
        0x1e, 0xb9, 0x42, 0xae, 0x71, 0x0e, 0x95, 0x1e, 0xd7, 0x97, 0xf7, 0xaf, 0xfc, 0x88, 0x92, 0xb0,
        0xf1, 0xfc, 0x12, 0x2b, 0xc7, 0xf5, 0xd7, 0x4d, 0xf2, 0xb9, 0x44, 0x1a, 0x42, 0xa1, 0x46, 0x95};

    Job job;
    sha256_header_midstate(&job.midstate, header);
    job.merkle_root_tail = ((embed_u32)header[64] << 24) | ((embed_u32)header[65] << 16) |
                           ((embed_u32)header[66] << 8) | (embed_u32)header[67];
    job.ntime = ((embed_u32)header[68] << 24) | ((embed_u32)header[69] << 16) | ((embed_u32)header[70] << 8) |
                (embed_u32)header[71];
    job.nbits = ((embed_u32)header[72] << 24) | ((embed_u32)header[73] << 16) | ((embed_u32)header[74] << 8) |
                (embed_u32)header[75];

    const Source sources[3] = {SOURCE_SHA256D, SOURCE_SPLITMIX, SOURCE_COMB};

    // Nothing here stays fixed where a sweep could cover it. The unit runs over all thirty-two digest
    // bytes, and the scale over a geometric ladder. A grid of two block sizes lets a period of 137
    // fall straight between its rungs. The comb reads 63,427 times the mean power at sample scale,
    // and 12.3 against an expected 12.5 at envelope 80: the same signal, reported as absent. Scale
    // and unit stay free until the answer is final.
    const embed_word ladder[12] = {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 1024u, 4096u, 16384u};

    mmgr_line_put(platform_line_out(),
                  "\n  Sweeping the unit over all 32 digest bytes and the scale over 12 blocks,\n");
    mmgr_line_put(platform_line_out(),
                  "  which is 384 readings per signal instead of the 3 a fixed grid would give.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "signal", 28u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "byte", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "block", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "largest peak", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "expected", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "period", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------------", 28u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    // The track of each digest byte, `length` samples each, one after another. Then the envelope of a track and the
    // parts of its transform. Each cell is on the temporary tier, and the program gives it back before it returns
    unsigned char *const tracks =
        (unsigned char *)platform_cell_taken(32ULL * length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const shaped_room =
        (unsigned char *)platform_cell_taken(length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    double *const real = (double *)platform_cell_taken(length * EMBED_SIZEOF(double), platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    double *const imaginary = (double *)platform_cell_taken(length * EMBED_SIZEOF(double),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((tracks == nullptr) || (shaped_room == nullptr) || (real == nullptr) || (imaginary == nullptr))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "bench_sound: the pool cannot meet the tracks of 2^");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(length_bits), 1u);
            mmgr_line_put(&error_line, " samples\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }

    for (unsigned which = 0u; which < 3u; which += 1u)
    {
        const Source source = sources[which];

        // All thirty-two bytes come from one hash. Thus a sweep of the unit costs memory, and not work.
        for (embed_word at = 0u; at < length; at += 1u)
        {
            unsigned char digest[32];
            digest_for_nonce(job, source, (embed_u32)at, digest);
            for (unsigned byte = 0u; byte < 32u; byte += 1u)
            {
                tracks[(byte * length) + at] = digest[byte];
            }
        }

        double best_height = 0.0;
        unsigned best_byte = 0u;
        embed_word best_block = 0u;
        double best_period = 0.0;
        double bins_examined = 0.0;

        for (unsigned byte = 0u; byte < 32u; byte += 1u)
        {
            for (unsigned rung = 0u; rung < 12u; rung += 1u)
            {
                const unsigned char *const track = &tracks[byte * length];
                const unsigned char *const shaped = (ladder[rung] == 1u) ? track : shaped_room;
                const embed_word shaped_count =
                    (ladder[rung] == 1u) ? length : envelope(track, length, ladder[rung], shaped_room);
                if (shaped_count < 256u)
                {
                    continue;
                }
                const Peak peak = spectrum_peak(shaped, shaped_count, real, imaginary);
                bins_examined += (double)peak.counted;
                if (peak.height > best_height)
                {
                    best_height = peak.height;
                    best_byte = byte;
                    best_block = ladder[rung];
                    best_period = peak.period;
                }
            }
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), source_name(source), 28u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(best_byte), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(best_block), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(best_height), 3u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(arith_log(bins_examined)), 3u, 12u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(best_period), 1u, 12u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");

        // Five seconds of the byte that the sweep settles on. Thus anyone can listen to the report.
        const embed_word heard = (embed_word)SAMPLE_RATE * 5u;
        if (length >= heard)
        {
            // The bench runs from the root of the tree. Thus the wav files go to build/bench, and not to
            // the root.
            (void)platform_folders_made("build/bench", 0777u);
            char path[64];
            {
                VerbaLinea text_line = mmgr_line_over(path, EMBED_SIZEOF(path));
                mmgr_line_put(&text_line, "build/bench/sound_");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(which), 1u);
                mmgr_line_put(&text_line, ".wav");
                (void)mmgr_line_finish(&text_line);
            }
            if (write_wav(path, &tracks[best_byte * length], heard, SAMPLE_RATE) == 0)
            {
                mmgr_line_put(platform_line_out(), "  could not write ");
                mmgr_line_put(platform_line_out(), path);
                mmgr_line_put(platform_line_out(), "\n");
            }
        }
    }
    platform_cell_released(imaginary, platform_place_g_program_owner);
    platform_cell_released(real, platform_place_g_program_owner);
    platform_cell_released(shaped_room, platform_place_g_program_owner);
    platform_cell_released(tracks, platform_place_g_program_owner);

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Reading it\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  For a white signal every spectral bin is exponentially distributed about the\n");
    mmgr_line_put(platform_line_out(),
                  "  mean power, so the largest of n bins sits near ln(n) times the mean. That is\n");
    mmgr_line_put(platform_line_out(), "  the expected column, and it is derived instead of chosen.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The comb control must show a peak at period 137 and a height far above the\n");
    mmgr_line_put(platform_line_out(),
                  "  expected column. If it does not, the spectrum cannot find a period that was\n");
    mmgr_line_put(platform_line_out(),
                  "  deliberately written in, and a flat reading on SHA256d would mean nothing at\n");
    mmgr_line_put(platform_line_out(), "  all. That control is the whole reason the other two rows are readable.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The splitmix row is the other direction: it must come out near the expected\n");
    mmgr_line_put(platform_line_out(),
                  "  column, because a tool that reports a peak for everything is as useless as one\n");
    mmgr_line_put(platform_line_out(), "  that reports none.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  In build/bench, sound_0.wav is SHA256d, sound_1.wav the pseudorandom control, and\n");
    mmgr_line_put(platform_line_out(),
                  "  sound_2.wav the comb. The third should be audibly different from the first two.\n");
    return 0;
}
