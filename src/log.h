// Appends one line to a file on the internal hard disk, through the NT device path
// (\Device\Harddisk0\Partition1\...) that other plugins open the same way. Failures are ignored.
#ifndef L4D2HATFIX_LOG_H
#define L4D2HATFIX_LOG_H

#include <stdint.h>

typedef struct { uint16_t length, capacity; const char *text; } AnsiString;
typedef struct { Handle root; const AnsiString *name; uint32_t attributes; } ObjectAttributes;
typedef struct { Status status; uint32_t information; } IoStatus;
// FILE_NETWORK_OPEN_INFORMATION (class 34), as jessenic/xsdk's include/xsdk/kernel.h lays it out.
typedef struct {
    uint64_t creation_time, last_access_time, last_write_time, change_time, allocation_size, end_of_file;
    uint32_t attributes, pad;
} FileNetworkOpenInformation;

// NtCreateFile with its ninth argument (create options) placed by entry.S.
extern Status create_log_file(Handle *, uint32_t, const ObjectAttributes *, IoStatus *,
                              const uint64_t *, uint32_t, uint32_t, uint32_t);
extern Status NtWriteFile(Handle, Handle, void *, void *, IoStatus *, const void *, uint32_t,
                          const uint64_t *);
extern Status NtQueryInformationFile(Handle, IoStatus *, void *, uint32_t, uint32_t);

static const char log_path[] = "\\Device\\Harddisk0\\Partition1\\L4D2HatFix.log";

// A log larger than this is started afresh by the next start_log().
#define LOG_LIMIT_BYTES 65536u

static Status open_log(Handle *file, uint32_t disposition)
{
    const AnsiString name = {sizeof(log_path) - 1, sizeof(log_path), log_path};
    // OBJ_CASE_INSENSITIVE
    const ObjectAttributes attributes = {0, &name, 0x40};
    IoStatus io;
    // GENERIC_WRITE | GENERIC_READ (for the size) | SYNCHRONIZE, FILE_ATTRIBUTE_NORMAL, share read/write.
    return create_log_file(file, 0xC0100000, &attributes, &io, 0, 0x80, 3, disposition);
}

static void write_line(Handle file, const char *text)
{
    uint32_t length = 0;
    while (text[length])
        ++length;
    IoStatus io;
    // FILE_WRITE_TO_END_OF_FILE: append.
    const uint64_t end_of_file = UINT64_MAX;
    NtWriteFile(file, 0, 0, 0, &io, text, length, &end_of_file);
}

// Appends a line (FILE_OPEN_IF).
static void log_line(const char *text)
{
    Handle file;
    if (open_log(&file, 3) < 0)
        return;
    write_line(file, text);
    NtClose(file);
}

// The first line after boot: starts the file afresh (FILE_OVERWRITE_IF) once it has grown past the limit.
static void start_log(const char *text)
{
    Handle file;
    if (open_log(&file, 3) < 0)
        return;
    FileNetworkOpenInformation information;
    IoStatus io;
    if (NtQueryInformationFile(file, &io, &information, sizeof(information), 34) >= 0 &&
        information.end_of_file > LOG_LIMIT_BYTES) {
        NtClose(file);
        if (open_log(&file, 5) < 0)
            return;
    }
    write_line(file, text);
    NtClose(file);
}

#endif
