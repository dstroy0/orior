// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_backup.c: the names of the backups and their writes (r2d_backup.h). The name of a backup is that of its file with
// the date and the time of the copy before its end
#include "r2d_backup.h"
#include "r2d_text.h"

#include "r2d.h"

// the folder of the backups in the folder of orior
#define BACKUP_FOLDER "/r2d/backups"
// the milliseconds of a minute
#define BACKUP_MINUTE_MS 60000ULL

int r2d_backup_folder(const R2dBackupCfg *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(args->folder_out, PATH_MAX_LEN);
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, BACKUP_FOLDER);
    const int fits = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return fits;
}

// `-` and the number `number` put on the line, two digits at the least
static void backup_number(VerbaLinea *line, unsigned int number)
{
    mmgr_line_ch(line, '-');
    mmgr_line_decimal(line, number, 2u);
}

// The path of a backup of the file `path` made now into `out`, PATH_MAX_LEN bytes, with its folder made. 1, or 0 where
// the folder is not there or the path is too long
static int backup_named(const char *path, char *out)
{
    char folder[PATH_MAX_LEN];
    PlatformCalendar now;
    if (!EMBED_CALL(r2d_backup_folder, R2dBackupCfg, .folder_out = folder) || !platform_folders_made(folder, 0755u) ||
        !platform_calendar_read(&now))
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    // each mark lies inside the path
    const embed_word first = (slash != EMBED_NULL) ? ((embed_word)(slash - path) + 1u) : 0u;
    const embed_word other = (back != EMBED_NULL) ? ((embed_word)(back - path) + 1u) : 0u;
    const char *const name = path + ((first > other) ? first : other);
    const embed_word name_length = length - (embed_word)(name - path);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = name_length, .byte = '.');
    // the dot lies inside the name
    const embed_word stem = (dot != EMBED_NULL) ? (embed_word)(dot - name) : name_length;
    VerbaLinea line = mmgr_line_over(out, PATH_MAX_LEN);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_put_n(&line, name, stem);
    backup_number(&line, now.year);
    backup_number(&line, now.month);
    backup_number(&line, now.day);
    backup_number(&line, now.hour);
    backup_number(&line, now.minute);
    backup_number(&line, now.second);
    (void)mmgr_line_put_n(&line, name + stem, name_length - stem);
    const int fits = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return fits;
}

int r2d_backup_copied(const R2dBackupCfg *args)
{
    unsigned long long size = 0ULL;
    if (!platform_file_size(args->path, &size))
    {
        return 1;
    }
    char path[PATH_MAX_LEN];
    if (!backup_named(args->path, path))
    {
        return 0;
    }
    // a file of r2d is far smaller than a size counts
    char *const bytes = g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, g_r2d_owner);
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long got = 0ULL;
    const int written =
        platform_file_read(args->path, bytes, size, &got) && (got == size) && platform_file_written(path, bytes, size);
    g_platform_guard->buf_release(bytes, g_r2d_owner);
    return written;
}

// A write of the text of a view: the path of its file, and whether the write went
typedef struct
{
    const char *path;
    int written;
} BackupWrite;

static void backup_text_put(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write that the tick gave
    BackupWrite *const write = (BackupWrite *)args->context;
    char path[PATH_MAX_LEN];
    write->written = backup_named(write->path, path) && platform_file_written(path, args->text, args->length);
}

int r2d_backup_ticked(const R2dBackupCfg *args)
{
    R2dBackup *const backup = args->backup;
    R2dTextMarks marks;
    const int waits = (args->minutes != 0u) && EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = args->key) &&
                      r2d_text_marks(args->key, &marks) && (marks.serial != backup->serial);
    if (!waits)
    {
        backup->due_ms = 0ULL;
        return 1;
    }
    const unsigned long long next_ms = args->now_ms + (args->minutes * BACKUP_MINUTE_MS);
    // a setting that went down takes the time nearer
    backup->due_ms = ((backup->due_ms == 0ULL) || (backup->due_ms > next_ms)) ? next_ms : backup->due_ms;
    if (args->now_ms < backup->due_ms)
    {
        return 1;
    }
    BackupWrite write = {.path = args->path};
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = args->key, .each = backup_text_put, .context = &write);
    backup->serial = write.written ? marks.serial : backup->serial;
    backup->due_ms = write.written ? 0ULL : next_ms;
    return write.written;
}
