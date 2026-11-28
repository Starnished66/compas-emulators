#ifndef FRONTEND_FILEIO_H
#define FRONTEND_FILEIO_H

#include <stdbool.h>
#include <stddef.h>

/* Whole-file helpers shared by saves, settings and the volume file. */

/* The file's bytes in a malloc'd buffer (free it), or NULL when it is missing,
 * empty or unreadable. *len is 0 then. */
void * fileio_read_all(const char * path, size_t * len);

/* Writes a temp file next to path, fsyncs it and renames it over path, so a
 * power loss never leaves a truncated file. False (and nothing changed) on any error. */
bool fileio_write_atomic(const char * path, const void * mem, size_t n);

#endif /* FRONTEND_FILEIO_H */
