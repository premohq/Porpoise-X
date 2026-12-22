/* Porpoise UI - the in-game menu as Playtendoh's launcher looks: its theme's
 * colours, and a design for each of its layouts (Playtendoh's
 * port/app/menu_design.h and menu_designs.h, which draw its other sides').
 *   Classic  the sheet at the screen's left edge (ui_app_ingame.cpp)
 *   Orbit    its dial, the quick actions around it and the game in its middle
 *   Console  the Wii: bands across the screen's top and foot, the quick
 *            actions and the list as pills between them. The GameCube, which
 *            had no menu over a game: the machine with its disc in it
 * Every shape is drawn here; the discs and covers are the player's own files.
 * What's in the menu, its rows and what they do, is ui_app_ingame.cpp's.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <algorithm>
#include <cmath>
#include <ctime>

#include "ui_app.hpp"
#include "ui_app_common.hpp"
#include "ui_i18n.hpp"

namespace porpoise::ui
{
using namespace look;

namespace
{
float lightness(Color c)
{
    const auto linear = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * linear(c.r) + 0.7152f * linear(c.g) + 0.0722f * linear(c.b);
}

Color mix(Color a, Color b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

Color at_alpha(Color c, float a)
{
    c.a = a;
    return c;
}

/* A filled circle, or its edge */
void disc(Gfx &g, float cx, float cy, float r, Color c)
{
    g.panel(cx - r, cy - r, r * 2, r * 2, c, 1, r);
}
void ring(Gfx &g, float cx, float cy, float r, Color c, float thick)
{
    g.panel(cx - r, cy - r, r * 2, r * 2, at_alpha(c, 0), 1, r, c, thick);
}

/* Christmas mode's, as Playtendoh's app/festive.h has them: the same lights and flakes, in the same places */
int g_festive = 0;
constexpr float kLightSpan = 240, kLightSag = 13;
float wire_y(float x)
{
    const float along = std::fmod(x, kLightSpan) / kLightSpan;
    return 2 + 4 * kLightSag * along * (1 - along);
}

/* A soft shadow under a box: thin layers, so no edge of one shows */
void shadow(Gfx &g, float x, float y, float w, float h, float radius, int depth, float strength = 1)
{
    for (int i = depth * 3; i >= 1; --i)
        g.panel(x - float(i) * 1.6f, y - float(i) + 5, w + float(i) * 3.2f, h + float(i) * 2.6f, rgba(0x000000, 0.016f * strength), 1,
                radius + float(i) * 1.6f);
}

/* A picture filling a circle, what doesn't fit cut off */
void round_picture(Gfx &g, Texture *t, float cx, float cy, float r, float along)
{
    float uv[4] = {0, 0, 1, 1};
    const float have = float(t->width) / float(std::max(1, t->height));
    if (have > 1)
    {
        uv[0] = (1 - 1 / have) * 0.5f;
        uv[2] = uv[0] + 1 / have;
    }
    else
    {
        uv[1] = (1 - have) * along;
        uv[3] = uv[1] + have;
    }
    g.image_part(t, cx - r, cy - r, r * 2, r * 2, uv, kWhite, r);
}
} // namespace

/* Playtendoh's menu_canvas.h: Side()'s colours, Themed()'s from the theme's when its session gave them, and Night(),
 * the same at night: for what is dark on every theme. */
