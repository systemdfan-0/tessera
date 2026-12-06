// SPDX-License-Identifier: MIT
// tessera-snap: Super+стрелки в духе Windows поверх плагина grid.
//
// Сам плагин только решает, куда должно попасть окно (таблица в snap-logic.hpp),
// а геометрию, анимацию и восстановление прежнего размера делает grid через
// штатный tile_request(). Поэтому перетаскивание к краю (move + grid) и
// клавиатура ведут себя согласованно и хранят одно и то же «оконное» состояние.

#include <wayfire/per-output-plugin.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/core.hpp>
#include <wayfire/output.hpp>
#include <wayfire/output-layout.hpp>
#include <wayfire/option-wrapper.hpp>
#include <wayfire/bindings.hpp>
#include <wayfire/matcher.hpp>
#include <wayfire/toplevel-view.hpp>
#include <wayfire/toplevel.hpp>
#include <wayfire/view-helpers.hpp>
#include <wayfire/window-manager.hpp>
#include <wayfire/workarea.hpp>
#include <wayfire/plugins/grid.hpp>
#include <wayfire/seat.hpp>
#include <wayfire/util.hpp>
#include <memory>

#include <algorithm>
#include <climits>
#include <cstdlib>

#include "snap-logic.hpp"

namespace
{
namespace snap = tessera::snap;

// Текущий слот окна по его краям «прилипания».
int current_slot(wayfire_toplevel_view view)
{
    const uint32_t edges = view->pending_tiled_edges();
    if (edges == 0)
    {
        return snap::NONE;
    }

    const uint32_t s = wf::grid::get_slot_from_tiled_edges(edges);
    // Нестандартный набор краёв (например, только верх) считаем свободным окном.
    return s;
}

// Окно с минимальным размером больше слота grid растянул бы за край экрана
// и на соседнюю половину — в такой слот не ставим.
bool fits(wayfire_toplevel_view view, wf::output_t *output, int slot)
{
    if (slot == snap::NONE)
    {
        return true;
    }

    const auto min = view->toplevel()->get_min_size();
    const auto area = wf::grid::get_slot_dimensions(output, slot);
    const auto geom = view->get_pending_geometry();
    const auto wm   = view->toplevel()->pending().geometry;
    // Рамка декораций (разница между view и toplevel) тоже занимает место.
    const int extra_w = std::max(0, (int)(geom.width - wm.width));
    const int extra_h = std::max(0, (int)(geom.height - wm.height));
    return (min.width <= 0 || min.width + extra_w <= area.width) &&
           (min.height <= 0 || min.height + extra_h <= area.height);
}

// reconfigure = false для окна, которое сразу ставится в слот: геометрию задаст
// grid, а пересчёт размера при переносе успевал отменить прилипание.
void move_to_output(wayfire_toplevel_view view, wf::output_t *out, bool reconfigure)
{
    wf::move_view_to_output(view, out, reconfigure ?
        (uint32_t)(wf::VIEW_TO_OUTPUT_FLAG_RECONFIGURE | wf::VIEW_TO_OUTPUT_FLAG_SAME_WORKSPACE) : 0u);
}

bool fixed_size(wayfire_toplevel_view view)
{
    const auto min = view->toplevel()->get_min_size();
    const auto max = view->toplevel()->get_max_size();
    return min.width > 0 && min.height > 0 && min.width == max.width && min.height == max.height;
}

// Ближайший монитор слева (dir < 0) или справа (dir > 0), перекрывающийся по вертикали.
wf::output_t *neighbour_output(wf::output_t *from, int dir)
{
    const auto g = from->get_layout_geometry();
    wf::output_t *best = nullptr;
    int best_dist = INT_MAX;
    for (auto *o : wf::get_core().output_layout->get_outputs())
    {
        if (o == from)
        {
            continue;
        }

        const auto og = o->get_layout_geometry();
        const bool overlap = og.y < g.y + g.height && g.y < og.y + og.height;
        if (!overlap)
        {
            continue;
        }

        int dist;
        if (dir < 0)
        {
            if (og.x + og.width > g.x)
            {
                continue;
            }

            dist = g.x - (og.x + og.width);
        } else
        {
            if (og.x < g.x + g.width)
            {
                continue;
            }

            dist = og.x - (g.x + g.width);
        }

        if (dist < best_dist)
        {
            best_dist = dist;
            best = o;
        }
    }

    return best;
}
} // namespace

class tessera_snap_output : public wf::per_output_plugin_instance_t
{
    wf::option_wrapper_t<wf::activatorbinding_t> opt_left{"tessera-snap/left"};
    wf::option_wrapper_t<wf::activatorbinding_t> opt_right{"tessera-snap/right"};
    wf::option_wrapper_t<wf::activatorbinding_t> opt_up{"tessera-snap/up"};
    wf::option_wrapper_t<wf::activatorbinding_t> opt_down{"tessera-snap/down"};
    wf::option_wrapper_t<wf::activatorbinding_t> opt_out_left{"tessera-snap/move_output_left"};
    wf::option_wrapper_t<wf::activatorbinding_t> opt_out_right{"tessera-snap/move_output_right"};
    // Окна самой Tessera (Пуск, ПК-настройки, всплывающие панели) нельзя
    // двигать, разворачивать и сворачивать: они делят один app_id, а Пуск
    // бывает не полноэкранным (оконный режим, анимация показа).
    wf::view_matcher_t ignore_views{"tessera-snap/ignore_views"};

