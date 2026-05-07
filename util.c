#include <raylib.h>
#include <mouse.h>

struct mouse get_raylib_mouse(void) {
    struct mouse m;
    m.x = GetMouseX();
    m.y = GetMouseY();
    m.pos = (Vector2){m.x, m.y};
    m.delta = GetMouseDelta();
    m.dx = m.delta.x;
    m.dy = m.delta.y;
    m.motion = m.dx || m.dy;
    m.wheel = GetMouseWheelMove();
    m.buttons[0] = IsMouseButtonDown(0);
    m.buttons[1] = IsMouseButtonDown(1);
    m.buttons[2] = IsMouseButtonDown(2);
    m.click = IsMouseButtonPressed(0); 
    m.release = IsMouseButtonReleased(0);
    return m;
}

struct keyboard get_raylib_keyboard(void) {
    struct keyboard kb;
    kb.tab = IsKeyPressed(KEY_TAB);
    kb.backspace = IsKeyPressed(KEY_BACKSPACE);
    kb.enter = IsKeyPressed(KEY_ENTER);
    kb.shift = IsKeyDown(KEY_LEFT_SHIFT);
    kb.ctrl = IsKeyDown(KEY_LEFT_CONTROL);
    kb.alt = IsKeyDown(KEY_LEFT_ALT);
    kb.character = GetCharPressed();
    int k = GetKeyPressed();
    kb.letter = 0;
    if (KEY_A <= k && k <= KEY_Z) kb.letter = 'A' + (k - KEY_A);
    return kb;
}