App::EcColours App::ec_colours(bool night) const
{
    const bool wii = wii_side_colour();
    EcColours c;
    c.title = rgba(0xF5F7FB);
    c.copy = rgba(0xF5F7FB, 179.0f / 255.0f);
    c.faint = rgba(0xF5F7FB, 117.0f / 255.0f);
    c.accent = rgba(wii ? 0x3FCFF0 : 0x6F6CFF);
    c.accent_ink = rgba(0x05070D);
    c.row = rgba(0xFFFFFF, 14.0f / 255.0f);
    c.edge = rgba(0xFFFFFF, 26.0f / 255.0f);
    c.sheet = rgba(0x0C1120, 238.0f / 255.0f);
    c.foot = rgba(0x080B14, 246.0f / 255.0f);
    c.wash = kWhite;
    c.bad = rgba(0xFF7272);
    const auto token = [&](const char *name, Color &into) {
        const auto found = ecam_look_.colours.find(name);
        if (found != ecam_look_.colours.end())
            into = found->second;
    };
    Color text = c.title;
    token("text", text);
    const bool light = lightness(text) < 0.5f;
    if (night && light)
    {
        /* the darker accent a light theme has, lifted to read on the dark */
        c.accent = mix(mix(rgba(0x000000), c.accent, 0.7f), kWhite, 0.28f);
        return c;
    }
    c.light = light;
    if (light)
    {
        c.accent = mix(rgba(0x000000), c.accent, 0.7f);
        c.accent_ink = lightness(c.accent) < 0.6f ? kWhite : c.accent_ink;
    }
    c.title = text;
    c.wash = at_alpha(text, 1);
    token("text-2", c.copy);
    token("text-3", c.faint);
    token("glass", c.row);
    token("glass-edge", c.edge);
    token("bad", c.bad);
    if (ecam_look_.colours.count("ink-0") && ecam_look_.colours.count("ink-1") && ecam_look_.colours.count("ink-2"))
    {
        const auto &ink = ecam_look_.colours;
        c.sheet = at_alpha(mix(ink.at("ink-1"), ink.at("ink-2"), 0.3f), 238.0f / 255.0f);
        c.foot = at_alpha(ink.at("ink-0"), 246.0f / 255.0f);
    }
    return c;
}

App::EcDesign App::ec_design() const
{
    return ecam_look_.design == 1 ? EcDesign::Orbit
           : ecam_look_.design == 2 ? (wii_side_colour() ? EcDesign::Bands : EcDesign::Disc)
                                    : EcDesign::Classic;
}

/* Where each design has the list, the words under it, the hints, and what is shown beside the list while it's there */
App::EcPlan App::ec_plan(bool beside) const
{
    switch (ec_design())
    {
    case EcDesign::Orbit:
        return {696, 520, 262, 862, 56, 60, EcFocus::Pill, 688, 896, 640, 688, 998, 1100, 1264, 262, 632, 600};
    case EcDesign::Bands:
        if (beside)
            return {160, 700, 344, 852, 58, 68, EcFocus::Tile, 160, 926, 1000, 160, 1006, 1600, 900, 336, 860, 530};
        return {460, 1000, 344, 852, 58, 68, EcFocus::Tile, 160, 926, 1000, 160, 1006, 1600, 900, 336, 860, 530};
    case EcDesign::Disc:
        return {140, 600, 580, 900, 52, 56, EcFocus::Lamp, 140, 936, 600, 140, 1010, 600, 880, 130, 960, 820};
    default:
        return {64, 576, 388, 916, 56, 60, EcFocus::Bar, 64, 942, 576, 64, 996, 576, 1000, 120, 840, 840};
    }
}

/* The quick actions' icons, as Playtendoh's menu_canvas.h has them */
void App::ec_tile_icon(int which, float ix, float iy, Color ink) const
{
    Gfx &g = *g_;
    const float thick = 2.4f;
    if (which == 0)
        g.glyph(Glyph::Arrow, ix, iy, 22, ink, kPi * 0.5f);
    else if (which == 1)
    {
        /* a disk: its body with a cut corner, the label and the shutter */
        const float bx[6] = {-12, 7, 12, 12, -12, -12}, by[6] = {-12, -12, -7, 12, 12, -12};
        for (int k = 0; k < 5; ++k)
            g.line(ix + bx[k], iy + by[k], ix + bx[k + 1], iy + by[k + 1], thick, ink);
        g.panel(ix - 6 - thick / 2, iy - 12 - thick / 2, 11 + thick, 7 + thick, at_alpha(ink, 0), 1, 0, ink, thick);
        g.panel(ix - 7 - thick / 2, iy + 2 - thick / 2, 14 + thick, 10 + thick, at_alpha(ink, 0), 1, 0, ink, thick);
    }
    else if (which == 2)
    {
        /* an arrow down into a tray */
        g.line(ix, iy - 13, ix, iy + 4, thick, ink);
        g.line(ix - 7, iy - 3, ix, iy + 4, thick, ink);
        g.line(ix + 7, iy - 3, ix, iy + 4, thick, ink);
        g.line(ix - 12, iy + 3, ix - 12, iy + 12, thick, ink);
        g.line(ix - 12, iy + 12, ix + 12, iy + 12, thick, ink);
        g.line(ix + 12, iy + 12, ix + 12, iy + 3, thick, ink);
    }
    else
    {
        /* an arrow round, back to the start: three quarters of a circle, its head at the top */
        constexpr int kArc = 18;
        const float ar = 12;
        for (int k = 0; k < kArc; ++k)
        {
            const float a0 = -kPi * 0.5f + 1.5f * kPi * float(k) / kArc, a1 = -kPi * 0.5f + 1.5f * kPi * float(k + 1) / kArc;
            g.line(ix + ar * std::cos(a0), iy + ar * std::sin(a0), ix + ar * std::cos(a1), iy + ar * std::sin(a1), thick, ink);
        }
        g.line(ix, iy - ar, ix - 6, iy - ar - 5, thick, ink);
        g.line(ix, iy - ar, ix - 6, iy - ar + 5, thick, ink);
    }
}

