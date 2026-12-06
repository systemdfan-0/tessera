/*
 * Forked from Wayfire's decoration plugin (Wayfire v0.11.0).
 * Copyright (c) 2018 Iliya Bozhinov
 * SPDX-License-Identifier: MIT
 * See LICENSE in this directory for the full license text.
 */

#include "deco-theme.hpp"
#include <wayfire/core.hpp>
#include <wayfire/opengl.hpp>

#include <algorithm>
#include <cmath>

namespace tessera
{
namespace decor
{
decoration_theme_t::decoration_theme_t()
{}

int decoration_theme_t::get_title_height() const
{
    return title_height;
}

int decoration_theme_t::get_border_size() const
{
    return border_size;
}

int decoration_theme_t::get_button_width() const
{
    return std::max(1, (int)button_width);
}

int decoration_theme_t::get_title_left_padding() const
{
    return 12;
}

void decoration_theme_t::set_buttons(button_type_t flags)
{
    button_flags = flags;
}

namespace
{
/** Wayfire's render pass blends premultiplied colours; option colours are straight alpha. */
wf::color_t premultiplied(wf::color_t c)
{
    return {c.r * c.a, c.g * c.a, c.b * c.a, c.a};
}
}

void decoration_theme_t::render_background(const wf::scene::render_instruction_t& data,
    wf::geometry_t rectangle, bool active) const
{
    const wf::color_t color = premultiplied(active ? active_color : inactive_color);
    data.pass->add_rect(color, data.target, rectangle, data.damage);

    const int border = border_size;
    if (border > 0 && rectangle.width > 0 && rectangle.height > 0)
    {
        const wf::color_t bc = premultiplied(border_color);
        const double bw = std::min<double>(border, rectangle.width);
        const double bh = std::min<double>(border, rectangle.height);

        // Frame around the whole window. The content surface is drawn on top
        // of the middle part, so only the margin ring stays visible.
        data.pass->add_rect(bc, data.target,
            {rectangle.x, rectangle.y, rectangle.width, bh}, data.damage);
        data.pass->add_rect(bc, data.target,
            {rectangle.x, rectangle.y + rectangle.height - bh, rectangle.width, bh},
            data.damage);
        data.pass->add_rect(bc, data.target,
            {rectangle.x, rectangle.y, bw, rectangle.height}, data.damage);
        data.pass->add_rect(bc, data.target,
            {rectangle.x + rectangle.width - bw, rectangle.y, bw, rectangle.height},
            data.damage);
    }

    const int accent = accent_height;
    if (active && accent > 0 && rectangle.width > 0)
    {
        // Metro accent: a thin strip along the very top edge of the title bar.
        data.pass->add_rect(premultiplied(accent_color), data.target,
            {rectangle.x, rectangle.y, rectangle.width, std::min<double>(accent, rectangle.height)},
            data.damage);
    }
}

cairo_surface_t*decoration_theme_t::render_text(std::string text,
    int width, int height, bool active) const
{
    const auto format = CAIRO_FORMAT_ARGB32;
    auto surface = cairo_image_surface_create(format,
        std::max(width, 0), std::max(height, 0));

    if ((width <= 0) || (height <= 0))
    {
        return surface;
    }

    // The surface is already in physical pixels; derive the output scale from
    // the title height so that padding and font size follow the output.
    const double scale = std::max(1.0, (double)height / std::max(1, (int)title_height));
    const double padding = get_title_left_padding() * scale;

    auto cr = cairo_create(surface);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    PangoFontDescription *font_desc =
        pango_font_description_from_string(((std::string)font).c_str());
    pango_font_description_set_absolute_size(font_desc,
        std::max(1, (int)font_size) * scale * PANGO_SCALE);
    pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);

