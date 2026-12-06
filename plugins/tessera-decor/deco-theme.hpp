#pragma once

/*
 * Forked from Wayfire's decoration plugin (Wayfire v0.11.0).
 * Copyright (c) 2018 Iliya Bozhinov
 * SPDX-License-Identifier: MIT
 * See LICENSE in this directory for the full license text.
 */

#include <wayfire/render-manager.hpp>
#include <wayfire/scene-render.hpp>
#include <wayfire/option-wrapper.hpp>
#include "deco-button.hpp"

namespace tessera
{
namespace decor
{
/**
 * Manages the outlook of the Tessera window decorations: flat Metro title
 * bars, button colours, the accent strip and the window border.
 */
class decoration_theme_t
{
  public:
    decoration_theme_t();

    /** @return The available height for displaying the title */
    int get_title_height() const;
    /** @return The available border for resizing */
    int get_border_size() const;
    /** @return The width of a single flat window button */
    int get_button_width() const;
    /** @return Left padding of the title text */
    int get_title_left_padding() const;

    /** Set the flags for buttons */
    void set_buttons(button_type_t flags);
    button_type_t button_flags;

    /**
     * Fill the given rectangle with the background, border and (for active
     * windows) the accent strip.
     */
    void render_background(const wf::scene::render_instruction_t& data,
        wf::geometry_t rectangle, bool active) const;

    /**
     * Render the given text on a cairo_surface_t with the given size.
     * The caller is responsible for freeing the memory afterwards.
     */
    cairo_surface_t *render_text(std::string text, int width, int height, bool active) const;

    struct button_state_t
    {
        /** Button width, in logical pixels */
        double width;
        /** Button height, in logical pixels */
        double height;
        /** Button outline size, in logical pixels */
        double border;
        /** Progress of button hover, in range [-1, 1].
         * Negative numbers are usually used for pressed state. */
        double hover_progress;
        /** Whether the window is maximized (restore glyph) */
        bool maximized = false;
        /** Output scale, for HiDPI-crisp glyphs */
        double scale = 1.0;
    };

    /**
     * Get the icon for the given button.
     * The caller is responsible for freeing the memory afterwards.
     */
    cairo_surface_t *get_button_surface(button_type_t button,
        const button_state_t& state) const;

  private:
    wf::option_wrapper_t<std::string> font{"tessera-decor/font"};
    wf::option_wrapper_t<int> font_size{"tessera-decor/font_size"};
    wf::option_wrapper_t<int> title_height{"tessera-decor/title_height"};
    wf::option_wrapper_t<int> button_width{"tessera-decor/button_width"};
    wf::option_wrapper_t<int> border_size{"tessera-decor/border_size"};
    wf::option_wrapper_t<int> accent_height{"tessera-decor/accent_height"};
    wf::option_wrapper_t<wf::color_t> active_color{"tessera-decor/active_color"};
    wf::option_wrapper_t<wf::color_t> inactive_color{"tessera-decor/inactive_color"};
    wf::option_wrapper_t<wf::color_t> accent_color{"tessera-decor/accent_color"};
    wf::option_wrapper_t<wf::color_t> border_color{"tessera-decor/border_color"};
};
}
}