/* Reset held: a ring round it fills, as a held row's does */
void App::ec_hold_ring(float x, float y, float radius, Color c) const
{
    if (ec_hold_ < 0)
        return;
    const float progress = std::min(1.0f, float((time_ - ec_hold_) / 0.6));
    constexpr int kSegments = 40;
    for (int s = 0; s < kSegments && float(s + 1) / kSegments <= progress; ++s)
    {
        const float a0 = -kPi * 0.5f + 2 * kPi * float(s) / kSegments, a1 = -kPi * 0.5f + 2 * kPi * float(s + 1) / kSegments;
        g_->line(x + radius * std::cos(a0), y + radius * std::sin(a0), x + radius * std::cos(a1), y + radius * std::sin(a1), 3, c);
    }
}

const char *App::ec_tile_name(int which)
{
    static const char *const kNames[kEcTiles] = {"Resume", "Save State", "Load State", "Reset"};
    return kNames[std::clamp(which, 0, kEcTiles - 1)];
}

/* The chips: the console, and Running */
void App::ec_chips(const EcColours &c, float x, float y) const
{
    Gfx &g = *g_;
    const float r = 10 * ecam_look_.corners;
    const std::string sys = wii_side_colour() ? "WII" : "GAMECUBE";
    const float chip = 24 + 22 + g.measure(Font::SemiBold, 18, sys) + 1.5f * float(sys.size());
    g.panel(x, y, chip, 34, with_alpha(c.accent, 0.16f), 1, r);
    g.panel(x + 12, y + 10, 14, 14, c.accent, 1, 4 * ecam_look_.corners);
    g.text_mid(Font::SemiBold, 18, x + 34, y + 17, c.accent, Align::Left, sys, 1.5f);
    const std::string running = tr("RUNNING");
    const float chip2 = 24 + g.measure(Font::SemiBold, 18, running) + 1.5f * float(running.size());
    g.panel(x + chip + 8, y, chip2, 34, with_alpha(c.wash, 22.0f / 255.0f), 1, r);
    g.text_mid(Font::SemiBold, 18, x + chip + 20, y + 17, c.copy, Align::Left, running, 1.5f);
}

