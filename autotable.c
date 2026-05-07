#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <errno.h>

enum type {
    TSTRING,
    TLONG,
    TCHAR,
    TSYMBOL,
    TLONGPAIR
};

struct field {
    enum type type;
    char name[64];
    struct field *next;
};

int main(int argc, char *argv[]) {
    if (argc < 3) return 0;

    int header_out = argv[1][0] == 'h';
    int implementation_out = argv[1][0] == 'c';

    char tname[64];
    char single[64];
    char plural[64];
    char symbol[64];
    int max;

    char fname[64];
    char type[64];

    struct field *fields = NULL;
    struct field *last_field = NULL;

    FILE *file = fopen(argv[2], "r");
    if (file == NULL) return -1;

    int r;
    r = fscanf(file, "struct %s\n", tname); if (r < 1) return -1;
    r = fscanf(file, "single %s\n", single); if (r < 1) return -1;
    r = fscanf(file, "plural %s\n", plural); if (r < 1) return -1;
    r = fscanf(file, "symbol %s\n", symbol); if (r < 1) return -1;
    r = fscanf(file, "max %d\n", &max); if (r < 1) return -1;

    while (fscanf(file, "%s %s\n", type, fname) == 2) {
        struct field *field = malloc(sizeof *field);
        if (last_field) {
            last_field->next = field;
            last_field = field;
        }
        else {
            fields = field;
            last_field = field;
        }
        field->next = NULL;
        if (strcmp(type, "string")==0) field->type = TSTRING;
        else if (strcmp(type, "long")==0) field->type = TLONG;
        else if (strcmp(type, "long_pair")==0) field->type = TLONGPAIR;
        else if (strcmp(type, "char")==0) field->type = TCHAR;
        else if (strcmp(type, "symbol")==0) field->type = TSYMBOL;
        else { printf("type %s unknown\n", type); return -1; }
        strcpy(field->name, fname);
    }
    fclose(file);

    if (header_out) {
    printf("struct %s {\n", tname);
    for (struct field *f = fields; f; f=f->next) {
        switch (f->type) {
            case TSTRING:   printf("    char %s[64];\n", f->name); break;
            case TLONG:     printf("    long %s;\n", f->name); break;
            case TLONGPAIR: printf("    struct long_pair %s;\n", f->name); break;
            case TCHAR:     printf("    char %s;\n", f->name); break;
            case TSYMBOL:   printf("    char %s[64];\n", f->name); break;
        }
    }
    printf("};\n\n");

    printf("struct %s_buffer {\n", tname);
    printf("    struct %s *buf;\n", tname);
    printf("    size_t max;\n");
    printf("    size_t count;\n");
    printf("};\n\n");

    printf("void setup_%s(void);\n", plural);
    printf("struct %s *find_or_create_%s(struct long_pair id);\n", tname, single);
    printf("struct %s *find_%s(struct long_pair id);\n", tname, single);
    printf("void delete_%s(struct long_pair id);\n", single);
    printf("void dump_%s(struct %s *p);\n", single, tname);
    printf("struct reading dump_%s_to_buffer(struct %s *p);\n", single, tname);
    printf("int undump_%s(struct reading src, struct %s *out);\n", single, tname);
    printf("int parse_%s(struct reading src);\n", single);
    }

    if (implementation_out) {
    printf("struct %s_buffer %s;\n\n", tname, plural);

    printf("void setup_%s(void) {\n", plural);
    printf("    %s.buf = malloc(%d * sizeof (struct %s));\n", plural, max, tname);
    printf("    %s.max = %d;\n", plural, max);
    printf("    %s.count = 0;\n", plural);
    printf("}\n\n");

    printf("struct %s *find_or_create_%s(struct long_pair id) {\n", tname, single);
    printf("    for (int i = 0; i < %s.count; i++) { if (EQ_LONG_PAIR(%s.buf[i].id, id)) return &%s.buf[i]; }\n", plural, plural, plural);
    printf("    if (%s.count == %s.max) return NULL;\n", plural, plural);
    printf("    %s.buf[%s.count].id = id;\n", plural, plural);
    printf("    return &%s.buf[%s.count++];\n", plural, plural);
    printf("}\n\n");

    printf("struct %s *find_%s(struct long_pair id) {\n", tname, single);
    printf("    for (int i = 0; i < %s.count; i++) { if (EQ_LONG_PAIR(%s.buf[i].id, id)) return &%s.buf[i]; }\n", plural, plural, plural);
    printf("    return NULL;\n");
    printf("}\n\n");

    printf("void delete_%s(struct long_pair id) {\n", single);
    printf("    for (int i = 0; i < %s.count; i++) {\n", plural);
    printf("        if (!EQ_LONG_PAIR(%s.buf[i].id,id)) continue;\n", plural);
    printf("        for (int j = i; j < %s.count - 1; j++) %s.buf[j] = %s.buf[j+1];\n", plural, plural, plural);
    printf("        %s.count--;\n", plural);
    printf("        return;\n");
    printf("    }\n");
    printf("}\n\n");

    printf("void dump_%s(struct %s *p) {\n", single, tname);
    // this is all one line
    printf("    printf(\"%s", symbol);
    for (struct field *f = fields; f; f=f->next) {
        switch (f->type) {
            case TSTRING:   printf(" \\\"%%s\\\""); break;
            case TLONG:     printf(" %%ld"); break;
            case TLONGPAIR: printf(" {%%ld,%%ld}"); break;
            case TCHAR:     printf(" %%c"); break;
            case TSYMBOL:   printf(" %%s"); break;
        }
    }
    printf("\"");
    for (struct field *f = fields; f; f=f->next) {
        if (f->type == TLONGPAIR) printf(", p->%s.a, p->%s.b", f->name, f->name);
        else                      printf(", p->%s", f->name);
    }
    printf(");\n");
    // end line
    printf("}\n\n");

    printf("struct reading dump_%s_to_buffer(struct %s *p) {\n", single, tname);
    // this is all one line
    printf("    int N = snprintf((char*)message_outbuf, 1024, \"%s", symbol);
    for (struct field *f = fields; f; f=f->next) {
        switch (f->type) {
            case TSTRING: printf(" \\\"%%s\\\""); break;
            case TLONG: printf(" %%ld"); break;
            case TLONGPAIR: printf(" (%%ld,%%ld)"); break;
            case TCHAR: printf(" %%c"); break;
            case TSYMBOL: printf(" %%s"); break;
        }
    }
    printf("\"");
    for (struct field *f = fields; f; f=f->next) {
        if (f->type == TLONGPAIR) printf(", p->%s.a, p->%s.b", f->name, f->name);
        else                      printf(", p->%s", f->name);
    }
    printf(");\n");
    // end line
    printf("    if (N > 1024 - 2) return (struct reading){NULL,0};\n");
    printf("    return (struct reading){message_outbuf, N+1};\n");
    printf("}\n\n");

    printf("int undump_%s(struct reading src, struct %s *out) {\n", single, tname);
    printf("    int e;\n");
    printf("    e = consume_exact(\"%s\", &src); if (e) return -1;\n", symbol);
    for (struct field *f = fields; f; f=f->next) {
        switch (f->type) {
            case TSYMBOL:   printf("    e = consume_symbol(&src, out->%s); if (e) return -1;\n", f->name); break;
            case TSTRING:   printf("    e = consume_string(&src, out->%s); if (e) return -1;\n", f->name); break;
            case TLONG:     printf("    e = consume_long(&src, &out->%s); if (e) return -1;\n", f->name); break;
            case TLONGPAIR: printf("    e = consume_long_pair(&src, &out->%s); if (e) return -1;\n", f->name); break;
            case TCHAR:     printf("    e = consume_char(&src, &out->%s); if (e) return -1;\n", f->name); break;
        }
    }
    printf("    return 0;\n");
    printf("}\n\n");


// the generic parse_whatever function which should parse a string and merge it into the database and return 1. 0 on fail
    printf("int parse_%s(struct reading src) {\n", single);
    printf("    struct %s tmp;\n", tname);
    printf("    int e = undump_%s(src, &tmp); if (e) return 0;\n", single);
    printf("    struct %s *ent = find_or_create_%s(tmp.id);\n", tname, single);
    for (struct field *f = fields; f; f=f->next) {
        switch (f->type) {
            case TSTRING:   printf("    strcpy(ent->%s, tmp.%s);\n", f->name, f->name); break;
            case TLONG:     printf("    ent->%s = tmp.%s;\n", f->name, f->name); break;
            case TLONGPAIR: printf("    ent->%s = tmp.%s;\n", f->name, f->name); break;
            case TCHAR:     printf("    ent->%s = tmp.%s;\n", f->name, f->name); break;
            case TSYMBOL:   printf("    strcpy(ent->%s, tmp.%s);\n", f->name, f->name); break;
        }
    }
    printf("    return 1;\n");
    printf("}\n");

    } // implementations

}


/* ID types

things IDs need to be able to do:
dump, undump
compare for equality
generate locally for new entries

*/
