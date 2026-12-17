// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_codec.h: the engine's context coder of a lattice of ints, lossless, on the host. Two paths code a lattice. The
// tower path codes the coefficients of the engine's tower (tower_host_lift_by), coarse floor first. The plane path
// predicts each sample from the samples coded before it and codes the residual. Both code each value with an adaptive
// binary range coder in contexts of the values coded around it.
//
// The code links no libc: each buffer is the caller's. The crystal's file head is includes/file_defs/kcr/kcr.h, and
// this coder writes no head of its own
#ifndef KCR_CODEC_H
#define KCR_CODEC_H

#include "../tower/tower.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The adaptive binary range coder. A probability is two estimates of the chance of a 0, in 1/65536, one fast and
    // one slow, and the coder reads their mean. `seen` counts the decisions that the probability took, to a cap. Each
    // estimate moves by 1/(seen + 2) until that is slower than its own rate. Thus a new context learns from its first
    // decisions.
    //
    // Each estimate stays from 1 to 65535. It starts at 32768. A step moves it by less than its whole gap to 0 or to
    // 65536. It moves by the gap's floor over 2 or more, or by the gap shifted right by the rate. `seen` stops at 128.
    // Thus 16 bits hold each estimate and 8 bits the count. The coder reads the tables at each decision. At this size
    // they take half the cache
    typedef struct
    {
        unsigned short fast;
        unsigned short slow;
        unsigned char seen;
    } KcrProb;

#define KCR_ROLE_ENCODE 0u
#define KCR_ROLE_DECODE 1u

    typedef struct
    {
        unsigned int role;
        unsigned long long low;
        unsigned int range;
        unsigned int code;
        unsigned char cache;
        unsigned long long cache_size;
        unsigned char *bytes;
        unsigned long long capacity;
        unsigned long long at;
        int overflow;
        // 1 until the encode puts its first byte, which is always 0 and which the stream does not hold
        int lead;
    } KcrRange;

    // An encode writes into `bytes`, and a decode reads from them. An encode past `capacity` sets `overflow` and
    // writes no byte past it. A decode reads 0 for each byte past `capacity`
    void kcr_range_start(KcrRange *range, unsigned int role, unsigned char *bytes, unsigned long long capacity);

    // The bytes written. An encode must finish before a decode reads its bytes. The encode ends on the value of the
    // range with the most low zero bits. The bytes stop before the zero bytes at its end, since a decode reads 0 there
    unsigned long long kcr_range_finish(KcrRange *range);

    // each of `count` probabilities at its start, even odds
    void kcr_probs_reset(KcrProb *probs, unsigned long long count);

    // One binary decision by `prob`, which both roles adapt alike. An encode codes `bit`, and a decode ignores it. The
    // answer is the bit
    unsigned int kcr_range_bit(KcrRange *range, KcrProb *prob, unsigned int bit);

    // one binary decision at even odds, which no model learns
    unsigned int kcr_range_even(KcrRange *range, unsigned int bit);

    // The coder of a run of signa, each ENGINE_SIGNUM_BYTES. Each signum codes as the one before it, as a new one at
    // even odds, or as a signum that came before. The last takes its distance back among the distinct signa. A seal's
    // nodes repeat where the samples repeat, and the code then holds each distinct signum once.
    //
    // The bytes of the code of `count` signa at `signa` into `bytes`, which hold `capacity`. The answer is the bytes
    // that the code takes, or ~0 where the pool refuses the cells of the search. A code past `capacity` writes no byte
    // past it, and the answer then passes `capacity`
    unsigned long long kcr_signa_encode(const unsigned char *signa, unsigned long long count, unsigned char *bytes,
                                        unsigned long long capacity);

    // the most bytes that the code of `count` signa takes
    unsigned long long kcr_signa_bound(unsigned long long count);

    // `count` signa into `signa` from the `length` bytes of their code. 1, or 0 where the code names a signum that no
    // signum before it gave, or the pool refuses a cell
    int kcr_signa_decode(const unsigned char *bytes, unsigned long long length, unsigned char *signa,
                         unsigned long long count);

    // The coder of a run of bytes (kcr_bytes.c): the matches of deflate's matcher, coded in adaptive contexts by the
    // range coder. The answer is the bytes of the code of the `count` bytes at `in` into `out`, which holds
    // `capacity`. It is ~0 where the pool refuses a cell. A code past `capacity` writes no byte past it, and the answer
    // then passes `capacity`
    unsigned long long kcr_bytes_encode(const unsigned char *in, unsigned long long count, unsigned char *out,
                                        unsigned long long capacity);

    // the most bytes that the code of `count` bytes takes
    unsigned long long kcr_bytes_bound(unsigned long long count);

    // `count` bytes into `out` from the `length` bytes of their code. 1, or 0 where a match reaches before the first
    // byte or past the last, or the pool refuses a cell
    int kcr_bytes_decode(const unsigned char *code, unsigned long long length, unsigned char *out,
                         unsigned long long count);

