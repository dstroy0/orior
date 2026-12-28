# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# pool_words.sh: sourced by the build of each program of reddo and by the script of their checks,
# with TOP set. It holds the temporary tier of the pool of reddo. REDDO_REGION_WORDS gives it sixteen regions of 4 MiB,
# as every program has, and a large region of 512 MiB.
#
# A bake holds its planes there at one time. A frame of 2046 pixels on a side is a plane of 16 MiB, and one lane with a
# filter and a mask takes about eight planes. The large region holds that for four lanes.
#
# Two sources alone read these words. REDDO_POOL_SOURCES names them: the pool, and the cellblock of MMgr as the platform
# links it. Their objects link ahead of the library that the program links, and thus its pool stays out of the program
#
# Each other source reads the regions that every program has, REDDO_LIBRARY_REGION_WORDS, as the pool works out its bytes
# from them (pool.c)
REDDO_LIBRARY_REGION_WORDS=(-DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u -DMMGR_CARCER_LARGE_REGION_BYTES=68157440u)
REDDO_LARGE_REGION_WORD=-DMMGR_CARCER_LARGE_REGION_BYTES=536870912u
REDDO_REGION_WORDS=(-DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u "$REDDO_LARGE_REGION_WORD")
REDDO_POOL_SOURCES=("$TOP/deps/base/includes/platform/platform_pool.c" "$TOP/deps/base/includes/platform/platform_carcer.c")
