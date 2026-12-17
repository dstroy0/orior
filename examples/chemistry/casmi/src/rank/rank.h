// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank.h: each query molecule's train structures ranked by their reference spectra against the molecule's own. The
// ranker reads the parquet files themselves. Every value is an exact integer and every verdict a sign the device
// returned
#ifndef CASMI_RANK_H
#define CASMI_RANK_H

#include "sim.h"

// `casmi_driver --rank TRAIN.parquet CFG validate`, or `--rank TRAIN.parquet CFG test TEST.parquet`. `arguments[2]` the
// train file, arguments[3] the cfg, arguments[4] the mode and arguments[5] the test file. The call submits the job on
// the device's tessera daemon. 1 where every stage ran
int rank_run(SimResults *results, int count, char **arguments);

#endif