// The context coder's model. A class is a floor class and a subband orientation on the tower path, and an activity
// class on the plane path. A bucket is the quantized magnitude of the values coded around the one coded
#define KCR_LEVEL_CLASSES 5u
#define KCR_ORIENTS 8u
#define KCR_CLASSES (KCR_LEVEL_CLASSES * KCR_ORIENTS)
#define KCR_BUCKETS 32u
#define KCR_TOKENS 34u
#define KCR_SIGN_CONTEXTS 9u

// The second and third token models, and the mixer that weighs the three models. The second reads a bucket of its own
// with a sign; the third reads the bit lengths of the two nearest values, west and north
#define KCR_SECOND_CONTEXTS (KCR_BUCKETS * 3u)
#define KCR_LENGTH_CAP 12u
#define KCR_THIRD_CONTEXTS (KCR_LENGTH_CAP * KCR_LENGTH_CAP)
#define KCR_MIX_INPUTS 4u
#define KCR_STRETCH_SIZE 4096u

    typedef struct
    {
        KcrProb token[KCR_CLASSES][KCR_BUCKETS][KCR_TOKENS];
        KcrProb second[KCR_SECOND_CONTEXTS][KCR_TOKENS];
        KcrProb third[KCR_THIRD_CONTEXTS][KCR_TOKENS];
        int weight[KCR_CLASSES][KCR_TOKENS][KCR_MIX_INPUTS];
        KcrProb mantissa[KCR_CLASSES][KCR_TOKENS][3];
        KcrProb sign[KCR_CLASSES][KCR_SIGN_CONTEXTS];
        short stretch[KCR_STRETCH_SIZE];
        unsigned int mix;
    } KcrModel;

// the bit lengths of a parent that the walk tells apart. The last one takes every length past it
#define KCR_PARENT_LENGTHS 16u

    // The contexts of one value: the first token model's class and bucket, the second and third models' contexts, and
    // the sign's. `parent` is the bit length of the coefficient's parent on the floor above, capped, and 0 where it has
    // none. The coder reads no parent. A count over the walk weighs it as a context before a model takes it
    typedef struct
    {
        unsigned int class_at;
        unsigned int bucket;
        unsigned int second;
        unsigned int third;
        unsigned int sign;
        unsigned int parent;
    } KcrContexts;

    // Sets each probability and weight to its start. With `mix` 0 the first model alone codes each token decision:
    // about 1.6 times the speed, for about 0.3% more bytes on the frame differences measured
    void kcr_model_reset(KcrModel *model, unsigned int mix);

    // What the context reads besides the coefficients' own neighbors. `previous`, where not 0, is the lattice coded
    // before this one, of the same extent, and its coefficient at the same index joins the context
    typedef struct
    {
        const int *previous;
    } KcrContextSource;

    // Codes the lifted lattice `values` of `extent`, lifted over `floors` floors, through `range` with `model`. An
    // encode reads the values, and a decode writes them. The coarse floors go first, and each subband in raster order
    void kcr_context_code(const unsigned long long extent[4], unsigned int floors, int *values,
                          const KcrContextSource *source, KcrModel *model, KcrRange *range);

    // One value of the walk: its index in the lattice and its contexts. A decoding visit writes values[at] before it
    // returns, since the contexts of the values after it read that value
    typedef void (*KcrContextVisit)(void *user, int *values, unsigned long long at, const KcrContexts *contexts);

    // Visits each value of the lifted lattice `values` of `extent` in the order and the contexts of kcr_context_code,
    // which codes through this walk. Thus a bound counted over the contexts of the walk is a bound over kcr's own
    // contexts, and it cannot drift from them
    void kcr_context_walk(const unsigned long long extent[4], unsigned int floors, int *values,
                          const KcrContextSource *source, KcrContextVisit visit, void *user);

    // One subband of one floor of the walk. `level` is the floor, 1 the finest. The root takes the count of floors
    // plus 1. `parent_ok` is 1 where the band reads a parent on the floor above
    typedef struct
    {
        unsigned long long origin[4];
        unsigned long long size[4];
        int parent_ok;
        unsigned long long parent_origin[4];
        unsigned long long parent_size[4];
        unsigned int class_at;
        unsigned int level;
    } KcrBand;

    // The bands of the walk in its order, the root first, then each floor's subbands, coarse floor first. Writes at
    // most `capacity` bands into `bands`, and gives back the count of the whole walk. A call with capacity 0 counts
    // them
    unsigned int kcr_context_bands(const unsigned long long extent[4], unsigned int floors, KcrBand *bands,
                                   unsigned int capacity);

    // the values of one band
    unsigned long long kcr_band_lanes(const KcrBand *band);

    // Codes one band of the lattice `values` of `extent` through `range` with `model`, as kcr_context_code codes it.
    // A band reads its own values and its parent band's values. A band on the same floor reads none of these
    void kcr_context_band_code(const unsigned long long extent[4], const KcrBand *band, int *values,
                               const KcrContextSource *source, KcrModel *model, KcrRange *range);

    // Visits each value of one band as kcr_context_band_code codes it: in its order and in its contexts
    void kcr_context_band_walk(const unsigned long long extent[4], const KcrBand *band, int *values,
                               const KcrContextSource *source, KcrContextVisit visit, void *user);
    // The cells of the class `class_at` from `from` into `into`: its tokens, weights, mantissas and signs. No other
    // class reads these cells
    void kcr_model_class_taken(KcrModel *into, const KcrModel *from, unsigned int class_at);

    // the cells that every class reads, the second and the third models, from `from` into `into`
    void kcr_model_shared_taken(KcrModel *into, const KcrModel *from);

