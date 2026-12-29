# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# analysis_sources.sh, sourced after host_example.sh. It names the folders of the surveys, and the sources past the
# instruments. Those are the cache of the crystal examples, and the readers of an MP3 and of an Ogg.
HOST_EXAMPLE_STAGES="s*"
HOST_EXAMPLE_ALSO=(examples/crystallography/cod_cache.c deps/export/includes/formats/mp3/mp3.c
    deps/export/includes/formats/ogg/ogg.c deps/export/includes/formats/ogg/vorbis_setup.c
    deps/export/includes/formats/ogg/vorbis_block.c)
