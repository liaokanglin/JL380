#include "bplus.h"
#include "private/writer.h"
#include "private/compressor.h"

#include <fcntl.h> /* open */
#include <unistd.h> /* close, write, read */
#include <sys/stat.h> /* S_IWUSR, S_IRUSR */
#include <stdlib.h> /* malloc, free */
/* #include <stdio.h> [> sprintf <] */
#include <string.h> /* memset */
#include <errno.h> /* errno */

ssize_t bp_pread(FILE *fd, void *buf, size_t count, off_t offset)
{
    fseek(fd, offset, SEEK_SET);
    return fread(buf, count, 1, fd);
}

int bp_fdatasync(FILE *fd)
{
    //TODO
    return -1;
}

static int bp_frename_retry(const char *from, const char *to)
{
    FILE *f = fopen(from, "r");
    int ret;

    if (f == NULL) {
        printf("[BPC] rename open fail: %s\n", from);
        return -1;
    }
    ret = frename(f, to);
    fclose(f);
    if (ret != 0) {
        printf("[BPC] rename fail ret=%d: %s -> %s\n", ret, from, to);
        f = fopen(from, "r");
        if (f != NULL) {
            ret = frename(f, to);
            fclose(f);
            if (ret != 0) {
                printf("[BPC] rename retry fail ret=%d\n", ret);
            }
        }
    }
    return ret;
}

static int bp_inplace_copy(const char *src, const char *dst)
{
    FILE *in = fopen(src, "r");
    FILE *out;
    unsigned char *buf;
    int ok = 1;

    if (in == NULL) {
        printf("[BPC] inplace open src fail: %s\n", src);
        return -1;
    }
    out = fopen(dst, "w");
    if (out == NULL) {
        printf("[BPC] inplace open dst fail: %s\n", dst);
        fclose(in);
        return -1;
    }
    buf = malloc(4096);
    if (buf == NULL) {
        fclose(in);
        fclose(out);
        return -1;
    }
    while (1) {
        int n = fread(buf, 1, 4096, in);

        if (n <= 0) {
            break;
        }
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    }
    free(buf);
    fclose(in);
    if (fclose(out) != 0) {
        ok = 0;
    }
    printf("[BPC] inplace copy %d (%s -> %s)\n", ok, src, dst);
    return ok ? 0 : -1;
}

int bp_rename(const char *old_filename, const char *new_filename)
{
    char bak_name[192];
    FILE *f;
    int ret;

    sprintf(bak_name, "%s.old", new_filename);

    f = fopen(new_filename, "r");
    if (f != NULL) {
        fclose(f);
        fdelete_by_name(bak_name);
        ret = bp_frename_retry(new_filename, bak_name);
        if (ret != 0) {
            printf("[BPC] old rename fail, fallback inplace\n");
        }
    } else {
        printf("[BPC] old index not found\n");
    }

    ret = bp_frename_retry(old_filename, new_filename);
    if (ret != 0) {
        if (bp_inplace_copy(old_filename, new_filename) == 0) {
            f = fopen(old_filename, "r");
            if (f != NULL) {
                fdelete(f);
            }
            f = fopen(bak_name, "r");
            if (f != NULL) {
                fdelete(f);
            }
            printf("[BPC] inplace copy ok, compact removed\n");
            return BP_OK;
        }
        int rb_ret = bp_frename_retry(bak_name, new_filename);

        printf("[BPC] restore old ret=%d\n", rb_ret);
        return BP_EFILERENAME;
    }

    f = fopen(bak_name, "r");
    if (f != NULL) {
        fdelete(f);
        printf("[BPC] old index removed\n");
    }
    return BP_OK;
}

