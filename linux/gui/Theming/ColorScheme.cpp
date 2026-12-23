#include "Theming/ColorScheme.hpp"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cstdio>

namespace {

struct ColorEntry { const char* element; QColor ColorScheme::* member; };

// Element names and order as written by the Windows version
const ColorEntry COLORS[] = {
    {"ChartBackground",    &ColorScheme::chart_background},
    {"ChartForeground",    &ColorScheme::chart_foreground},
    {"Primary",            &ColorScheme::primary},
    {"Secondary",          &ColorScheme::secondary},
    {"MouseMovement",      &ColorScheme::mouse_movement},
    {"Field",              &ColorScheme::field},
    {"OnField",            &ColorScheme::on_field},
    {"OnFocusedField",     &ColorScheme::on_focused_field},
    {"EditedField",        &ColorScheme::edited_field},
    {"OnEditedField",      &ColorScheme::on_edited_field},
    {"ButtonFace",         &ColorScheme::button_face},
    {"ButtonBorder",       &ColorScheme::button_border},
    {"Control",            &ColorScheme::control},
    {"ControlBorder",      &ColorScheme::control_border},
    {"OnControl",          &ColorScheme::on_control},
    {"DisabledControl",    &ColorScheme::disabled_control},
    {"OnDisabledControl",  &ColorScheme::on_disabled_control},
    {"Background",         &ColorScheme::background},
    {"OnBackground",       &ColorScheme::on_background},
    {"Surface",            &ColorScheme::surface},
    {"MenuBackground",     &ColorScheme::menu_background},
    {"MenuSelectedBorder", &ColorScheme::menu_selected_border},
    {"MenuSelected",       &ColorScheme::menu_selected},
    {"CheckBoxBackground", &ColorScheme::check_box_background},
    {"CheckBoxBorder",     &ColorScheme::check_box_border},
    {"CheckBoxHover",      &ColorScheme::check_box_hover},
    {"CheckBoxChecked",    &ColorScheme::check_box_checked},
};

struct FlagEntry { const char* element; bool ColorScheme::* member; };

const FlagEntry FLAGS[] = {
    {"UseAccentGradientsForCheckboxes", &ColorScheme::gradient_check_boxes},
    {"UseAccentGradientsForButtons",    &ColorScheme::gradient_buttons},
};

} // namespace

ColorScheme ColorScheme::light() {
    ColorScheme s;
    s.name                 = "Light Theme";
    s.primary              = QColor(0, 0, 255);
    s.secondary            = QColor(255, 165, 0);
    s.chart_background     = Qt::white;
    s.chart_foreground     = Qt::black;
    s.mouse_movement       = QColor(192, 0, 0);
    s.field                = Qt::white;
    s.on_focused_field     = QColor(16, 16, 16);
    s.on_field             = QColor(64, 64, 64);
    s.edited_field         = QColor(250, 235, 215);
    s.on_edited_field      = QColor(169, 169, 169);
    s.button_face          = QColor(225, 225, 225);
    s.button_border        = QColor(173, 173, 173);
    s.control              = QColor(240, 240, 240);
    s.control_border       = QColor(122, 122, 122);
    s.on_control           = QColor(64, 64, 64);
    s.disabled_control     = QColor(238, 238, 238);
    s.on_disabled_control  = QColor(128, 128, 128);
    s.background           = Qt::white;
    s.on_background        = QColor(64, 64, 64);
    s.surface              = QColor(240, 240, 240);
    s.menu_background      = QColor(227, 227, 227);
    s.menu_selected_border = QColor(0, 120, 215);
    s.menu_selected        = QColor(179, 215, 243);
    s.check_box_checked    = QColor(83, 100, 190);
    s.check_box_border     = QColor(0, 120, 215);
    s.check_box_hover      = QColor(113, 166, 207);
    s.check_box_background = QColor(196, 227, 250);
    return s;
}

ColorScheme ColorScheme::lightStreamer() {
    ColorScheme s = light();
    s.name             = "Light Streamer Theme";
    s.chart_background = QColor(0, 128, 0);
    s.chart_foreground = Qt::white;
    return s;
}

