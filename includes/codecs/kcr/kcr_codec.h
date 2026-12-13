// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_codec.h: the context coder of a lattice of ints, lossless, on the host. Two paths code a lattice. The tower path
// lifts it by the engine's 5/3 tower (tower.cu, on the host here) and codes the coefficients coarse floor first. The
// plane path predicts each sample from the samples coded before it and codes the residual. Both code each value with
// an adaptive binary range coder in contexts of the values coded around it.
//
// The code links no libc: each buffer is the caller's. The crystal's file head is includes/file_defs/kcr/kcr.h, and
// this coder writes no head of its own
#ifndef KCR_CODEC_H
#define KCR_CODEC_H

#ifdef __cplusplus
extern "C"
{
#endif

#define KCR_FLOORS_MAX 65u

    // One floor of the tower: the extents of the region that the floor lifts, in t, z, y and x
    typedef struct
    {
        unsigned long long extent[4];
    } KcrFloor;

    typedef struct
    {
        unsigned long long extent[4];
        unsigned long long stride[4];
        unsigned int count;
        KcrFloor floor[KCR_FLOORS_MAX];
        // where not 0, the lifting steps of the wavelet in their order, in place of the 5/3; kcr_tower_plan sets 0
        const struct KcrLiftStep *steps;
        unsigned int step_count;
    } KcrTower;

// One lifting step, as the engine's TowerLiftingStep. The band `target` (0 the lows, 1 the highs) moves by
// sign * floor((rounding + the sum of weight * other[at + offset]) / 2^shift). An index past either end of the other
// band reads that end. The inverse runs the steps last first, each with its sign turned
#define KCR_LIFT_TAPS_MAX 8u
    typedef struct KcrLiftStep
    {
        unsigned int target;
        int sign;
        unsigned int taps;
        int offset[KCR_LIFT_TAPS_MAX];
        int weight[KCR_LIFT_TAPS_MAX];
        long long rounding;
        unsigned int shift;
    } KcrLiftStep;

#define KCR_RULESET_53 0u
#define KCR_RULESET_97M 1u
#define KCR_RULESET_137 2u
#define KCR_RULESETS 3u

    // The floors of a lattice, as tower_floors in tower.cu plans them: each floor halves every extent, rounded up,
    // until every extent is 1
    void kcr_tower_plan(const unsigned long long extent[4], KcrTower *tower);

// A coefficient of the tower stays inside this, as ENGINE_COEFFICIENT_LIMIT holds the engine's
#define KCR_COEFFICIENT_LIMIT (1LL << 30)

    // The lift and the lower of tower_run.cu, on the host, to the same coefficients. `line` is room for two lines of
    // the longest extent. The lift returns 1, or 0 where a coefficient reaches KCR_COEFFICIENT_LIMIT, as the engine's
    // lift errors there; the values are then partly lifted, and no crystal
    int kcr_tower_lift(const KcrTower *tower, int *values, int *line);
    void kcr_tower_lower(const KcrTower *tower, int *values, int *line);

    // Caps the tower at `floors` floors, the finest first; a cap past its floors leaves it as it is. A noisy lattice
    // can code shorter on fewer floors. The lift, the lower and the context code all read the cap
    void kcr_tower_limit(KcrTower *tower, unsigned int floors);

    // Gives the tower the wavelet `which`. KCR_RULESET_97M predicts by four taps 9, 9, -1 and -1 over 16 and updates
    // as the 5/3. KCR_RULESET_137 also updates by four taps over 32. KCR_RULESET_53, or a number past them, is the
    // built-in 5/3. A decoder gives its tower the same wavelet before it lowers
    void kcr_tower_ruleset(KcrTower *tower, unsigned int which);

    // The axes that a floor of `extent` splits, as bits: t 1, z 2, y 4 and x 8. An axis of 2 or more splits
    unsigned int kcr_tower_split(const unsigned long long extent[4]);

    // Where the subband `high` of a floor of `extent` lies in the lifted lattice. `high` names the axes on which the
    // subband is the high half, a part of `split`. The context code and a count of the coefficients by subband read
    // the subbands by this one placement
    void kcr_tower_subband(const unsigned long long extent[4], unsigned int split, unsigned int high,
                           unsigned long long origin[4], unsigned long long size[4]);

    // The adaptive binary range coder. A probability is two estimates of the chance of a 0, in 1/65536, one fast and
    // one slow, and the coder reads their mean. `seen` counts the decisions that the probability took, to a cap. Each
    // estimate moves by 1/(seen + 2) until that is slower than its own rate. Thus a new context learns from its first
    // decisions
    typedef struct
    {
        unsigned int fast;
        unsigned int slow;
        unsigned int seen;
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
    } KcrRange;

    // An encode writes into `bytes`, and a decode reads from them. An encode past `capacity` sets `overflow` and
    // writes no byte past it
    void kcr_range_start(KcrRange *range, unsigned int role, unsigned char *bytes, unsigned long long capacity);

    // The bytes written. An encode must finish before a decode reads its bytes
    unsigned long long kcr_range_finish(KcrRange *range);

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

    // The contexts of one value: the first token model's class and bucket, the second and third models' contexts, and
    // the sign's
    typedef struct
    {
        unsigned int class_at;
        unsigned int bucket;
        unsigned int second;
        unsigned int third;
        unsigned int sign;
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

    // Codes the lifted lattice `values` of `tower` through `range` with `model`. An encode reads the values, and a
    // decode writes them. The coarse floors go first, and each subband goes in raster order
    void kcr_context_code(const KcrTower *tower, int *values, const KcrContextSource *source, KcrModel *model,
                          KcrRange *range);

    // One value of the walk: its index in the lattice and its contexts. A decoding visit writes values[at] before it
    // returns, since the contexts of the values after it read that value
    typedef void (*KcrContextVisit)(void *user, int *values, unsigned long long at, const KcrContexts *contexts);

    // Visits each value of the lifted lattice `values` of `tower` in the order and the contexts of kcr_context_code,
    // which codes through this walk. Thus a bound counted over the contexts of the walk is a bound over kcr's own
    // contexts, and it cannot drift from them
    void kcr_context_walk(const KcrTower *tower, int *values, const KcrContextSource *source, KcrContextVisit visit,
                          void *user);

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