// The plane path's predictors. The weighted predictor weighs the subpredictors, each by the inverse square of its
// recent error at the coded neighbors
#define KCR_PREDICT_NONE 0u
#define KCR_PREDICT_MED 1u
#define KCR_PREDICT_MEAN 2u
#define KCR_PREDICT_GRADIENT 3u
#define KCR_PREDICT_WEIGHTED 4u
// JPEG XL's self-correcting predictor, its 4 subpredictors corrected by the signed errors around each sample. The
// algorithm and its lossless16 constants are libjxl's (lib/jxl/modular/encoding/context_predict.h, BSD license),
// written again here in exact integers
#define KCR_PREDICT_SELF_CORRECTING 5u
#define KCR_SC_PREDICTORS 4u
// The subpredictors: none, MED, mean and gradient, then west, north, and the mean of north and north-east
#define KCR_SUBPREDICTORS 7u
// The temporal subpredictors read a reference plane, the plane before as the decoder has it. They are the mean of its
// 3 x 3 around the sample, that mean and MED averaged, its sample, and its sample and MED averaged. The mean carries a
// ninth of the reference's noise
#define KCR_TEMPORAL_SUBPREDICTORS 4u
#define KCR_ALL_SUBPREDICTORS (KCR_SUBPREDICTORS + KCR_TEMPORAL_SUBPREDICTORS)

// What the bucket reads. VALUES reads the values of the neighbors. RESIDUALS reads their residuals, the errors that the
// predictor made there. ERROR reads the weighted predictor's expected error: the errors of its subpredictors,
// averaged by the same weights
#define KCR_CONTEXT_VALUES 0u
#define KCR_CONTEXT_RESIDUALS 1u
#define KCR_CONTEXT_ERROR 2u
// the largest of the self-correcting predictor's signed errors at W, N, NW and NE, as JPEG XL's first property
#define KCR_CONTEXT_MAX_ERROR 3u

// The scratch of a plane of `width_`: two rows of residuals and two rows of the error of each subpredictor. The
// self-correcting predictor adds two rows of its signed errors and two rows of each of its subpredictors' errors
#define KCR_PLANE_SCRATCH(width_)                                                                                    \
    ((2ULL * (1ULL + KCR_ALL_SUBPREDICTORS) * (unsigned long long)(width_)) +                                            \
     (2ULL * (1ULL + KCR_SC_PREDICTORS) * ((unsigned long long)(width_) + 2ULL)))

    typedef struct
    {
        unsigned long long width;
        unsigned long long height;
        unsigned int predictor;
        unsigned int context;
        // where not 0, a plane of the same extent that the decoder already has, whose magnitude at each sample joins
        // that sample's bucket. The residuals of the plane before suit it: the decode of this plane then needs that one
        const int *previous;
        int *scratch;
        // how many subpredictors the weighted predictor weighs, from the first; 0, or a count past them, is all
        unsigned int subpredictors;
        // where not 0, each residual that the plane codes, at its sample's index: the `previous` of the next plane
        int *residuals;
        // where not 0, the plane before, as the decoder has it: the temporal subpredictors read it
        const int *reference;
    } KcrPlane;

// A sample of a plane stays inside this. Then each prediction, residual and gradient of the plane path fits an int
#define KCR_PLANE_LIMIT (1 << 28)

    // Codes the plane `values` through `range` with `model`. An encode reads the values, and a decode writes them.
    // Returns 1, or 0 where a sample is outside KCR_PLANE_LIMIT: a sample to encode, or a sample that a decode reads
    // from a damaged stream. The code then stops at that sample
    int kcr_plane_code(const KcrPlane *plane, int *values, KcrModel *model, KcrRange *range);

#ifdef __cplusplus
}
#endif

#endif
