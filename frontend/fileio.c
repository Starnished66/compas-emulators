#define _GNU_SOURCE
#include "fileio.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void * fileio_read_all(const char * path, size_t * len) {
    *len = 0;
    FILE * f = fopen(path, "rb");
    if (!f) return NULL;
    void * buf = NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) {
        buf = malloc((size_t) n);
        if (buf && fread(buf, 1, (size_t) n, f) != (size_t) n) {
            free(buf);
            buf = NULL;
        }
    }
    fclose(f);
    if (buf) *len = (size_t) n;
    return buf;
}

bool fileio_write_atomic(const char * path, const void * mem, size_t n) {
    char tmp[1024];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int) sizeof(tmp)) return false;
    FILE * f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(mem, 1, n, f) == n && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        return false;
    }
    return true;
}