int bp__writer_create(bp__writer_t *w, const char *filename)
{
    off_t filesize;
    size_t filename_length;

    /* copy filename + '\0' char */
    filename_length = strlen(filename) + 1;
    w->filename = malloc(filename_length);
    if (w->filename == NULL) {
        return BP_EALLOC;
    }
    memcpy(w->filename, filename, filename_length);

    w->fd = fopen(filename, "w");
    if (w->fd) {

    } else {
        w->fd = fopen(filename, "w+");
        if (w->fd == NULL) {
            goto error;
        }
    }

    /* Determine filesize */
    filesize = fseek(w->fd, 0, SEEK_END);
    if (filesize == -1) {
        goto error;
    }
    filesize = flen(w->fd);
    /* printf("filesize=%d\n", filesize); */
    w->filesize = (uint64_t) filesize;

    /* Nullify padding to shut up valgrind */
    memset(&w->padding, 0, sizeof(w->padding));

    return BP_OK;

error:
    free(w->filename);
    return BP_EFILE;
}

int bp__writer_destroy(bp__writer_t *w)
{
    free(w->filename);
    w->filename = NULL;
    fseek(w->fd, 0, SEEK_END);
    if (fclose(w->fd)) {
        return BP_EFILE;
    }
    return BP_OK;
}

int bp__writer_fsync(bp__writer_t *w)
{
#ifdef F_FULLFSYNC
    /* OSX support */
    return fcntl(w->fd, F_FULLFSYNC);
#else
    return bp_fdatasync(w->fd) == 0 ? BP_OK : BP_EFILEFLUSH;
#endif
}

int bp__writer_compact_name(bp__writer_t *w, char **compact_name)
{
    char *filename = malloc(strlen(w->filename) + sizeof(".compact") + 1);
    if (filename == NULL) {
        return BP_EALLOC;
    }

    sprintf(filename, "%s.compact", w->filename);
    FILE *stale = fopen(filename, "r");
    if (stale) {
        printf("[BPC] remove stale compact file: %s\n", filename);
        fdelete(stale);
    }

    *compact_name = filename;
    return BP_OK;
}

int bp__writer_compact_finalize(bp__writer_t *s, bp__writer_t *t)
{
    int ret;
    char *name, *compacted_name;

    /* save filename and prevent freeing it */
    name = s->filename;
    compacted_name = t->filename;
    s->filename = NULL;
    t->filename = NULL;

    /* close both trees */
    bp__destroy((bp_db_t *) s);
    ret = bp_close((bp_db_t *) t);
    if (ret != BP_OK) {
        printf("[BPC] finalize close compacted fail ret=%d\n", ret);
        goto fatal;
    }

    if (bp_rename(compacted_name, name) != 0) {
        printf("[BPC] finalize rename fail, reopen source\n");
        ret = BP_EFILERENAME;
    } else {
        ret = BP_OK;
    }

    /* reopen source tree */
    {
        int reopen_ret = bp__writer_create(s, name);
        if (reopen_ret != BP_OK) {
            printf("[BPC] finalize reopen create fail ret=%d\n", reopen_ret);
            ret = reopen_ret;
            goto fatal;
        }
        reopen_ret = bp__init((bp_db_t *) s);
        if (reopen_ret != BP_OK) {
            printf("[BPC] finalize reopen init fail ret=%d\n", reopen_ret);
            ret = reopen_ret;
        } else {
            printf("[BPC] finalize reopen ok\n");
        }
    }

fatal:
    free(compacted_name);
    free(name);

    return ret;
}

int bp__writer_read(bp__writer_t *w,
                    const enum comp_type comp,
                    const uint64_t offset,
                    uint64_t *size,
                    void **data)
{
    ssize_t bytes_read;
    char *cdata;

    if (w->filesize < offset + *size) {
        return BP_EFILEREAD_OOB;
    }

    /* Ignore empty reads */
    if (*size == 0) {
        *data = NULL;
        return BP_OK;
    }

    cdata = malloc(*size);
    if (cdata == NULL) {
        return BP_EALLOC;
    }

    bytes_read = bp_pread(w->fd, cdata, (size_t) * size, (off_t) offset);
    if ((uint64_t) bytes_read != *size) {
        free(cdata);
        return BP_EFILEREAD;
    }
    /* put_buf(cdata,bytes_read); */

    /* no compression for head */
    if (comp == kNotCompressed) {
        *data = cdata;
    } else {
        int ret = 0;

        char *uncompressed = NULL;
        size_t usize;

        if (bp__uncompressed_length(cdata, *size, &usize) != BP_OK) {
            ret = BP_EDECOMP;
        } else {
            uncompressed = malloc(usize);
            if (uncompressed == NULL) {
                ret = BP_EALLOC;
            } else if (bp__uncompress(cdata, *size, uncompressed, &usize) != BP_OK) {
                ret = BP_EDECOMP;
            } else {
                *data = uncompressed;
                *size = usize;
            }
        }

        free(cdata);

        if (ret != BP_OK) {
            free(uncompressed);
            return ret;
        }
    }

    return BP_OK;
}