    PangoLayout *layout = pango_cairo_create_layout(cr);
    pango_layout_set_font_description(layout, font_desc);
    pango_layout_set_text(layout, text.c_str(), -1);
    pango_layout_set_single_paragraph_mode(layout, TRUE);
    pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
    pango_layout_set_alignment(layout, PANGO_ALIGN_LEFT);
    const int available = std::max(1, width - (int)padding);
    pango_layout_set_width(layout, available * PANGO_SCALE);

    PangoRectangle ink;
    PangoRectangle logical;
    pango_layout_get_pixel_extents(layout, &ink, &logical);

    const double alpha = active ? 1.0 : 0.6;
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
    const double y = std::max(0.0, (height - logical.height) / 2.0);
    cairo_move_to(cr, padding, y);
    pango_cairo_show_layout(cr, layout);

    pango_font_description_free(font_desc);
    g_object_unref(layout);
    cairo_destroy(cr);

    return surface;
}

cairo_surface_t*decoration_theme_t::get_button_surface(button_type_t button,
    const button_state_t& state) const
{
    const double scale = (state.scale > 0.0) ? state.scale : 1.0;
    const int width  = std::max(1, (int)std::lround(state.width * scale));
    const int height = std::max(1, (int)std::lround(state.height * scale));

    cairo_surface_t *button_surface = cairo_image_surface_create(
        CAIRO_FORMAT_ARGB32, width, height);

    auto cr = cairo_create(button_surface);

    /* Clear the button background */
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_rectangle(cr, 0, 0, width, height);
    cairo_fill(cr);

    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    const double progress = std::clamp(state.hover_progress, -1.0, 1.0);
    if (std::fabs(progress) > 1e-3)
    {
        double r = 1.0;
        double g = 1.0;
        double b = 1.0;
        double a = 0.0;

        if (button == BUTTON_CLOSE)
        {
            if (progress > 0.0)
            {
                // close hover: Metro red
                r = 0xE8 / 255.0;
                g = 0x11 / 255.0;
                b = 0x23 / 255.0;
                a = progress;
            } else
            {
                // close pressed: darker red
                r = 0xA3 / 255.0;
                g = 0x0F / 255.0;
                b = 0x1B / 255.0;
                a = -progress;
            }
        } else if (progress > 0.0)
        {
            a = 0.10 * progress;
        } else
        {
            a = 0.18 * (-progress);
        }

        cairo_set_source_rgba(cr, r, g, b, std::clamp(a, 0.0, 1.0));
        cairo_rectangle(cr, 0, 0, width, height);
        cairo_fill(cr);
    }

    /* Draw the white glyph, 1 px lines at the output scale */
    const double box   = 10.0 * scale;
    const double line  = std::max(1.0, 1.0 * scale);
    const double cx    = width / 2.0;
    const double cy    = height / 2.0;
    const double half  = box / 2.0;

    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);
    cairo_set_line_width(cr, line);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);

    switch (button)
    {
      case BUTTON_CLOSE:
        cairo_move_to(cr, cx - half, cy - half);
        cairo_line_to(cr, cx + half, cy + half);
        cairo_move_to(cr, cx + half, cy - half);
        cairo_line_to(cr, cx - half, cy + half);
        cairo_stroke(cr);
        break;

      case BUTTON_TOGGLE_MAXIMIZE:
        if (state.maximized)
        {
            // restore: two offset squares
            const double side = 7.0 * scale;
            const double off  = 3.0 * scale;
            cairo_rectangle(cr, cx - half + off, cy - half, side, side);
            cairo_stroke(cr);
            cairo_rectangle(cr, cx - half, cy - half + off, side, side);
            cairo_stroke(cr);
        } else
        {
            cairo_rectangle(cr, cx - half, cy - half, box, box);
            cairo_stroke(cr);
        }

        break;

      case BUTTON_MINIMIZE:
        cairo_move_to(cr, cx - half, cy);
        cairo_line_to(cr, cx + half, cy);
        cairo_stroke(cr);
        break;

      default:
        break;
    }

    cairo_destroy(cr);

    return button_surface;
}
}
}