ColorScheme ColorScheme::dark() {
    ColorScheme s;
    s.name                 = "Dark Theme";
    s.primary              = QColor(147, 110, 227);
    s.secondary            = QColor(223, 185, 136);
    s.mouse_movement       = QColor(237, 103, 103);
    s.chart_background     = QColor(57, 57, 57);
    s.chart_foreground     = QColor(234, 234, 234);
    s.field                = QColor(81, 81, 81);
    s.on_focused_field     = QColor(240, 240, 240);
    s.on_field             = QColor(184, 184, 184);
    s.edited_field         = QColor(116, 101, 31);
    s.on_edited_field      = QColor(232, 227, 222);
    s.button_face          = QColor(100, 100, 100);
    s.button_border        = QColor(128, 128, 128);
    s.control              = QColor(64, 64, 64);
    s.control_border       = QColor(128, 128, 128);
    s.on_control           = QColor(234, 234, 234);
    s.disabled_control     = QColor(126, 126, 126);
    s.on_disabled_control  = QColor(211, 211, 211);
    s.background           = QColor(57, 57, 57);
    s.on_background        = QColor(234, 234, 234);
    s.surface              = QColor(48, 48, 48);
    s.menu_background      = QColor(48, 48, 48);
    s.menu_selected_border = QColor(64, 64, 64);
    s.menu_selected        = QColor(77, 77, 77);
    s.check_box_checked    = QColor(184, 184, 184);
    s.check_box_background = QColor(87, 87, 87);
    s.check_box_border     = QColor(102, 102, 102);
    s.check_box_hover      = QColor(135, 135, 135);
    return s;
}

ColorScheme ColorScheme::darkStreamer() {
    ColorScheme s = dark();
    s.name             = "Dark Streamer Theme";
    s.chart_background = QColor(0, 128, 0);
    s.chart_foreground = Qt::white;
    return s;
}

ColorScheme ColorScheme::accentedDark() {
    ColorScheme s = dark();
    s.name                 = "Accented Dark Theme";
    s.button_face          = QColor(147, 110, 227);
    s.control_border       = QColor(223, 185, 136);
    s.check_box_border     = QColor(223, 185, 136);
    s.gradient_check_boxes = true;
    s.gradient_buttons     = true;
    return s;
}

QPalette ColorScheme::palette() const {
    QPalette p(button_face, background);
    p.setColor(QPalette::Window,          background);
    p.setColor(QPalette::WindowText,      on_background);
    p.setColor(QPalette::Base,            field);
    p.setColor(QPalette::AlternateBase,   surface);
    p.setColor(QPalette::Text,            on_field);
    p.setColor(QPalette::PlaceholderText, on_disabled_control);
    p.setColor(QPalette::Button,          button_face);
    p.setColor(QPalette::ButtonText,      on_control);
    p.setColor(QPalette::ToolTipBase,     surface);
    p.setColor(QPalette::ToolTipText,     on_background);
    p.setColor(QPalette::Highlight,       menu_selected);
    p.setColor(QPalette::HighlightedText, on_control);
    p.setColor(QPalette::Disabled, QPalette::Base,       disabled_control);
    p.setColor(QPalette::Disabled, QPalette::Text,       on_disabled_control);
    p.setColor(QPalette::Disabled, QPalette::WindowText, on_disabled_control);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, on_disabled_control);
    return p;
}

QString ColorScheme::styleSheet() const {
    auto c = [](const QColor& col) { return col.name(QColor::HexArgb); };
    auto fill = [&](const QColor& from, const QColor& to, bool gradient) {
        if (!gradient) return c(from);
        return QString("qlineargradient(x1:0, y1:1, x2:1, y2:0, stop:0 %1, stop:1 %2)")
            .arg(c(from), c(to));
    };

    QString css;
    css += QString("QLineEdit, QPlainTextEdit, QSpinBox, QComboBox, QListWidget"
                   " { background: %1; color: %2; border: 1px solid %3; }")
               .arg(c(field), c(on_field), c(control_border));
    css += QString("QLineEdit:focus, QPlainTextEdit:focus { color: %1; }").arg(c(on_focused_field));
    css += QString("QLineEdit[edited=\"true\"] { background: %1; color: %2; }")
               .arg(c(edited_field), c(on_edited_field));
    css += QString("QLineEdit:disabled, QSpinBox:disabled, QPlainTextEdit[readOnly=\"true\"]"
                   " { background: %1; color: %2; }")
               .arg(c(disabled_control), c(on_disabled_control));

    css += QString("QPushButton { background: %1; color: %2; border: 1px solid %3; padding: 4px 12px; }")
               .arg(gradient_buttons ? fill(button_face, secondary, true) : c(button_face),
                    c(on_control), c(button_border));
    css += QString("QToolButton#sectionTitle { background: transparent; color: %1; border: none; }")
               .arg(c(on_background));
    css += QString("QPushButton:hover { border-color: %1; }").arg(c(menu_selected_border));
    css += QString("QPushButton:disabled { background: %1; }").arg(c(disabled_control));

    css += QString("QCheckBox::indicator { width: 11px; height: 11px; border: 1px solid %1; background: %2; }")
               .arg(c(check_box_border), c(check_box_background));
    css += QString("QCheckBox::indicator:hover { background: %1; }").arg(c(check_box_hover));
    css += QString("QCheckBox::indicator:checked { background: %1; }")
               .arg(fill(check_box_checked, primary, gradient_check_boxes));

    css += QString("QMenuBar, QMenu { background: %1; color: %2; }").arg(c(menu_background), c(on_control));
    css += QString("QMenuBar::item:selected, QMenu::item:selected"
                   " { background: %1; color: %2; border: 1px solid %3; }")
               .arg(c(menu_selected), c(on_control), c(menu_selected_border));

    css += QString("QFrame#sectionPanel { background: %1; border: 1px dashed %2; }")
               .arg(c(surface), c(control_border));
    return css;
}

