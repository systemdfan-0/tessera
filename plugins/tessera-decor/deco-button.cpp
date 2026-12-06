/*
 * Forked from Wayfire's decoration plugin (Wayfire v0.11.0).
 * Copyright (c) 2018 Iliya Bozhinov
 * SPDX-License-Identifier: MIT
 * See LICENSE in this directory for the full license text.
 */

#include "deco-button.hpp"
#include "deco-theme.hpp"
#include <wayfire/opengl.hpp>
#include <wayfire/plugins/common/cairo-util.hpp>

#include <cmath>

#define HOVERED  1.0
#define NORMAL   0.0
#define PRESSED -1.0

namespace tessera
{
namespace decor
{
button_t::button_t(const decoration_theme_t& t, std::function<void()> damage) :
    theme(t), damage_callback(damage)
{}

void button_t::set_button_type(button_type_t type)
{
    this->type = type;
    this->hover.animate(0, 0);
    update_texture();
    add_idle_damage();
}

button_type_t button_t::get_button_type() const
{
    return this->type;
}

void button_t::set_maximized(bool maximized)
{
    if (this->is_maximized == maximized)
    {
        return;
    }

    this->is_maximized = maximized;
    update_texture();
    add_idle_damage();
}

void button_t::set_hover(bool is_hovered)
{
    this->is_hovered = is_hovered;
    if (!this->is_pressed)
    {
        if (is_hovered)
        {
            this->hover.animate(HOVERED);
        } else
        {
            this->hover.animate(NORMAL);
        }
    }

    add_idle_damage();
}

void button_t::set_pressed(bool is_pressed)
{
    this->is_pressed = is_pressed;
    if (is_pressed)
    {
        this->hover.animate(PRESSED);
    } else
    {
        this->hover.animate(is_hovered ? HOVERED : NORMAL);
    }

    add_idle_damage();
}

void button_t::render(const wf::scene::render_instruction_t& data, wf::geometry_t geometry)
{
    const double scale = data.target.scale;
    if (std::fabs(scale - current_scale) > 1e-3)
    {
        current_scale = scale;
        update_texture();
    }

    data.pass->add_texture(button_texture.get_texture(), data.target, geometry, data.damage);
    if (this->hover.running())
    {
        add_idle_damage();
    }
}

void button_t::update_texture()
{
    decoration_theme_t::button_state_t state = {
        .width  = 1.0 * theme.get_button_width(),
        .height = 1.0 * theme.get_title_height(),
        .border = 1.0,
        .hover_progress = hover,
        .maximized = is_maximized,
        .scale = (current_scale > 0.0) ? current_scale : 1.0,
    };

    auto surface = theme.get_button_surface(type, state);
    this->button_texture = wf::owned_texture_t{surface};
    cairo_surface_destroy(surface);
}

void button_t::add_idle_damage()
{
    this->idle_damage.run_once([=] ()
    {
        this->damage_callback();
        update_texture();
    });
}

button_t::~button_t()
{}
} // namespace decor
}