/* The game's disc: GameTDB's picture of it, else a plain one under its cover. turn: radians */
void App::ec_disc(const EcColours &c, float cx, float cy, float r, float turn)
{
    Gfx &g = *g_;
    if (!ecam_media_tried_)
    {
        ecam_media_tried_ = true;
        if (!ecam_look_.media.empty())
            ecam_media_tex_ = g.texture_file(ecam_look_.media, 512);
    }
    if (ecam_media_tex_ && ecam_media_tex_->width > 0)
    {
        const float k = r * 1.41421356f;
        Corner at[4];
        for (int i = 0; i < 4; ++i)
        {
            const float a = turn + kPi * (float(i) * 0.5f - 0.75f);
            at[i] = {cx + k * std::cos(a), cy + k * std::sin(a), 1};
        }
        g.quad3d(ecam_media_tex_, at, r * 2, r * 2, kWhite, r, false, false);
        return;
    }
    disc(g, cx, cy, r, rgba(0xC9CCD6));
    Texture *const cover = menu_game_ ? cover_of(*menu_game_) : nullptr;
    if (cover && cover->width > 0)
        round_picture(g, cover, cx, cy, r * 0.95f, 0.2f);
    else
        disc(g, cx, cy, r * 0.95f, c.accent);
    disc(g, cx, cy, r * 0.36f, rgba(0xDFE2EA));
    ring(g, cx, cy, r * 0.27f, rgba(0x8E93A3, 0.8f), 1.5f);
    disc(g, cx, cy, r * 0.13f, rgba(0x0B0D14));
    ring(g, cx, cy, r, kWhite, 1.2f);
    /* light across it */
    const float a = turn + 0.7f;
    for (const float side : {0.0f, kPi})
        for (int i = -3; i <= 3; ++i)
        {
            const float b = a + side + float(i) * 0.05f;
            g.line(cx + std::cos(b) * r * 0.4f, cy + std::sin(b) * r * 0.4f, cx + std::cos(b) * r * 0.92f, cy + std::sin(b) * r * 0.92f, 9,
                   rgba(0xFFFFFF, 0.035f));
        }
}

/* Orbit: the launcher's dial, as tall as the screen, its middle off the left edge; the quick actions around it, the
 * one in focus at its pointer, the game in its middle. The list is beside it. */
void set_ecam_festive(int festive)
{
    g_festive = std::clamp(festive, 0, 2);
}

void draw_ecam_lights(Gfx &g, double time)
{
    if (!g_festive)
        return;
    const Color wire = rgba(0x2B4A38), colours[] = {rgba(0xE5404C), rgba(0xFFC94D), rgba(0x2FA866), rgba(0x4D9FFF)};
    for (float x = 0; x < 1920; x += 20)
        g.line(x, wire_y(x), x + 20, wire_y(x + 20), 2, wire);
    for (int i = 0; i < 32; ++i)
    {
        const float x = 30 + float(i) * 60, y = wire_y(x);
        const float light = g_festive == 2 ? 1.0f : 0.62f + 0.38f * float(std::sin(time * 1.4 + i * 2.4));
        const Color c = colours[i % 4];
        g.blob(x, y + 11, 60, 60, with_alpha(c, 0.5f * light));
        g.panel(x - 3, y - 1, 6, 6, wire, 1, 1.5f);
        g.panel(x - 5, y + 4, 10, 15, mix(mix(c, rgba(0x000000), 0.3f), c, light), 1, 5);
        g.panel(x - 2.5f, y + 7, 3, 5, rgba(0xFFFFFF, 0.35f + 0.4f * light), 1, 1.5f);
    }
}

void draw_ecam_snow(Gfx &g, double time)
{
    if (!g_festive)
        return;
    const auto fraction = [](float x) { return x - std::floor(x); };
    const float t = g_festive == 2 ? 0.0f : float(time);
    for (int i = 0; i < 72; ++i)
    {
        const float n = float(i), a = fraction(std::sin(n * 12.9898f) * 43758.547f), b = fraction(std::sin(n * 78.233f) * 12543.21f),
                    c = fraction(std::sin(n * 39.425f) * 24634.63f), depth = float(i % 3) * 0.5f;
        const float x = a * 1960 - 20 + std::sin(t * (0.3f + 0.3f * c) + n) * (14 + 18 * depth);
        const float y = std::fmod(t * (22 + 34 * depth + 12 * c) + b * 1140, 1140.0f) - 30;
        disc(g, x, y, i % 9 == 4 ? (18 + 10 * c) * 0.25f : (4 + 4 * depth + 2 * c) / 2, rgba(0xFFFFFF, 0.4f + 0.4f * depth));
    }
}

