#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <limits.h>
#include <signal.h>
#include <sys/time.h>

#include <types.h>
#include <chess.h>

#define MAX(A,B) ((A) > (B) ? (A) : (B))

volatile sig_atomic_t interrupted = 0;

void handle_sigint(int sig) {
    interrupted = 1;
}

unsigned char message_outbuf[1024];

int online = 0;
int connecting = 0;
long my_player_id = 0;
long my_generator = 1;

int net_connect(char *hostname, int port);
void net_send(unsigned char *msg, size_t len);
void net_disconnect(void);
int net_poll(void (*on_connect)(void), void (*on_disconnect)(void), void (*on_message)(unsigned char *buf, size_t len), int timeout);

extern struct chessman_buffer pieces;
extern struct player_buffer players;
extern struct spawner_buffer spawners;
extern struct enemy_buffer enemies;
extern struct lock_buffer locks;




long shifted_square(long x) {
    return (21 * x + 1) % 10000;
}

int coinflip(long *g) {
    *g = shifted_square(*g);
    return *g < 5000;
}




struct lock *find_locked_piece_by(struct long_pair row_id) {
    for (int i = 0; i < locks.count; i++) {
        struct lock *l = &locks.buf[i];
        if (strcmp(l->table, "PIECE") && EQ_LONG_PAIR(l->row_id, row_id)) return l;
    }
    return NULL;
}

void dispatch(struct reading msg, int parse_now(struct reading src)) {
    printf("dispatching msg size=%zu data=%s\n", msg.len, msg.buf);
}

void broadcast_spawner(struct spawner *s) {
    struct reading msg = dump_spawner_to_buffer(s);
    if (msg.buf == NULL) { fprintf(stderr, "dump to buffer failed, out of space\n"); return; }
    net_send(msg.buf, msg.len);
}

void broadcast_enemy(struct enemy *s) {
    struct reading msg = dump_enemy_to_buffer(s);
    if (msg.buf == NULL) { fprintf(stderr, "dump to buffer failed, out of space\n"); return; }
    net_send(msg.buf, msg.len);
}

void broadcast_piece(struct chessman *p) {
    struct reading msg = dump_piece_to_buffer(p);
    if (msg.buf == NULL) { fprintf(stderr, "dump to buffer failed, out of space\n"); return; }
    net_send(msg.buf, msg.len);
}

void broadcast_delete_piece(struct chessman *p) {
    char buf[64];
    size_t N = sprintf(buf, "DELETE PIECE %ld", p->id);
    net_send(buf, N+1);
}

int parse_delete_piece(struct reading msg) {
    long id;
    int n = sscanf(msg.buf, "DELETE PIECE %ld", &id);
    if (n == 1) {
        delete_piece(id);
        return 1;
    }
    return 0;
}

int parse_delete_enemy(struct reading msg) {
    long id;
    int n = sscanf(msg.buf, "DELETE ENEMY %ld", &id);
    if (n == 1) {
        delete_enemy(id);
        return 1;
    }
    return 0;
}

int parse_hello(struct reading msg) {
    long id;
    int n = sscanf(msg.buf, "HELLO %ld", &id);
    if (n == 1) {
        my_player_id = id;
        return 1;
    }
    return 0;
}

int parse_connected(struct reading msg) {
    long id;
    int n = sscanf(msg.buf, "CONNECTED %ld", &id);
    if (n == 1) {
        if (id == my_player_id) {
            online = 1;
            connecting = 0;
        }
        return 1;
    }
    return 0;
}

int parse_disconnected(struct reading msg) {
    long id;
    int n = sscanf(msg.buf, "DISCONNECTED %ld", &id);
    if (n == 1) {
        delete_player(id);
        return 1;
    }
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
    for (int i = 0; i < locks.count; i++) {
        struct lock *l = &locks.buf[i];
        printf("LOCK (%ld,%ld) %s (%ld,%ld) %ld %ld \n", l->id.a, l->id.b, l->table, l->row_id.a, l->row_id.b, l->player_id, l->lifetime);
    }

    printf("\n");
}

void on_connect() {
    pieces.count = 0;
    players.count = 0;
    spawners.count = 0;
    enemies.count = 0;
    locks.count = 0;

    // but we're still connecting and not officially online
}

