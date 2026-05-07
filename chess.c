#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>
#include <errno.h>

#include <types.h>
#include <chess.h>

#define MAX(A,B) ((A) > (B) ? (A) : (B))

static unsigned char message_outbuf[1024];

void consume_space(struct reading *src) {
    while (src->len > 0 && src->buf[0] == ' ') { src->buf++; src->len--; }
}

int consume_exact(char *pattern, struct reading *src) {
    while (src->len > 0 && *pattern) {
        if (src->buf[0] != *pattern) return -1;
        src->buf++;
        src->len--;
        pattern++;
    }
    consume_space(src);
    return 0;
}

int consume_char(struct reading *src, char *out) {
    if (src->len < 1) return -1;
    *out = src->buf[0];
    src->buf++;
    src->len--;
    consume_space(src);
    return 0;
}

int consume_long(struct reading *src, long *out) {
    if (src->len < 1) return -1;
    char buf[21];
    int i = 0;
    do {
        buf[i++] = src->buf[0];
        src->buf++;
        src->len--;
    }
    while (src->len > 0 && '0' <= src->buf[0] && src->buf[0] <= '9' && i < 20);
    buf[i] = 0;
    *out = strtol(buf, NULL, 10);
    if (*out == LONG_MIN && errno) return -1;
    if (*out == LONG_MAX && errno) return -1;
    if (*out > 2147483647L) return -1;
    if (*out < -2147483648L) return -1;
    consume_space(src);
    return 0;
}

int consume_long_pair(struct reading *src, struct long_pair *out) {
    int e;
    e = consume_exact("(", src); if (e) return -1;
    e = consume_long(src, &out->a); if (e) return -1;
    e = consume_exact(",", src); if (e) return -1;
    e = consume_long(src, &out->a); if (e) return -1;
    e = consume_exact(")", src); if (e) return -1;
    return 0;
}

int consume_symbol(struct reading *src, char out[64]) {
    int i = 0;
    while (src->len > 0 && src->buf[0] != ' ' && i < 63) {
        out[i++] = src->buf[0];
        src->buf++;
        src->len--;
    }
    out[i] = 0;
    consume_space(src);
    // symbol validity check here
    return 0;
}
















// locks

struct lock_buffer locks;

void setup_locks(void) {
    locks.buf = malloc(64 * sizeof (struct lock));
    locks.max = 64;
    locks.count = 0;
}

struct lock *find_or_create_lock(struct long_pair id) {
    for (int i = 0; i < locks.count; i++) { if (EQ_LONG_PAIR(locks.buf[i].id, id)) return &locks.buf[i]; }
    if (locks.count == locks.max) return NULL;
    locks.buf[locks.count].id = id;
    return &locks.buf[locks.count++];
}

struct lock *find_lock(struct long_pair id) {
    for (int i = 0; i < locks.count; i++) { if (EQ_LONG_PAIR(locks.buf[i].id, id)) return &locks.buf[i]; }
    return NULL;
}

void delete_lock(struct long_pair id) {
    for (int i = 0; i < locks.count; i++) {
        if (!EQ_LONG_PAIR(locks.buf[i].id,id)) continue;
        for (int j = i; j < locks.count - 1; j++) locks.buf[j] = locks.buf[j+1];
        locks.count--;
        return;
    }
}

void dump_lock(struct lock *p) {
    printf("LOCK {%ld,%ld} %s {%ld,%ld} %ld %ld", p->id.a, p->id.b, p->table, p->row_id.a, p->row_id.b, p->player_id, p->lifetime);
}

struct reading dump_lock_to_buffer(struct lock *p) {
    int N = snprintf((char*)message_outbuf, 1024, "LOCK {%ld,%ld} %s {%ld,%ld} %ld %ld", p->id.a, p->id.b, p->table, p->row_id.a, p->row_id.b, p->player_id, p->lifetime);
    if (N > 1024 - 2) return (struct reading){NULL,0};
    return (struct reading){message_outbuf, N+1};
}

