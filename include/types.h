struct writing {
    unsigned char *buf;
    size_t len;
};

struct reading {
    unsigned char *buf;
    size_t len;
};

struct long_pair {
    long a;
    long b;
};

#define EQ_LONG_PAIR(A,B) ((A).a==(B).a && (A.b)==(B.b))

struct sized_blob {
    unsigned char *data;
    size_t len;
};

struct pentaword {
    uint32_t w[5];
};

struct date {
    int year;
    int month;
    int day;
};

struct localtime {
    int hour;
    int minute;
    int second;
};

struct quad {
    unsigned char c[4];
};