namespace ThemeFiles {

QString directory() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/rawaccel/themes";
}

bool save(const ColorScheme& scheme, const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;

    QXmlStreamWriter xml(&file);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement("ColorScheme");
    xml.writeTextElement("Name", scheme.name);
    for (const auto& entry : COLORS) {
        const QColor& color = scheme.*entry.member;
        xml.writeEmptyElement(entry.element);
        xml.writeAttribute("Web", color.name(QColor::HexRgb).toUpper());
        if (color.alpha() < 255) xml.writeAttribute("Alpha", QString::number(color.alpha()));
    }
    for (const auto& entry : FLAGS)
        xml.writeTextElement(entry.element, scheme.*entry.member ? "true" : "false");
    xml.writeEndElement();
    xml.writeEndDocument();
    return !xml.hasError();
}

bool read(const QString& path, ColorScheme& scheme) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;

    QXmlStreamReader xml(&file);
    if (!xml.readNextStartElement() || xml.name() != QLatin1String("ColorScheme")) return false;

    // As on Windows, colours missing from the file are black
    ColorScheme out;
    for (const auto& entry : COLORS) out.*entry.member = Qt::black;

    while (xml.readNextStartElement()) {
        const QString element = xml.name().toString();
        if (element == "Name") {
            out.name = xml.readElementText();
            continue;
        }

        bool handled = false;
        for (const auto& entry : COLORS) {
            if (element != QLatin1String(entry.element)) continue;
            const auto attrs = xml.attributes();
            QColor color(attrs.value("Web").toString()); // "#RRGGBB" or a colour name
            if (!color.isValid()) color = Qt::black;
            if (attrs.hasAttribute("Alpha")) color.setAlpha(qBound(0, attrs.value("Alpha").toInt(), 255));
            out.*entry.member = color;
        }
        for (const auto& entry : FLAGS) {
            if (element != QLatin1String(entry.element)) continue;
            out.*entry.member = xml.readElementText().trimmed() == "true";
            handled = true;
        }
        if (!handled) xml.skipCurrentElement();
    }

    if (xml.hasError() || out.name.isEmpty()) return false;
    scheme = out;
    return true;
}

QList<ColorScheme> load(const QString& path) {
    QDir dir(path);
    if (!dir.exists() && dir.mkpath(".")) {
        save(ColorScheme::light(),         dir.filePath("LightTheme.xml"));
        save(ColorScheme::lightStreamer(), dir.filePath("LightStreamerTheme.xml"));
        save(ColorScheme::dark(),          dir.filePath("DarkTheme.xml"));
        save(ColorScheme::darkStreamer(),  dir.filePath("DarkStreamerTheme.xml"));
        save(ColorScheme::accentedDark(),  dir.filePath("AccentedDarkTheme.xml"));
    }

    QList<ColorScheme> schemes;
    for (const QString& file : dir.entryList({"*.xml"}, QDir::Files, QDir::Name)) {
        ColorScheme scheme;
        if (read(dir.filePath(file), scheme))
            schemes.append(scheme);
        else
            fprintf(stderr, "rawaccel-gui: skipping invalid theme %s\n", qPrintable(dir.filePath(file)));
    }
    return schemes;
}

} // namespace ThemeFiles
