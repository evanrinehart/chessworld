struct chessman {
    long id;
    char color; // W or B
    char piece; // P N B R Q K
    long x; // 1 through 8
    long y;
    long rotation; // 0 through 360
    long opacity;  // 0 to 100
};

struct chessman_buffer {
    struct chessman *buf;
    size_t max;
    size_t count;
};

struct player {
    long id;
    char name[64];
    long ranking;
    long deadline;
    long ping;
    long x;
    long y;
};

struct player_buffer {
    struct player *buf;
    size_t max;
    size_t count;
};

struct enemy {
    long id;
    long x;
    long y;
    long tx;
    long ty;
    long param;
    long flip;
    long rng;
};

struct enemy_buffer {
    struct enemy *buf;
    size_t max;
    size_t count;
};

struct spawner {
    long id;
    long x;
    long y;
    long cooldown;
};

struct spawner_buffer {
    struct spawner *buf;
    size_t max;
    size_t count;
};

long get_max_id();

struct player *find_or_create_player(long id);
struct chessman *find_or_create_piece(long id);
struct enemy *find_or_create_enemy(long id);
struct enemy *find_enemy(long id);
struct spawner *find_or_create_spawner(long id);
struct spawner *find_spawner(long id);
struct enemy *get_enemy_at(int x, int y);
struct chessman *get_piece_at(int x, int y);
struct chessman *find_piece(long id);
struct player *find_player(long id);
void delete_player(long id);
void delete_piece(long id);
void delete_enemy(long id);
void spawn_piece(long id, char color, char piece, int x, int y);
void setup_tables();

int parse_piece(struct reading);
int parse_spawner(struct reading);
int parse_enemy(struct reading);
int parse_lock(struct reading);
int parse_player(struct reading);



struct lock {
    struct long_pair id;
    char table[64];
    struct long_pair row_id;
    long player_id;
    long lifetime;
};

struct lock_buffer {
    struct lock *buf;
    size_t max;
    size_t count;
};

void setup_locks(void);
struct lock *find_or_create_lock(struct long_pair id);
struct lock *find_lock(struct long_pair id);
void delete_lock(struct long_pair id);
void dump_lock(struct lock *p);
struct reading dump_lock_to_buffer(struct lock *p);
int undump_lock(struct reading src, struct lock *out);

void setup_players(void);
void setup_pieces(void);
void setup_enemies(void);
void setup_spawners(void);


struct reading dump_piece_to_buffer(struct chessman *p);
struct reading dump_spawner_to_buffer(struct spawner *p);
struct reading dump_enemy_to_buffer(struct enemy *p);
