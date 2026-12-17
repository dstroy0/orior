// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edits_calls.h: the part of edits.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef EDITS_CALLS_H
#define EDITS_CALLS_H
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

// One parameter of a signature's label: its first byte and the byte after it
typedef struct
{
    unsigned int from;
    unsigned int to;
} CliSignatureParameter;

// A signature: the label and how long, and its parameters. Also the parameter that the cursor's argument answers, -1
// for none, and the parameters that the arguments differ from, each a place among the parameters. Last, the
// documentation as Markdown, empty for none. Each pointer points into the store that holds the signature
typedef struct
{
    const char *label;
    unsigned long long length;
    unsigned int parameters;
    CliSignatureParameter *parameter;
    int active;
    unsigned int differing;
    unsigned int *differs;
    const char *doc;
    unsigned long long doc_length;
} CliSignaturePanel;

// the max parameters a signature's store holds, the max bytes of its label with its end, and of its documentation
#define CLI_SIGNATURE_PARAMETERS 64u
#define CLI_SIGNATURE_LABEL 4096u
#define CLI_SIGNATURE_DOC (1u << 16u)

// A signature's store, which alone holds a signature: the panel, whose pointers point into the arrays after it. They
// are the parameters, the places that differ, the label and the documentation
typedef struct
{
    CliSignaturePanel panel;
    CliSignatureParameter parameter[CLI_SIGNATURE_PARAMETERS];
    unsigned int differs[CLI_SIGNATURE_PARAMETERS];
    char label[CLI_SIGNATURE_LABEL];
    char doc[CLI_SIGNATURE_DOC];
} CliSignatureStore;

#endif
