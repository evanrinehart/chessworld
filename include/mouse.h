#ifndef RAYLIB_H
typedef struct Vector2 {
    float x;
    float y;
} Vector2;
#endif

struct mouse {
    int x;
    int y;
    int dx;
    int dy;
    Vector2 pos;
    Vector2 delta;
    int wheel;
    int buttons[3];
    int motion;
    int click;
    int release;
    int ldown;
    int rdown;
};

struct keyboard {
    int character;
    int letter;
    int tab;
    int backspace;
    int enter;
    int shift;
    int ctrl;
    int alt;
};
