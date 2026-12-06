#pragma once

/*
 * Forked from Wayfire's decoration plugin (Wayfire v0.11.0).
 * Copyright (c) 2018 Iliya Bozhinov
 * SPDX-License-Identifier: MIT
 * See LICENSE in this directory for the full license text.
 */

#include <wayfire/scene-render.hpp>
#include <wayfire/util.hpp>
#include <wayfire/opengl.hpp>
#include <wayfire/render-manager.hpp>
#include <wayfire/util/duration.hpp>
#include <wayfire/plugins/common/cairo-util.hpp>

#include <cairo.h>
#include <pango/pango.h>
#include <pango/pangocairo.h>

namespace tessera
{
namespace decor
{
class decoration_theme_t;

enum button_type_t
{
    BUTTON_CLOSE           = 1 << 0,
    BUTTON_TOGGLE_MAXIMIZE = 1 << 1,
    BUTTON_MINIMIZE        = 1 << 2,
};

/**
 * A flat, full-height window button. The glyph is drawn with cairo at the
 * output scale so that 1 px lines stay 1 physical pixel on HiDPI outputs.
 */
class button_t
{
  public:
    button_t(const decoration_theme_t& theme,
        std::function<void()> damage_callback);

    ~button_t();
    button_t(const button_t &) = delete;
    button_t(button_t &&) = delete;
    button_t& operator =(const button_t&) = delete;
    button_t& operator =(button_t&&) = delete;

    /** Set the type of the button and the icon it displays. */
    void set_button_type(button_type_t type);

    /** @return The type of the button */
    button_type_t get_button_type() const;

    /** Set whether the window is maximized (shows the restore glyph). */
    void set_maximized(bool maximized);

    /** Set the button hover state. */
    void set_hover(bool is_hovered);

    /** Set whether the button is pressed or not. */
    void set_pressed(bool is_pressed);

    /**
     * Render the button at the given geometry, in logical coordinates.
     */
    void render(const wf::scene::render_instruction_t& data, wf::geometry_t geometry);

  private:
    const decoration_theme_t& theme;

    /* Whether the button needs repaint */
    button_type_t type = BUTTON_CLOSE;
    wf::owned_texture_t button_texture;

    bool is_hovered = false;
    bool is_pressed = false;
    bool is_maximized = false;
    double current_scale = -1.0;

    /* The shade of button background to use. */
    wf::animation::simple_animation_t hover{wf::create_option(100)};

    std::function<void()> damage_callback;
    wf::wl_idle_call idle_damage;

    /** Damage button the next time the main loop goes idle */
    void add_idle_damage();

    /** Redraw the button surface and store it as a texture */
    void update_texture();
};
}
}