int undump_lock(struct reading src, struct lock *out) {
    int e;
    e = consume_exact("LOCK", &src); if (e) return -1;
    e = consume_long_pair(&src, &out->id); if (e) return -1;
    e = consume_symbol(&src, out->table); if (e) return -1;
    e = consume_long_pair(&src, &out->row_id); if (e) return -1;
    e = consume_long(&src, &out->player_id); if (e) return -1;
    e = consume_long(&src, &out->lifetime); if (e) return -1;
    return 0;
}

int parse_lock(struct reading src) {
    struct lock tmp;
    int e = undump_lock(src, &tmp); if (e) return 0;
    struct lock *ent = find_or_create_lock(tmp.id);
    ent->id = tmp.id;
    strcpy(ent->table, tmp.table);
    ent->row_id = tmp.row_id;
    ent->player_id = tmp.player_id;
    ent->lifetime = tmp.lifetime;
    return 1;
}




struct enemy_buffer enemies;
void setup_enemies(void) {
    enemies.buf = malloc(16 * sizeof (struct enemy));
    enemies.max = 16;
    enemies.count = 0;
}

struct enemy *find_or_create_enemy(long id) {
    for (int i = 0; i < enemies.count; i++) { if (enemies.buf[i].id == id) return &enemies.buf[i]; }
    if (enemies.count == enemies.max) return NULL;
    enemies.buf[enemies.count].id = id;
    return &enemies.buf[enemies.count++];
}

struct enemy *find_enemy(long id) {
    for (int i = 0; i < enemies.count; i++) { if (enemies.buf[i].id == id) return &enemies.buf[i]; }
    return NULL;
}

void delete_enemy(long id) {
    for (int i = 0; i < enemies.count; i++) {
        if (!(enemies.buf[i].id == id)) continue;
        for (int j = i; j < enemies.count - 1; j++) enemies.buf[j] = enemies.buf[j+1];
        enemies.count--;
        return;
    }
}

void dump_enemy(struct enemy *p) {
    printf("ENEMY %ld %ld %ld %ld %ld %ld %ld %ld", p->id, p->x, p->y, p->tx, p->ty, p->param, p->flip, p->rng);
}

struct reading dump_enemy_to_buffer(struct enemy *p) {
    int N = snprintf((char*)message_outbuf, 1024, "ENEMY %ld %ld %ld %ld %ld %ld %ld %ld", p->id, p->x, p->y, p->tx, p->ty, p->param, p->flip, p->rng);
    if (N > 1024 - 2) return (struct reading){NULL,0};
    return (struct reading){message_outbuf, N+1};
}

int undump_enemy(struct reading src, struct enemy *out) {
    int e;
    e = consume_exact("ENEMY", &src); if (e) return -1;
    e = consume_long(&src, &out->id); if (e) return -1;
    e = consume_long(&src, &out->x); if (e) return -1;
    e = consume_long(&src, &out->y); if (e) return -1;
    e = consume_long(&src, &out->tx); if (e) return -1;
    e = consume_long(&src, &out->ty); if (e) return -1;
    e = consume_long(&src, &out->param); if (e) return -1;
    e = consume_long(&src, &out->flip); if (e) return -1;
    e = consume_long(&src, &out->rng); if (e) return -1;
    return 0;
}

int parse_enemy(struct reading src) {
    struct enemy tmp;
    int e = undump_enemy(src, &tmp); if (e) return 0;
    struct enemy *ent = find_or_create_enemy(tmp.id);
    ent->id = tmp.id;
    ent->x = tmp.x;
    ent->y = tmp.y;
    ent->tx = tmp.tx;
    ent->ty = tmp.ty;
    ent->param = tmp.param;
    ent->flip = tmp.flip;
    ent->rng = tmp.rng;
    return 1;
}






struct spawner_buffer spawners;

void setup_spawners(void) {
    spawners.buf = malloc(16 * sizeof (struct spawner));
    spawners.max = 16;
    spawners.count = 0;
}

struct spawner *find_or_create_spawner(long id) {
    for (int i = 0; i < spawners.count; i++) { if (spawners.buf[i].id == id) return &spawners.buf[i]; }
    if (spawners.count == spawners.max) return NULL;
    spawners.buf[spawners.count].id = id;
    return &spawners.buf[spawners.count++];
}

