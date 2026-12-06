#pragma once

/*
 * Forked from Wayfire's decoration plugin (Wayfire v0.11.0).
 * Copyright (c) 2018 Iliya Bozhinov
 * SPDX-License-Identifier: MIT
 * See LICENSE in this directory for the full license text.
 */

#include <optional>
#include <vector>
#include <wayfire/region.hpp>
#include <linux/input-event-codes.h>
#include "deco-button.hpp"

namespace tessera
{
namespace decor
{
static constexpr uint32_t DECORATION_AREA_RENDERABLE_BIT = (1 << 16);
static constexpr uint32_t DECORATION_AREA_RESIZE_BIT     = (1 << 17);
static constexpr uint32_t DECORATION_AREA_MOVE_BIT = (1 << 18);

/** Different types of areas around the decoration */
enum decoration_area_type_t
{
    DECORATION_AREA_MOVE          = DECORATION_AREA_MOVE_BIT,
    DECORATION_AREA_TITLE         =
        DECORATION_AREA_MOVE_BIT | DECORATION_AREA_RENDERABLE_BIT,
    DECORATION_AREA_BUTTON        = DECORATION_AREA_RENDERABLE_BIT,
    DECORATION_AREA_RESIZE_LEFT   = WLR_EDGE_LEFT | DECORATION_AREA_RESIZE_BIT,
    DECORATION_AREA_RESIZE_RIGHT  = WLR_EDGE_RIGHT | DECORATION_AREA_RESIZE_BIT,
    DECORATION_AREA_RESIZE_TOP    = WLR_EDGE_TOP | DECORATION_AREA_RESIZE_BIT,
    DECORATION_AREA_RESIZE_BOTTOM = WLR_EDGE_BOTTOM | DECORATION_AREA_RESIZE_BIT,
};

/**
 * Represents an area of the decoration which reacts to input events.
 */
struct decoration_area_t
{
  public:
    decoration_area_t(decoration_area_type_t type, wf::geometry_t g);

    decoration_area_t(wf::geometry_t g,
        std::function<void(wf::geometry_t)> damage_callback,
        const decoration_theme_t& theme);

    wf::geometry_t get_geometry() const;
    button_t& as_button();
    decoration_area_type_t get_type() const;

  private:
    decoration_area_type_t type;
    wf::geometry_t geometry{};

    /* For buttons only */
    std::unique_ptr<button_t> button;
};

/** Action which needs to be taken in response to an input event */
enum decoration_layout_action_t
{
    DECORATION_ACTION_NONE                     = 0,
    DECORATION_ACTION_MOVE                     = 1,
    DECORATION_ACTION_RESIZE                   = 2,
    DECORATION_ACTION_CLOSE                    = 3,
    DECORATION_ACTION_TOGGLE_MAXIMIZE          = 4,
    DECORATION_ACTION_MINIMIZE                 = 5,
    DECORATION_ACTION_TOGGLE_MAXIMIZE_VERTICAL = 6,
    DECORATION_ACTION_TOGGLE_MAXIMIZE_HORIZONTAL = 7,
};

class decoration_theme_t;

/**
 * Manages the layout of the decorations: flat buttons flush to the right
 * edge, the title area to their left and resize borders around the window.
 */
class decoration_layout_t
{
  public:
    decoration_layout_t(const decoration_theme_t& theme,
        std::function<void(wf::geometry_t)> damage_callback);

    /** Regenerate layout using the new size */
    void resize(int width, int height);

    /** Update the maximize/restore glyph state of all buttons */
    void set_maximized(bool maximized);

    std::vector<nonstd::observer_ptr<decoration_area_t>> get_renderable_areas();

    wf::regionf_t calculate_region() const;

    struct action_response_t
    {
        decoration_layout_action_t action;
        uint32_t edges;
    };

    action_response_t handle_motion(int x, int y);

    action_response_t handle_press_event(bool pressed = true, uint32_t button = BTN_LEFT);

    void handle_focus_lost();

  private:
    const int titlebar_size;
    const int border_size;
    const int button_width;
    const int button_height;
    const decoration_theme_t& theme;

    std::function<void(wf::geometry_t)> damage_callback;

    std::vector<std::unique_ptr<decoration_area_t>> layout_areas;

    bool is_grabbed = false;
    wf::pointf_t grab_origin;
    std::optional<wf::pointf_t> current_input;
    wf::wl_timer<false> timer;
    bool double_click_at_release = false;

    /** Create buttons in the layout, and return their total geometry */
    wf::geometry_t create_buttons(int width, int height);

    uint32_t calculate_resize_edges() const;
    void update_cursor() const;

    nonstd::observer_ptr<decoration_area_t> find_area_at(std::optional<wf::pointf_t> point);

    void unset_hover(std::optional<wf::pointf_t> position);
    wf::option_wrapper_t<std::string> button_order{"tessera-decor/button_order"};
};
}
}
