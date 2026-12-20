// SPDX-License-Identifier: GPL-3.0-or-later
// System › Display on Hyprland, where there is no KWin for libkscreen to
// talk to: the screens are read with `hyprctl -j monitors all`, a change
// is applied with `hyprctl keyword monitor` and written to the
// screen block of ~/.config/raye-hyprland/user.conf so it survives a restart.
#pragma once

#include <KScreen/Types>
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace HyprlandDisplay
{
// The configuration `hyprctl -j monitors all` describes; null when the
// text is not a list of monitors.
KScreen::ConfigPtr configFromMonitors(const QByteArray &json);
// What follows "monitor = " for one screen: "eDP-1,1920x1080@60.00,0x0,1.25".
// A mode the screen does not list goes as a modeline Hyprland can start.
QString monitorRule(const KScreen::OutputPtr &output);
// VESA CVT reduced blanking v2 timings for a mode, as Hyprland's modeline
// takes them: "<MHz> <h> <hsync start> <hsync end> <h total> <v> ... +hsync
// -vsync". Empty for a size or rate that makes no sense.
QString modeline(const QSize &size, double hz);
// The text of user.conf with the screen block of `rules` in place of the
// one Raye wrote before (or added at the end); the person's own lines stay.
QString mergeScreenBlock(const QString &existing, const QStringList &rules);
// Reads the screens from the running Hyprland; null when it does not answer.
KScreen::ConfigPtr read();
// Applies every screen to the running Hyprland and saves them; false when
// Hyprland refuses a rule.
bool apply(const KScreen::ConfigPtr &config);
}