void App::ec_draw_orbit(const EcColours &c, float t, double dt)
{
    Gfx &g = *g_;
    constexpr float cx = 90, cy = 540, radius = 500, at = 350, hub = 238;
    const Color night = rgba(0x0B0F18);
    /* the shade: darkest beside the dial, clear of the game at the right */
    g.set_layer(0, 0, t);
    g.panel(-20, -20, 1960, 1120, rgba(0x04060C, 0.3f), 1, 0);
    /* (half a pixel over each other: their edges are soft) */
    g.panel_across(-20, -20, 700, 1120, with_alpha(night, 0.94f), with_alpha(night, 0.94f));
    g.panel_across(679.5f, -20, 880, 1120, with_alpha(night, 0.94f), with_alpha(night, 0));

    g.set_layer(-(radius + cx) * (1 - t), 0, 1);
    for (int i = 10; i >= 1; --i)
        disc(g, cx + at, cy, 60.0f + float(i) * 26, with_alpha(c.accent, 0.011f));
    disc(g, cx, cy, radius, rgba(0x121826));
    ring(g, cx, cy, radius, rgba(0xFFFFFF, 0.095f), 1.5f);
    ec_turn_ += (float(ec_tile_) - ec_turn_) *
                (ec_turned_ && !settings_->reduced_motion ? 1.0f - std::exp(-11.0f * float(std::clamp(dt, 0.0, 0.1))) : 1.0f);
    ec_turned_ = true;
    /* its marks, turning with it */
    constexpr float kStep = 0.4625f; /* radians between two quick actions */
    for (int i = -40; i <= 40; ++i)
    {
        const float a = float(i) * kStep / 6 - ec_turn_ * kStep + std::round(ec_turn_) * kStep;
        if (std::fabs(a) > 1.5f)
            continue;
        const bool major = i % 6 == 0;
        const float from = radius - (major ? 26.0f : 16.0f), to = radius - 8;
        g.line(cx + std::cos(a) * from, cy + std::sin(a) * from, cx + std::cos(a) * to, cy + std::sin(a) * to, 2,
               rgba(0xFFFFFF, major ? 0.25f : 0.11f));
    }
    for (int i = 0; i < kEcTiles; ++i)
    {
        const float away = float(i) - ec_turn_, a = away * kStep;
        if (std::fabs(a) > 1.45f)
            continue;
        const float x = cx + std::cos(a) * at, y = cy + std::sin(a) * at;
        const bool pointed = i == ec_tile_, focused = pointed && ec_on_tiles_ && !ec_open_;
        const float near = std::clamp(1 - std::fabs(away), 0.0f, 1.0f), iy = y - 12 - 6 * near, r = 32 + 6 * near;
        disc(g, x, iy, r, focused ? c.accent : rgba(0xFFFFFF, pointed ? 0.15f : 0.07f));
        ec_tile_icon(i, x, iy, focused ? c.accent_ink : pointed ? c.title : c.copy);
        g.text_mid(Font::SemiBold, 18, x, iy + r + 19, pointed ? c.title : c.copy, Align::Center,
                   look::fit(g, Font::SemiBold, 18, tr(ec_tile_name(i)), 118));
        if (focused && i == kEcTiles - 1)
            ec_hold_ring(x, iy, r + 6, c.title);
    }
    /* the pointer, at three o'clock: its ring, and the way on to the list */
    const Color pointer = ec_on_tiles_ && !ec_open_ ? c.accent : with_alpha(c.accent, 0.44f);
    ring(g, cx + at, cy, 78, pointer, 3);
    g.glyph(Glyph::Arrow, cx + at + 101, cy, 24, pointer, kPi * 0.5f);
    /* its middle: the game, its own disc when there is a picture of it */
    disc(g, cx, cy, hub, night);
    ec_disc(c, cx, cy, hub - 12, settings_->reduced_motion ? 0.0f : float(std::fmod(time_ * 0.12, 2.0 * kPi)));
    ring(g, cx, cy, hub, rgba(0xFFFFFF, 0.095f), 1.5f);

    g.set_layer(40 * (1 - t), 0, t);
    constexpr float x = 688;
    ec_chips(c, x, 84);
    g.text_mid(Font::SemiBold, 40, x, 156, c.title, Align::Left,
               look::fit(g, Font::SemiBold, 40, menu_game_ ? menu_game_->title : std::string(), 900));
    g.text_mid(Font::Regular, 20, x, 202, c.copy, Align::Left, look::fit(g, Font::Regular, 20, ecam_details_, 700));
    g.panel(x, 236, 540, 1, rgba(0xFFFFFF, 0.11f), 1, 0);
}

