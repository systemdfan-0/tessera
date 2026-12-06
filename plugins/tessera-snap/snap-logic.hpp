// SPDX-License-Identifier: MIT
// Переходы Super+стрелок в духе Windows. Без зависимостей от Wayfire, чтобы
// проверять таблицу отдельным тестом (tests/snap_logic_test.cpp).
#pragma once

#include <cstdint>

namespace tessera::snap
{
// Слоты как у плагина grid (раскладка цифровой клавиатуры):
//   7 8 9
//   4 5 6
//   1 2 3
// 0 — свободное окно, 5 — развёрнуто на всю рабочую область.
enum slot_t : int
{
    NONE = 0, BL = 1, BOTTOM = 2, BR = 3, LEFT = 4, MAX = 5, RIGHT = 6, TL = 7, TOP = 8, TR = 9,
};

enum key_t
{
    KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN,
};

enum action_kind_t
{
    // Ничего не делать (уже на месте, а соседнего монитора нет).
    ACT_NONE,
    // Перевести окно в слот target на текущем мониторе (NONE = восстановить).
    ACT_SLOT,
    // Перенести окно на соседний монитор в сторону нажатой стрелки и поставить в target.
    ACT_SLOT_ON_NEIGHBOUR,
    // Свернуть окно.
    ACT_MINIMIZE,
};

struct action_t
{
    action_kind_t kind = ACT_NONE;
    int target = NONE;
};

inline bool operator ==(const action_t& a, const action_t& b)
{
    return a.kind == b.kind && a.target == b.target;
}

inline action_t slot(int s)
{
    return {ACT_SLOT, s};
}

inline action_t neighbour(int s)
{
    return {ACT_SLOT_ON_NEIGHBOUR, s};
}

inline action_t minimize()
{
    return {ACT_MINIMIZE, NONE};
}

// Зеркальный слот по горизонтали (лево ↔ право).
inline int mirror(int s)
{
    switch (s)
    {
      case LEFT:
        return RIGHT;

      case RIGHT:
        return LEFT;

      case TL:
        return TR;

      case TR:
        return TL;

      case BL:
        return BR;

      case BR:
        return BL;

      default:
        return s;
    }
}

// Super+Left; Super+Right получается зеркально.
inline action_t on_left(int cur)
{
    switch (cur)
    {
      case NONE:
      case MAX:
      case TOP:
      case BOTTOM:
        return slot(LEFT);

      // Уже слева: прыгаем на правую половину монитора слева (если он есть).
      case LEFT:
        return neighbour(RIGHT);

      case TL:
        return neighbour(TR);

      case BL:
        return neighbour(BR);

      // Справа влево — восстанавливаем окно, как в Windows.
      case RIGHT:
        return slot(NONE);

      // Четверть справа → та же четверть слева.
      case TR:
        return slot(TL);

      case BR:
        return slot(BL);

      default:
        return slot(LEFT);
    }
}

inline action_t on_up(int cur)
{
    switch (cur)
    {
      case NONE:
        return slot(MAX);

      case MAX:
        return {};

      case LEFT:
        return slot(TL);

      case RIGHT:
        return slot(TR);

      case BL:
        return slot(LEFT);

      case BR:
        return slot(RIGHT);

      case TL:
      case TR:
      case TOP:
        return slot(MAX);

      case BOTTOM:
        return slot(NONE);

      default:
        return slot(MAX);
    }
}

inline action_t on_down(int cur)
{
    switch (cur)
    {
      case MAX:
      case TOP:
        return slot(NONE);

      case LEFT:
        return slot(BL);

      case RIGHT:
        return slot(BR);

      case TL:
        return slot(LEFT);

      case TR:
        return slot(RIGHT);

      case NONE:
      case BL:
      case BR:
      case BOTTOM:
        return minimize();

      default:
        return slot(NONE);
    }
}

inline action_t next(int cur, key_t key)
{
    switch (key)
    {
      case KEY_LEFT:
        return on_left(cur);

      case KEY_RIGHT:
      {
        action_t a = on_left(mirror(cur));
        a.target = mirror(a.target);
        return a;
      }

      case KEY_UP:
        return on_up(cur);

      case KEY_DOWN:
        return on_down(cur);
    }

    return {};
}
} // namespace tessera::snap
