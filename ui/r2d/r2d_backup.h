// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_backup.h: the backups of Spine. A copy of the file goes into the folder of the backups just before each save.
// With Automatic backup, the text goes there after some minutes with changes that no save has. The caller has the
// record of the view (r2d_backup.c)
#ifndef R2D_BACKUP_H
#define R2D_BACKUP_H
#include "../../includes/base/callback_cfg/callback_cfg.h"

typedef struct R2dBackupCfg R2dBackupCfg;

// the backups of a view: the serial of its text in the last one, and the time of the next one, 0 for none
typedef struct
{
    unsigned long long serial;
    unsigned long long due_ms;
} R2dBackup;

// The folder of the backups into `folder_out`, PATH_MAX_LEN bytes. It is `r2d/backups` in the folder of orior. 1, or 0
// where the system names no such folder or its path is too long
int r2d_backup_folder(const R2dBackupCfg *args);
// The file at `path` copied into the folder of the backups, as it is before a save. A file that is not there yet has
// no copy. 1, or 0 where the copy does not write
int r2d_backup_copied(const R2dBackupCfg *args);
// The text of the view `key` of the file `path` written into the folder of the backups where its time came. `minutes`
// is the setting Automatic backup, 0 for off. 1, or 0 where the write fails, which comes again after that time
int r2d_backup_ticked(const R2dBackupCfg *args);

struct R2dBackupCfg
{
    R2dBackup *backup;
    const char *key;
    const char *path;
    unsigned long long now_ms;
    unsigned int minutes;
    char *folder_out;
};

typedef struct
{
    int (*folder)(const R2dBackupCfg *args);
    int (*copied)(const R2dBackupCfg *args);
    int (*ticked)(const R2dBackupCfg *args);
} R2dBackupNs;
EMBED_TABLE_LAYOUT(R2dBackupNs, folder, copied, ticked);
EMBED_TABLE_STORAGE R2dBackupNs r2d_backup EMBED_UNUSED = {
    .folder = r2d_backup_folder,
    .copied = r2d_backup_copied,
    .ticked = r2d_backup_ticked,
};

#endif
