#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include <types.h>
#include <chess.h>

extern struct chessman_buffer pieces;
extern struct player_buffer players;
extern struct spawner_buffer spawners;
extern struct enemy_buffer enemies;

void send_message_to(long id, unsigned char *msg, size_t len);
void send_message_to_all(unsigned char *msg, size_t len);
void send_message_to_almost_all(long id, unsigned char *msg, size_t len);
void disconnect_by_id(long id);

void reset_clock(void);
long long milliseconds_since_reset(void);

int server_parse_piece(unsigned char *buf, size_t len, int echo);
int server_parse_enemy(unsigned char *buf, size_t len, int echo);
int server_parse_spawner(unsigned char *buf, size_t len, int echo);

int load_board(char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(stderr, "load_board: failed to open board file");
        return -1;
    }

    pieces.count = 0;

    char line[256];
    while (fgets(line, 256, file)) {
        int r =
            server_parse_piece((unsigned char *)line, strlen(line)+1, 0) ||
            server_parse_spawner((unsigned char *)line, strlen(line)+1, 0);
        if (r == 0) {
            printf("failed to parse line\n");
            return -1;
        }
    }
    
    fclose(file);
    return 0;
}

void dump_tables() {
    for (int i = 0; i < players.count; i++) {
        struct player *p = &players.buf[i];
        printf("PLAYER %ld \"%s\" %ld %ld %ld %ld\n", p->id, p->name, p->ranking, p->ping, p->x, p->y);
    }
    for (int i = 0; i < pieces.count; i++) {
        struct chessman *p = &pieces.buf[i];
        printf("PIECE %ld %c %c %ld %ld %ld %ld\n", p->id, p->color, p->piece, p->x, p->y, p->rotation, p->opacity);
    }
    for (int i = 0; i < spawners.count; i++) {
        struct spawner *s = &spawners.buf[i];
        printf("SPAWNER %ld %ld %ld %ld\n", s->id, s->x, s->y, s->cooldown);
    }
    for (int i = 0; i < enemies.count; i++) {
        struct enemy *e = &enemies.buf[i];
        printf("ENEMY %ld %ld %ld %ld %ld %ld %ld %ld\n", e->id, e->x, e->y, e->tx, e->ty, e->param, e->flip, e->rng);
    }
}

void dump_tables_to(long id) {
    unsigned char buf[256];
    size_t N;
    for (int i = 0; i < players.count; i++) {
        struct player *p = &players.buf[i];
        N = sprintf((char*)buf,"PLAYER %ld \"%s\" %ld %ld %ld %ld\n", p->id, p->name, p->ranking, p->ping, p->x, p->y);
        send_message_to(id, buf, N+1);
    }
    for (int i = 0; i < pieces.count; i++) {
        struct chessman *p = &pieces.buf[i];
        N = sprintf((char*)buf, "PIECE %ld %c %c %ld %ld %ld %ld\n", p->id, p->color, p->piece, p->x, p->y, p->rotation, p->opacity);
        send_message_to(id, buf, N+1);
    }
    for (int i = 0; i < spawners.count; i++) {
        struct spawner *s = &spawners.buf[i];
        N = sprintf((char*)buf, "SPAWNER %ld %ld %ld %ld\n", s->id, s->x, s->y, s->cooldown);
        send_message_to(id, buf, N+1);
    }
    for (int i = 0; i < enemies.count; i++) {
        struct enemy *e = &enemies.buf[i];
        N = sprintf((char*)buf, "ENEMY %ld %ld %ld %ld %ld %ld %ld %ld\n", e->id, e->x, e->y, e->tx, e->ty, e->param, e->flip, e->rng);
        send_message_to(id, buf, N+1);
    }
}

void send_hello_to(long id) {
    char buf[64];
    size_t N = sprintf(buf, "HELLO %ld", id);
    send_message_to(id, (unsigned char *)buf, N+1);
}

void broadcast_connected(long id) {
    char buf[64];
    size_t N = sprintf(buf, "CONNECTED %ld\n", id);
    send_message_to_all((unsigned char *)buf, N+1);
}