/* The Wii: a band across the top with the game's disc, its name and the time, one across the foot with what the focus
 * does and the hints, and between them the quick actions and the list as pills over the game */
void App::ec_draw_bands(const EcColours &c, float t)
{
    Gfx &g = *g_;
    g.set_layer(0, 0, t);
    g.panel(-20, -20, 1960, 1120, rgba(0x04060C, c.light ? 0.5f : 0.62f), 1, 0);
    const Color band = at_alpha(c.sheet, 0.97f);
    constexpr float kTop = 172, kFoot = 884;

    g.set_layer(0, -(kTop + 30) * (1 - t), 1);
    for (int i = 0; i < 8; ++i)
        g.panel(-20, kTop, 1960, 4.0f + float(i) * 4, rgba(0x000000, 0.035f), 1, 0);
    g.panel(-20, -20, 1960, kTop + 20, band, 1, 0);
    g.panel(-20, kTop - 4, 1960, 4, c.accent, 1, 0);
    ec_disc(c, 160 + 58, kTop * 0.5f - 2, 58, settings_->reduced_motion ? 0.0f : float(std::fmod(time_ * 0.35, 2.0 * kPi)));
    constexpr float tx = 160 + 116 + 36;
    ec_chips(c, tx, 22);
    g.text_mid(Font::SemiBold, 38, tx, 86, c.title, Align::Left,
               look::fit(g, Font::SemiBold, 38, menu_game_ ? menu_game_->title : std::string(), 1180));
    g.text_mid(Font::Regular, 20, tx, 130, c.copy, Align::Left, look::fit(g, Font::Regular, 20, ecam_details_, 1180));
    char clock[16] = "";
    const std::time_t now = std::time(nullptr);
    if (const std::tm *local = std::localtime(&now))
        std::strftime(clock, sizeof clock, "%H:%M", local);
    g.text_mid(Font::SemiBold, 44, 1760, kTop * 0.5f, c.title, Align::Right, clock);

    g.set_layer(0, (1080 - kFoot + 30) * (1 - t), 1);
    for (int i = 0; i < 8; ++i)
        g.panel(-20, kFoot - 4.0f - float(i) * 4, 1960, 8.0f + float(i) * 4, rgba(0x000000, 0.035f), 1, 0);
    g.panel(-20, kFoot, 1960, 1080 - kFoot + 20, band, 1, 0);
    g.panel(-20, kFoot, 1960, 4, c.accent, 1, 0);

    /* the quick actions: a pill each */
    g.set_layer(0, 0, t);
    constexpr float w = 382, h = 92, gap = 24, y = 212, x0 = 160;
    for (int i = 0; i < kEcTiles; ++i)
    {
        const bool on = !ec_open_ && ec_on_tiles_ && i == ec_tile_;
        const float grow = on ? 4.0f : 0.0f, x = x0 + float(i) * (w + gap) - 6 - grow, bw = w + grow * 2, by = y - grow, bh = h + grow * 2;
        shadow(g, x, by, bw, bh, bh / 2, 3);
        if (on)
            g.panel(x - 7, by - 7, bw + 14, bh + 14, with_alpha(c.accent, 0.35f), 1, bh / 2 + 7);
        g.panel(x, by, bw, bh, band, 1, bh / 2, on ? c.accent : c.edge, on ? 4.0f : 1.5f);
        g.panel(x, by, bw, bh, c.row, 1, bh / 2);
        const std::string name = look::fit(g, Font::SemiBold, 26, tr(ec_tile_name(i)), w - 130);
        const float words = g.measure(Font::SemiBold, 26, name), left = x + (bw - words - 46) * 0.5f;
        ec_tile_icon(i, left + 14, by + bh * 0.5f, on ? c.accent : c.title);
        g.text_mid(Font::SemiBold, 26, left + 46, by + bh * 0.5f, c.title, Align::Left, name);
        if (on && i == kEcTiles - 1)
            ec_hold_ring(left + 14, by + bh * 0.5f, 24, c.accent);
    }
}

