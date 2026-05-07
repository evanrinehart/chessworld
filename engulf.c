#include <stdio.h>
#include <stdlib.h>

unsigned char *engulf(const char *path, size_t *sizeout) {
    FILE *file = fopen(path, "r");
    if (file == NULL) { perror("engulf fopen"); return NULL; }

    int e = fseek(file, 0L, SEEK_END);
    if (e < 0) { fclose(file); perror("engulf fseek"); return NULL; }

    long offset = ftell(file);
    if (offset < 0) { fclose(file); perror("engulf ftell"); return NULL; }

    size_t size = offset;
    e = fseek(file, 0L, SEEK_SET);
    if (e < 0) { fclose(file); perror("engulf fseek"); return NULL; }

    unsigned char *buf = malloc(size);
    if (buf == NULL) { fclose(file); perror("engulf malloc"); return NULL; }

    size_t n = fread(buf, 1, size, file);
    if (n < size && ferror(file)) { free(buf); fclose(file); perror("engulf fread"); return NULL; }
    if (n < size)                 { free(buf); fclose(file); fprintf(stderr, "engulf fread: read too few bytes\n"); return NULL; }

    fclose(file);

    if (sizeout) *sizeout = size;
    return buf;
}

char *engulf_text(const char *path, size_t *sizeout) {
    FILE *file = fopen(path, "r");
    if (file == NULL) { perror("engulf fopen"); return NULL; }

    int e = fseek(file, 0L, SEEK_END);
    if (e < 0) { fclose(file); perror("engulf fseek"); return NULL; }

    long offset = ftell(file);
    if (offset < 0) { fclose(file); perror("engulf ftell"); return NULL; }

    size_t size = offset;
    size_t bufsize = size + 1;
    e = fseek(file, 0L, SEEK_SET);
    if (e < 0) { fclose(file); perror("engulf fseek"); return NULL; }

    unsigned char *buf = malloc(bufsize);
    if (buf == NULL) { fclose(file); perror("engulf malloc"); return NULL; }

    size_t n = fread(buf, 1, size, file);
    if (n < size && ferror(file)) { free(buf); fclose(file); perror("engulf fread"); return NULL; }
    if (n < size)                 { free(buf); fclose(file); fprintf(stderr, "engulf fread: read too few bytes\n"); return NULL; }
    buf[size] = 0;

    fclose(file);

    if (sizeout) *sizeout = size;
    return (char *)buf;
}
