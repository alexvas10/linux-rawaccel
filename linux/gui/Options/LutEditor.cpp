#include "Options/LutEditor.hpp"

#include "shared/compat.hpp"
#include "rawaccel-base.hpp"

#include <QHBoxLayout>
#include <charconv>
#include <cmath>
#include <stdexcept>

LutEditor::LutEditor(QWidget* parent) : QWidget(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(5);

    entry_  = new QPlainTextEdit(this);
    active_ = new QPlainTextEdit(this);
    active_->setReadOnly(true);
    active_->setToolTip("Current points");
    for (auto* box : {entry_, active_}) {
        box->setFixedHeight(100);
        layout->addWidget(box);
    }
}

[[noreturn]] static void fail(const QString& message) {
    throw std::runtime_error(message.toStdString());
}

LutEditor::Points LutEditor::parse(const QString& user_text) {
    QString text = user_text.trimmed();
    if (text.isEmpty()) fail("Text must be entered in text box to fill Look Up Table.");

    while (text.startsWith(';')) text.remove(0, 1);
    while (text.endsWith(';')) text.chop(1);

    const QStringList entries = text.split(';');
    if (entries.size() < 2) fail("At least 2 points required");
    if (entries.size() > static_cast<int>(rawaccel::LUT_POINTS_CAPACITY))
        fail(QString("Number of points exceeds max (%1)").arg(rawaccel::LUT_POINTS_CAPACITY));

    Points points;
    float last_x = 0;
    for (int i = 0; i < entries.size(); ++i) {
        const QStringList parts = entries[i].trimmed().split(',');
        if (parts.size() != 2)
            fail(QString("Point at index %1 is malformed. Expected format: x,y; Given: %2")
                     .arg(i).arg(entries[i].trimmed()));

        auto number = [&](int part, const char* axis) {
            bool ok = false;
            const float v = parts[part].trimmed().toFloat(&ok);
            if (!ok || !std::isfinite(v))
                fail(QString("%1-value for point at index %2 is malformed. Expected: float. Given: %3")
                         .arg(axis).arg(i).arg(parts[part]));
            return v;
        };

        const float x = number(0, "X");
        if (x <= 0)
            fail(QString("X-value for point at index %1 is less than or equal to 0. "
                         "Point (0,0) is implied and should not be specified in points text.").arg(i));
        if (x <= last_x)
            fail(QString("X-value for point at index %1 is less than or equal to previous x-value. "
                         "Value: %2 Previous: %3").arg(i).arg(x).arg(last_x));
        last_x = x;

        const float y = number(1, "Y");
        if (y <= 0)
            fail(QString("Y-value for point at index %1 is less than or equal to 0. Value: %2")
                     .arg(i).arg(y));
        points.push_back({x, y});
    }
    return points;
}

// The shortest text that reads back as exactly the same number
static QString exact(float v) {
    char buf[64];
    auto end = std::to_chars(buf, buf + sizeof(buf), v).ptr;
    return QString::fromLatin1(buf, end - buf);
}

void LutEditor::setActivePoints(const float* data, int length) {
    QStringList points;
    for (int i = 0; i + 1 < length; i += 2)
        points << exact(data[i]) + ',' + exact(data[i + 1]) + ';';

    active_->setPlainText(points.join('\n'));
    if (entry_->toPlainText().trimmed().isEmpty()) entry_->setPlainText(points.join(""));
}

void LutEditor::clearActivePoints() { active_->clear(); }