/* The GameCube: the machine from above, the game's disc turning in it; on its way out, the disc comes up */
void App::ec_draw_disc(const EcColours &c, float t, bool leaving)
{
    Gfx &g = *g_;
    const float corner = ecam_look_.corners;
    constexpr float mx = 96, my = 20, mw = 688, cx = mx + mw / 2, cy = 190, r = 122;
    g.set_layer(0, 0, t);
    g.panel(-20, -20, 1960, 1120, rgba(0x04060C, 0.28f), 1, 0);
    g.panel_across(0, 0, 1240, 1080, rgba(0x04060C, 0.69f), rgba(0x04060C, 0));

    g.set_layer(0, 1080 * (1 - t), 1);
    shadow(g, mx, my, mw, 1200, 40 * corner, 6, 1.4f);
    g.panel(mx, my, mw, 1200, rgba(0x1B1930, 0.985f), 0.72f, 40 * corner, rgba(0xFFFFFF, 0.12f), 1);
    /* its lid's round, open: the well, its lip and the light round it */
    disc(g, cx, cy, r + 26, rgba(0x000000, 0.35f));
    ring(g, cx, cy, r + 26, rgba(0xFFFFFF, 0.10f), 1.5f);
    disc(g, cx, cy, r + 14, rgba(0x0B0A16));
    ring(g, cx, cy, r + 14, with_alpha(leaving ? c.bad : c.accent, 0.75f), 2.5f);
    const float held = leaving && ec_hold_ >= 0 ? std::min(1.0f, float((time_ - ec_hold_) / 0.6)) : 0.0f;
    const float lift = 1 - (1 - held) * (1 - held);
    for (int i = 6; i >= 1; --i)
        disc(g, cx, cy + 4 + 14 * lift, r + float(i) * (2 + 3 * lift), rgba(0x000000, 0.05f));
    ec_disc(c, cx, cy - 10 * lift, r * (1 + 0.1f * lift),
            settings_->reduced_motion ? 0.0f : float(std::fmod(time_ * 0.6, 2.0 * kPi)));
    /* its power light */
    const Color light = leaving ? c.bad : c.accent;
    disc(g, mx + mw - 40, my + 38, 10, with_alpha(light, 0.25f));
    disc(g, mx + mw - 40, my + 38, 5, light);

    ec_chips(c, 140, 354);
    g.text_mid(Font::SemiBold, 34, 140, 416, c.title, Align::Left,
               look::fit(g, Font::SemiBold, 34, menu_game_ ? menu_game_->title : std::string(), 600));
    g.text_mid(Font::Regular, 20, 140, 452, c.faint, Align::Left, look::fit(g, Font::Regular, 20, ecam_details_, 600));
    /* the quick actions: the machine's keys, pressed in a little by the focus */
    for (int i = 0; i < kEcTiles; ++i)
    {
        const float step = 608.0f / float(kEcTiles), x = 136 + step * float(i) + 5, y = 478, kw = step - 10, kh = 56;
        const bool on = !ec_open_ && ec_on_tiles_ && i == ec_tile_;
        const float down = on ? 3.0f : 0.0f;
        g.panel(x, y + 5, kw, kh, rgba(0x000000, 0.69f), 1, 12 * corner);
        g.panel(x, y + down, kw, kh, on ? c.accent : rgba(0x34314F), 0.8f, 12 * corner, rgba(0xFFFFFF, 0.08f), 1);
        ec_tile_icon(i, x + kw / 2, y + down + kh / 2, on ? c.accent_ink : c.title);
        if (on && i == kEcTiles - 1)
            ec_hold_ring(x + kw / 2, y + down + kh / 2, 22, c.accent_ink);
        g.text_mid(Font::SemiBold, 18, x + kw / 2, y + kh + 22, on ? c.title : c.faint, Align::Center,
                   look::fit(g, Font::SemiBold, 18, tr(ec_tile_name(i)), step - 8));
    }
}
} // namespace porpoise::ui