    wayfire_toplevel_view target_view()
    {
        if (!output->can_activate_plugin(wf::CAPABILITY_MANAGE_DESKTOP))
        {
            return nullptr;
        }

        auto view = wf::toplevel_cast(wf::get_active_view_for_output(output));
        if (!view || !view->is_mapped() || (view->role != wf::VIEW_ROLE_TOPLEVEL) ||
            view->pending_fullscreen() || view->minimized || ignore_views.matches(view))
        {
            return nullptr;
        }

        return view;
    }

    // Фокус вывода уходит вслед за окном, иначе следующие Super+стрелки
    // сработали бы на старом мониторе. Переключаем его после разбора нажатия:
    // Wayfire сверяет активный вывод перед каждым биндом, и смена фокуса прямо
    // в обработчике отдала бы то же нажатие экземпляру нового монитора.
    wf::wl_idle_call idle_follow;
    void follow(wayfire_toplevel_view view, wf::output_t *out)
    {
        std::weak_ptr<wf::view_interface_t> weak = view->weak_from_this();
        idle_follow.run_once([weak, out] ()
        {
            auto v = wf::toplevel_cast(weak.lock().get());
            if (!v || (v->get_output() != out))
            {
                return;
            }

            wf::get_core().seat->focus_output(out);
            wf::get_core().seat->focus_view(v);
        });
    }

    void place(wayfire_toplevel_view view, wf::output_t *out, int slot)
    {
        if ((slot != snap::NONE) && !fits(view, out, slot))
        {
            return;
        }

        if (out != view->get_output())
        {
            move_to_output(view, out, slot == snap::NONE);
            follow(view, out);
        }

        wf::get_core().default_wm->tile_request(view, wf::grid::get_tiled_edges_for_slot(slot));
    }

    bool handle(snap::key_t key)
    {
        auto view = target_view();
        if (!view)
        {
            return false;
        }

        const int cur = current_slot(view);
        const snap::action_t act = snap::next(cur, key);
        if (fixed_size(view) && (act.kind != snap::ACT_MINIMIZE))
        {
            // Диалоги фиксированного размера не растягиваем, но Super+Down сворачивает.
            return true;
        }

        switch (act.kind)
        {
          case snap::ACT_NONE:
            break;

          case snap::ACT_MINIMIZE:
            wf::get_core().default_wm->minimize_request(view, true);
            break;

          case snap::ACT_SLOT:
            if (act.target != cur)
            {
                place(view, output, act.target);
            }

            break;

          case snap::ACT_SLOT_ON_NEIGHBOUR:
            if (auto *o = neighbour_output(output, key == snap::KEY_LEFT ? -1 : 1))
            {
                place(view, o, act.target);
            }

            break;
        }

        return true;
    }

    bool move_output(int dir)
    {
        auto view = target_view();
        if (!view)
        {
            return false;
        }

        auto *o = neighbour_output(output, dir);
        if (!o)
        {
            return true;
        }

        const int cur = current_slot(view);
        move_to_output(view, o, cur == snap::NONE);
        follow(view, o);
        if (cur != snap::NONE)
        {
            // На новом мониторе — в тот же слот (половина остаётся половиной).
            wf::get_core().default_wm->tile_request(view, wf::grid::get_tiled_edges_for_slot(cur));
        }

        return true;
    }

    wf::activator_callback on_left = [this] (auto) { return handle(snap::KEY_LEFT); };
    wf::activator_callback on_right = [this] (auto) { return handle(snap::KEY_RIGHT); };
    wf::activator_callback on_up = [this] (auto) { return handle(snap::KEY_UP); };
    wf::activator_callback on_down = [this] (auto) { return handle(snap::KEY_DOWN); };
    wf::activator_callback on_out_left = [this] (auto) { return move_output(-1); };
    wf::activator_callback on_out_right = [this] (auto) { return move_output(1); };

  public:
    void init() override
    {
        output->add_activator(opt_left, &on_left);
        output->add_activator(opt_right, &on_right);
        output->add_activator(opt_up, &on_up);
        output->add_activator(opt_down, &on_down);
        output->add_activator(opt_out_left, &on_out_left);
        output->add_activator(opt_out_right, &on_out_right);
    }

    void fini() override
    {
        output->rem_binding(&on_left);
        output->rem_binding(&on_right);
        output->rem_binding(&on_up);
        output->rem_binding(&on_down);
        output->rem_binding(&on_out_left);
        output->rem_binding(&on_out_right);
    }
};

DECLARE_WAYFIRE_PLUGIN(wf::per_output_plugin_t<tessera_snap_output>);