struct spawner *find_spawner(long id) {
    for (int i = 0; i < spawners.count; i++) { if (spawners.buf[i].id == id) return &spawners.buf[i]; }
    return NULL;
}

void delete_spawner(long id) {
    for (int i = 0; i < spawners.count; i++) {
        if (spawners.buf[i].id != id) continue;
        for (int j = i; j < spawners.count - 1; j++) spawners.buf[j] = spawners.buf[j+1];
        spawners.count--;
        return;
    }
}

void dump_spawner(struct spawner *p) {
    printf("SPAWNER %ld %ld %ld %ld", p->id, p->x, p->y, p->cooldown);
}

struct reading dump_spawner_to_buffer(struct spawner *p) {
    int N = snprintf((char*)message_outbuf, 1024, "SPAWNER %ld %ld %ld %ld", p->id, p->x, p->y, p->cooldown);
    if (N > 1024 - 2) return (struct reading){NULL,0};
    return (struct reading){message_outbuf, N+1};
}

int undump_spawner(struct reading src, struct spawner *out) {
    int e;
    e = consume_exact("SPAWNER", &src); if (e) return -1;
    e = consume_long(&src, &out->id); if (e) return -1;
    e = consume_long(&src, &out->x); if (e) return -1;
    e = consume_long(&src, &out->y); if (e) return -1;
    e = consume_long(&src, &out->cooldown); if (e) return -1;
    return 0;
}

int parse_spawner(struct reading src) {
    struct spawner tmp;
    int e = undump_spawner(src, &tmp); if (e) return 0;
    struct spawner *ent = find_or_create_spawner(tmp.id);
    ent->id = tmp.id;
    ent->x = tmp.x;
    ent->y = tmp.y;
    ent->cooldown = tmp.cooldown;
    return 1;
}








struct chessman_buffer pieces;

void setup_pieces(void) {
    pieces.buf = malloc(64 * sizeof (struct chessman));
    pieces.max = 64;
    pieces.count = 0;
}

struct chessman *find_or_create_piece(long id) {
    for (int i = 0; i < pieces.count; i++) { if (pieces.buf[i].id == id) return &pieces.buf[i]; }
    if (pieces.count == pieces.max) return NULL;
    pieces.buf[pieces.count].id = id;
    return &pieces.buf[pieces.count++];
}

struct chessman *find_piece(long id) {
    for (int i = 0; i < pieces.count; i++) { if (pieces.buf[i].id == id) return &pieces.buf[i]; }
    return NULL;
}

void delete_piece(long id) {
    for (int i = 0; i < pieces.count; i++) {
        if (pieces.buf[i].id != id) continue;
        for (int j = i; j < pieces.count - 1; j++) pieces.buf[j] = pieces.buf[j+1];
        pieces.count--;
        return;
    }
}

void dump_piece(struct chessman *p) {
    printf("PIECE %ld %c %c %ld %ld %ld %ld", p->id, p->color, p->piece, p->x, p->y, p->rotation, p->opacity);
}

struct reading dump_piece_to_buffer(struct chessman *p) {
    int N = snprintf((char*)message_outbuf, 1024, "PIECE %ld %c %c %ld %ld %ld %ld", p->id, p->color, p->piece, p->x, p->y, p->rotation, p->opacity);
    if (N > 1024 - 2) return (struct reading){NULL,0};
    return (struct reading){message_outbuf, N+1};
}

int undump_piece(struct reading src, struct chessman *out) {
    int e;
    e = consume_exact("PIECE", &src); if (e) return -1;
    e = consume_long(&src, &out->id); if (e) return -1;
    e = consume_char(&src, &out->color); if (e) return -1;
    e = consume_char(&src, &out->piece); if (e) return -1;
    e = consume_long(&src, &out->x); if (e) return -1;
    e = consume_long(&src, &out->y); if (e) return -1;
    e = consume_long(&src, &out->rotation); if (e) return -1;
    e = consume_long(&src, &out->opacity); if (e) return -1;
    return 0;
}