int server_parse_ping(long id, unsigned char *buf, size_t len) {
    if (strcmp((char *)buf, "PING") != 0) return 0;
    send_message_to(id, (unsigned char *)"PONG", 5);
    return 1;
}

int server_parse_eggtimer(long id, unsigned char *buf, size_t len) {
    if (strcmp((char *)buf, "EGGTIMER") != 0) return 0;
    send_message_to_almost_all(id, buf, len);
    return 1;
}

int server_parse_piece(unsigned char *buf, size_t len, int echo) {
    long id, x, y, rotation, opacity;
    char color, piece;

    printf("parse_piece: (%zu) %s\n", len, buf);

    // e.g. PIECE 19 B N 1 1 0
    // FIXME use the undump methods instead
    int n = sscanf((char*)buf, "PIECE %ld %c %c %ld %ld %ld %ld", &id, &color, &piece, &x, &y, &rotation, &opacity);

    if (n < 6) return 0;

    struct chessman *p = find_or_create_piece(id);

    if (p == NULL) return 1;

    p->color = color;
    p->piece = piece;
    p->x = x;
    p->y = y;
    p->rotation = rotation;
    p->opacity = opacity;

    if (echo) send_message_to_all(buf, len);
    return 1;
}

int server_parse_delete_piece(unsigned char *buf, size_t len) {
    long id;
    printf("trying to parse: [%s]\n", buf);
    int n = sscanf((char*)buf, "DELETE PIECE %ld", &id);
    if (n < 1) printf("failed\n");
    if (n < 1) return 0;
    delete_piece(id);
    send_message_to_all(buf, len);
    return 1;
}

int server_parse_delete_enemy(unsigned char *buf, size_t len) {
    long id;
    printf("trying to parse: [%s]\n", buf);
    int n = sscanf((char*)buf, "DELETE ENEMY %ld", &id);
    printf("n = %d\n", n);
    if (n < 1) printf("failed\n");
    if (n < 1) return 0;
    delete_enemy(id);
    send_message_to_all(buf, len);
    return 1;
}

int server_parse_spawner(unsigned char *buf, size_t len, int echo) {
    long id, x, y, cooldown;
    int n = sscanf((char*)buf, "SPAWNER %ld %ld %ld %ld", &id, &x, &y, &cooldown);
    if (n < 4) return 0;
    struct spawner *s = find_or_create_spawner(id);
    if (s == NULL) return 1;
    s->x = x;
    s->y = y;
    s->cooldown = cooldown;
    if (echo) send_message_to_all(buf, len);
    return 1;
}

int server_parse_enemy(unsigned char *buf, size_t len, int echo) {
    long id, x, y, tx, ty, param, flip, rng;
    int n = sscanf((char*)buf, "ENEMY %ld %ld %ld %ld %ld %ld %ld %ld", &id, &x, &y, &tx, &ty, &param, &flip, &rng);
    if (n < 8) return 0;
    struct enemy *e = find_or_create_enemy(id);
    if (e == NULL) return 1;
    e->x = x;
    e->y = y;
    e->tx = tx;
    e->ty = ty;
    e->param = param;
    e->flip = flip;
    e->rng = rng;
    if (echo) send_message_to_all(buf, len);
    return 1;
}

int server_parse_player(unsigned char *buf, size_t len) {
    long id, ranking, ping, x, y;
    char name[64] = "";

    // e.g. PLAYER 3 "Bob" 9000   // set or change name and ranking
    int n = sscanf((char*)buf, "PLAYER %ld \"%63[^\"]\" %ld %ld %ld %ld", &id, name, &ranking, &ping, &x, &y);
    if (n < 3) {
        n = sscanf((char*)buf, "PLAYER %ld \"\" %ld %ld %ld", &id, &ranking, &x, &y);
        if (n < 2) return 0;
        name[0] = 0;
    }

    struct player *p = find_or_create_player(id);
    if (p == NULL) return 1;
    p->ranking = ranking;
    p->ping = ping;
    p->x = x;
    p->y = y;
    strcpy(p->name, name);
    send_message_to_all(buf, len);

    return 1;
}

