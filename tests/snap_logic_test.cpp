// Таблица переходов tessera-snap (Super+стрелки).
#include <cstdio>
#include "snap-logic.hpp"

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

using namespace tessera::snap;

int main()
{
    // Свободное окно
    CHECK(next(NONE, KEY_LEFT) == slot(LEFT));
    CHECK(next(NONE, KEY_RIGHT) == slot(RIGHT));
    CHECK(next(NONE, KEY_UP) == slot(MAX));
    CHECK(next(NONE, KEY_DOWN) == minimize());

    // Развёрнутое
    CHECK(next(MAX, KEY_DOWN) == slot(NONE));
    CHECK(next(MAX, KEY_UP) == action_t{});
    CHECK(next(MAX, KEY_LEFT) == slot(LEFT));
    CHECK(next(MAX, KEY_RIGHT) == slot(RIGHT));

    // Половины: противоположная стрелка восстанавливает окно,
    // та же — переносит на соседний монитор.
    CHECK(next(LEFT, KEY_RIGHT) == slot(NONE));
    CHECK(next(RIGHT, KEY_LEFT) == slot(NONE));
    CHECK(next(LEFT, KEY_LEFT) == neighbour(RIGHT));
    CHECK(next(RIGHT, KEY_RIGHT) == neighbour(LEFT));
    CHECK(next(LEFT, KEY_UP) == slot(TL));
    CHECK(next(LEFT, KEY_DOWN) == slot(BL));
    CHECK(next(RIGHT, KEY_UP) == slot(TR));
    CHECK(next(RIGHT, KEY_DOWN) == slot(BR));

    // Четверти
    CHECK(next(TL, KEY_DOWN) == slot(LEFT));
    CHECK(next(BL, KEY_UP) == slot(LEFT));
    CHECK(next(TR, KEY_DOWN) == slot(RIGHT));
    CHECK(next(BR, KEY_UP) == slot(RIGHT));
    CHECK(next(TL, KEY_UP) == slot(MAX));
    CHECK(next(BL, KEY_DOWN) == minimize());
    CHECK(next(TR, KEY_LEFT) == slot(TL));
    CHECK(next(TL, KEY_RIGHT) == slot(TR));
    CHECK(next(BR, KEY_LEFT) == slot(BL));
    CHECK(next(TL, KEY_LEFT) == neighbour(TR));
    CHECK(next(BR, KEY_RIGHT) == neighbour(BL));

    // Верхняя/нижняя половины (их ставит перетаскивание grid)
    CHECK(next(TOP, KEY_DOWN) == slot(NONE));
    CHECK(next(BOTTOM, KEY_UP) == slot(NONE));
    CHECK(next(TOP, KEY_LEFT) == slot(LEFT));

    // Super+Left и Super+Right зеркальны для всех слотов
    for (int s = 0; s <= 9; ++s)
    {
        action_t l = next(s, KEY_LEFT), r = next(mirror(s), KEY_RIGHT);
        CHECK(l.kind == r.kind && l.target == mirror(r.target));
    }

    std::puts("snap-logic: ok");
    return 0;
}
