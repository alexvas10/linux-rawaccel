#pragma once

#include <QColor>
#include <QList>
#include <QPalette>
#include <QString>

// Colours for the whole GUI. Files use the same XML format as the Windows
// version, so themes can be shared between the two.
struct ColorScheme {
    QString name;

    QColor chart_background, chart_foreground;
    QColor primary, secondary;
    QColor mouse_movement;
    QColor field, on_field, on_focused_field;
    QColor edited_field, on_edited_field;
    QColor button_face, button_border;
    QColor control, control_border, on_control;
    QColor disabled_control, on_disabled_control;
    QColor background, on_background;
    QColor surface;
    QColor menu_background, menu_selected_border, menu_selected;
    QColor check_box_background, check_box_border, check_box_hover, check_box_checked;

    bool gradient_check_boxes = false;
    bool gradient_buttons     = false;

    QPalette palette() const;
    QString  styleSheet() const;

    static ColorScheme light();
    static ColorScheme lightStreamer();
    static ColorScheme dark();
    static ColorScheme darkStreamer();
    static ColorScheme accentedDark();
};

namespace ThemeFiles {

// ~/.config/rawaccel/themes
QString directory();

// Loads every theme in `dir`. If it doesn't exist yet, creates it with the
// built-in themes. Files that can't be read are skipped.
QList<ColorScheme> load(const QString& dir = directory());

bool save(const ColorScheme& scheme, const QString& path);

// Returns false if the file isn't a valid theme.
bool read(const QString& path, ColorScheme& scheme);

} // namespace ThemeFiles