int app_on_message(long id, unsigned char *msg, size_t len) {
    long long t = milliseconds_since_reset();
    printf("%lld Message arrived from id=%ld of size=%zu\n", t, id, len);

    if (len == 0) return 0;

    // analyze message and update current game state tables
    // e.g. PIECE 19 B N 1 1 0
    // e.g. PIECE 19 _ _ 7 _ _
    // e.g. DELETE PIECE 19
    // e.g. PLAYER 3 "Bob" 9000   // set or change name and ranking

    int r =
        server_parse_piece(msg, len, 1) ||
        server_parse_player(msg, len) ||
        server_parse_delete_piece(msg, len) ||
        server_parse_delete_enemy(msg, len) ||
        server_parse_ping(id, msg, len) ||
        server_parse_eggtimer(id, msg, len) ||
        server_parse_enemy(msg, len, 1) ||
        server_parse_spawner(msg, len, 1);

    if (r==0) {
        printf("but the message was nonsense\n");
        disconnect_by_id(id);
        return 0;
    }

    dump_tables(); printf("\n");

    return 0;
}

int app_on_connect(long id, char *address) {
    long long t = milliseconds_since_reset();
    printf("%lld Connect id=%ld address=%s\n", t, id, address);
    struct player *p = find_or_create_player(id);
    if (p == NULL) {
        printf("%ld rejected\n", id);   
        return 1;
    }

    /* FIXME the server app ought to know about all the connections but
    needs to keep that separate from the PLAYERs which are player facing players
    while shadow players etc would not show up in the PLAYERs table */
    /* alternatively add an invisible flag to the PLAYERs */
    p->ranking = 0;
    p->name[0] = 0;
    p->deadline = 0;
    p->x = 0;
    p->y = 0;
    p->ping = 0;

    send_hello_to(id); // HELLO id
    dump_tables_to(id);
    broadcast_connected(id); // CONNECTED id
    
    dump_tables(); printf("\n");

    return 0;
}

void app_on_disconnect(long id, char *address) {
    long long t = milliseconds_since_reset();
    printf("%lld Disconnect id=%ld address=%s\n", t, id, address);
    delete_player(id);
    char msg[64];
    sprintf((char*)msg, "DISCONNECTED %ld\n", id);
    send_message_to_all((unsigned char*)msg, strlen((char*)msg)+1);

    dump_tables(); printf("\n");
}

int app_on_periodic(void) {
    // check deadlines for players who haven't identified
    return 0;
}

void app_setup(void) {
    reset_clock();

    printf("App setup... ");

    setup_pieces();
    setup_enemies();
    setup_spawners();
    setup_players();
    setup_locks();

    if (load_board("board.dump") < 0) {
        printf("failed to load board, using default\n");
        pieces.count = 0;
        spawn_piece(1, 'W', 'R', 1, 1);
        spawn_piece(2, 'W', 'N', 2, 1);
        spawn_piece(3, 'W', 'B', 3, 1);
        spawn_piece(4, 'W', 'Q', 4, 1);
        spawn_piece(5, 'W', 'K', 5, 1);
        spawn_piece(6, 'W', 'B', 6, 1);
        spawn_piece(7, 'W', 'N', 7, 1);
        spawn_piece(8, 'W', 'R', 8, 1);
        for (int i = 0 ; i < 8; i++) { spawn_piece(11+i, 'W', 'P', i+1, 2); }
        for (int i = 0 ; i < 8; i++) { spawn_piece(21+i, 'B', 'P', i+1, 7); }
        spawn_piece(31, 'B', 'R', 1, 8);
        spawn_piece(32, 'B', 'N', 2, 8);
        spawn_piece(33, 'B', 'B', 3, 8);
        spawn_piece(34, 'B', 'Q', 4, 8);
        spawn_piece(35, 'B', 'K', 5, 8);
        spawn_piece(36, 'B', 'B', 6, 8);
        spawn_piece(37, 'B', 'N', 7, 8);
        spawn_piece(38, 'B', 'R', 8, 8);
    }

    dump_tables();

    printf("done\n");
}

void app_teardown(void) {
    printf("App teardown\n");
    free(pieces.buf);
}