int bp__writer_write(bp__writer_t *w,
                     const enum comp_type comp,
                     const void *data,
                     uint64_t *offset,
                     uint64_t *size)
{
    ssize_t written;
    uint32_t padding = sizeof(w->padding) - (w->filesize % sizeof(w->padding));
    /* Write padding */
    if (padding != sizeof(w->padding)) {
        fseek(w->fd, w->filesize, SEEK_SET);
        written = fwrite(&w->padding, (size_t) padding, 1, w->fd);
        /* printf("000=>%s offset:%lx size:%d\n",__func__,w->filesize,(int)written); */
        if ((uint32_t) written != padding) {
            return BP_EFILEWRITE;
        }
        w->filesize += padding;
    }

    /* Ignore empty writes */
    if (size == NULL || *size == 0) {
        if (offset != NULL) {
            *offset = w->filesize;
        }
        return BP_OK;
    }
    /* head shouldn't be compressed */
    if (comp == kNotCompressed) {
        fseek(w->fd, w->filesize, SEEK_SET);
        written = fwrite((void *)data, *size, 1, w->fd);
        /* printf("111=>%s offset:%lx size:%d\n",__func__,w->filesize,(int)written); */
        /* put_buf(data,written); */
    } else {
        int ret;
        size_t max_csize = bp__max_compressed_size(*size);
        size_t result_size;
        char *compressed = malloc(max_csize);
        if (compressed == NULL) {
            return BP_EALLOC;
        }

        result_size = max_csize;
        ret = bp__compress(data, *size, compressed, &result_size);
        if (ret != BP_OK) {
            free(compressed);
            return BP_ECOMP;
        }

        *size = result_size;
        fseek(w->fd, w->filesize, SEEK_SET);
        written = fwrite(compressed, result_size, 1, w->fd);
        /* printf("222=>%s offset:%lx size:%d\n",__func__,w->filesize,(int)written); */
        /* put_buf(compressed,written); */
        free(compressed);
    }

    if ((uint64_t) written != *size) {
        return BP_EFILEWRITE;
    }

    /* change offset */
    *offset = w->filesize;
    w->filesize += written;

    return BP_OK;
}

int bp__writer_find(bp__writer_t *w,
                    const enum comp_type comp,
                    const uint64_t size,
                    void *data,
                    bp__writer_cb seek,
                    bp__writer_cb miss)
{
    int ret = 0;
    int match = 0;
    uint64_t offset, size_tmp;

    /* Write padding first */
    ret = bp__writer_write(w, kNotCompressed, NULL, NULL, NULL);
    if (ret != BP_OK) {
        return ret;
    }

    offset = w->filesize;
    size_tmp = size;

    /* Start seeking from bottom of file */
    while (offset >= size) {
        ret = bp__writer_read(w, comp, offset - size, &size_tmp, &data);
        if (ret != BP_OK) {
            break;
        }

        /* Break if matched */
        if (seek(w, data) == 0) {
            match = 1;
            break;
        }

        offset -= size;
    }

    /* Not found - invoke miss */
    if (!match) {
        ret = miss(w, data);
    }

    return ret;
}

int pthread_rwlock_wrlock(void *rwlock)
{
    return 0;
}

int pthread_rwlock_unlock(void *rwlock)
{
    return 0;
}

int pthread_rwlock_destroy(void *rwlock)
{
    return 0;
}

int pthread_rwlock_rdlock(void *rwlock)
{
    return 0;
}

int pthread_rwlock_init(void *rwlock, const void *attr)
{
    return 0;
}