void on_disconnect() {
    online = 0;
    connecting = 0;

    my_player_id = 0;
    players.count = 0;
}

void on_message(unsigned char *buf, size_t len) {
    struct reading msg = {buf, len};

    printf("got message: %s\n", buf);

    int ok =
        parse_hello(msg) || // gives us a player ID
        parse_player(msg) ||
        parse_piece(msg) ||
        parse_delete_piece(msg) ||
        parse_delete_enemy(msg) ||
        parse_enemy(msg) ||
        parse_spawner(msg) ||
        parse_lock(msg) ||
        parse_connected(msg) ||
        parse_disconnected(msg) ||
        0;

    dump_tables();

    if (!ok) printf("unrecognized message %s\n", buf);
}

void random_knight_move(long *g, int *dx, int *dy) {
    if (coinflip(g)) {*dx = 2; *dy = 1;}
    else {*dy = 2; *dx = 1;}
    if (coinflip(g)) {*dx *= -1;}
    if (coinflip(g)) {*dy *= -1;}
}

int is_on_board(int x, int y) {
    return 1 <= x && x <= 8 && 1 <= y && y <= 8;
}

int main(int argc, char *argv[]) {

    signal(SIGINT, handle_sigint);

    setup_players();
    setup_pieces();
    setup_enemies();
    setup_spawners();
    setup_locks();

    net_connect("localhost", 9912);
    connecting = 1;

    int counter = 0;

    while ((connecting || online) && !interrupted) {
        net_poll(on_connect, on_disconnect, on_message, 10);

        //if (players.count == 1) continue; // I'm alone so game is frozen

        for (int i=0; i < enemies.count; i++) {
            struct enemy *e = &enemies.buf[i];
            if (e->param < 1000) {
                e->param += 10;
                if (e->param >= 1000) {
                    struct enemy tmp = *e;
                    tmp.param = 1000;
                    tmp.x = e->tx;
                    tmp.y = e->ty;
                    broadcast_enemy(&tmp);
                    struct chessman *p = get_piece_at(e->tx, e->ty);
                    if (p) {
                        broadcast_delete_piece(p);
                    }
                }
                else if (e->param % 200 == 0) {
                    //broadcast_enemy(e);
                }
            }
            else {
                e->param += 10;
                if (e->param >= 8000) {
                    struct enemy tmp = *e;
                    int dx, dy;
                    long G = e->rng;
                    do { random_knight_move(&G, &dx, &dy); } while (!is_on_board(e->x + dx, e->y + dy));
                    tmp.param = 0;
                    tmp.tx = e->x + dx;
                    tmp.ty = e->y + dy;
                    tmp.rng = G;
                    tmp.flip = tmp.tx > e->x;
                    broadcast_enemy(&tmp);
                }
                else if (e->param % 200 == 0) {
                    //broadcast_enemy(e);
                }
            }
        }

        const int max_enemy = 4;

        if (enemies.count >= max_enemy) continue;

        // spawner behavior, frozen when enemies >= max_enemy
        for (int i=0; i < spawners.count; i++) {
            struct spawner *s = &spawners.buf[i];
            if (s->cooldown > 0) {
                if (enemies.count < max_enemy) s->cooldown--;
                if (s->cooldown == 0) {

                    if (enemies.count < max_enemy) {
                        struct enemy e;
                        e.id = get_max_id() + 1;
                        e.x = s->x;
                        e.y = s->y;
                        e.tx = s->x;
                        e.ty = s->y;
                        e.param = 8000;
                        e.flip = 1;
                        e.rng = rand() % 10000;
                        broadcast_enemy(&e);
                    }

                    struct spawner tmp = *s;
                    tmp.cooldown = 1000;
                    broadcast_spawner(&tmp);
                }
                else if (s->cooldown % 100 == 0) {
                    broadcast_spawner(s);
                }
            }
        }

    }

    if (online) {
        for (int i=0; i < enemies.count; i++) {
            struct enemy *e = &enemies.buf[i];
            broadcast_enemy(e);
        }
        net_poll(NULL,NULL,NULL,0);
        net_disconnect();
        net_poll(NULL,NULL,NULL,0);
    }

}