int parse_piece(struct reading src) {
    struct chessman tmp;
    int e = undump_piece(src, &tmp); if (e) return 0;
    struct chessman *ent = find_or_create_piece(tmp.id);
    ent->id = tmp.id;
    ent->color = tmp.color;
    ent->piece = tmp.piece;
    ent->x = tmp.x;
    ent->y = tmp.y;
    ent->rotation = tmp.rotation;
    ent->opacity = tmp.opacity;
    return 1;
}

struct enemy *get_enemy_at(int x, int y) {
    for (int i = 0; i < enemies.count; i++) { struct enemy *e = &enemies.buf[i]; if (e->tx == x && e->ty == y && e->param > 1000) return e; }
    return NULL;
}

struct chessman *get_piece_at(int x, int y) {
    for (int i = 0; i < pieces.count; i++) { if (pieces.buf[i].x == x && pieces.buf[i].y == y) return &pieces.buf[i]; }
    return NULL;
}

void spawn_piece(long id, char color, char piece, int x, int y) {
    struct chessman *p = find_or_create_piece(id);
    p->color = color;
    p->piece = piece;
    p->x = x;
    p->y = y;
    p->rotation = 0;
    p->opacity = 100;
}






struct player_buffer players;

void setup_players(void) {
    players.buf = malloc(4 * sizeof (struct player));
    players.max = 4;
    players.count = 0;
}

struct player *find_or_create_player(long id) {
    for (int i = 0; i < players.count; i++) { if (players.buf[i].id == id) return &players.buf[i]; }
    if (players.count == players.max) return NULL;
    players.buf[players.count].id = id;
    return &players.buf[players.count++];
}

struct player *find_player(long id) {
    for (int i = 0; i < players.count; i++) { if (players.buf[i].id == id) return &players.buf[i]; }
    return NULL;
}

void delete_player(long id) {
    for (int i = 0; i < players.count; i++) {
        if (players.buf[i].id != id) continue;
        for (int j = i; j < players.count - 1; j++) players.buf[j] = players.buf[j+1];
        players.count--;
        return;
    }
}

void dump_player(struct player *p) {
    printf("PLAYER %ld %c %ld %ld %ld %ld %ld", p->id, p->name[64], p->ranking, p->deadline, p->ping, p->x, p->y);
}

struct reading dump_player_to_buffer(struct player *p) {
    int N = snprintf((char*)message_outbuf, 1024, "PLAYER %ld %c %ld %ld %ld %ld %ld", p->id, p->name[64], p->ranking, p->deadline, p->ping, p->x, p->y);
    if (N > 1024 - 2) return (struct reading){NULL,0};
    return (struct reading){message_outbuf, N+1};
}

int undump_player(struct reading src, struct player *out) {
    int e;
    e = consume_exact("PLAYER", &src); if (e) return -1;
    e = consume_long(&src, &out->id); if (e) return -1;
    e = consume_char(&src, &out->name[64]); if (e) return -1;
    e = consume_long(&src, &out->ranking); if (e) return -1;
    e = consume_long(&src, &out->deadline); if (e) return -1;
    e = consume_long(&src, &out->ping); if (e) return -1;
    e = consume_long(&src, &out->x); if (e) return -1;
    e = consume_long(&src, &out->y); if (e) return -1;
    return 0;
}

int parse_player(struct reading src) {
    struct player tmp;
    int e = undump_player(src, &tmp); if (e) return 0;
    struct player *ent = find_or_create_player(tmp.id);
    ent->id = tmp.id;
    ent->name[64] = tmp.name[64];
    ent->ranking = tmp.ranking;
    ent->deadline = tmp.deadline;
    ent->ping = tmp.ping;
    ent->x = tmp.x;
    ent->y = tmp.y;
    return 1;
}










long get_max_id() {
    long accum = 1;
    for (int i = 0; i < players.count; i++) { accum = MAX(accum, players.buf[i].id); }
    for (int i = 0; i < pieces.count; i++) { accum = MAX(accum, pieces.buf[i].id); }
    for (int i = 0; i < spawners.count; i++) { accum = MAX(accum, spawners.buf[i].id); }
    for (int i = 0; i < enemies.count; i++) { accum = MAX(accum, enemies.buf[i].id); }
    return accum;
}
