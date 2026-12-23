#include "Options/NumberField.hpp"

#include <QKeyEvent>
#include <QLocale>
#include <QStyle>
#include <cmath>

NumberField::NumberField(double value, double min, double max, QWidget* parent)
    : QLineEdit(parent), data_(value), default_(value), min_(min), max_(max)
{
    connect(this, &QLineEdit::editingFinished, this, &NumberField::commit);
    refresh();
}

QString NumberField::format(double v, int decimals) {
    QString text = QString::number(v, 'f', decimals);
    if (text.contains('.')) {
        while (text.endsWith('0')) text.chop(1);
        if (text.endsWith('.')) text.chop(1);
    }
    return text == "-0" ? "0" : text;
}

bool NumberField::parse(double& out) const {
    bool ok = false;
    double v = text().trimmed().toDouble(&ok);
    if (!ok) v = QLocale().toDouble(text().trimmed(), &ok); // e.g. a decimal comma
    if (!ok || !std::isfinite(v) || v < min_ || v > max_) return false;
    out = v;
    return true;
}

double NumberField::value() const {
    double typed;
    if (available_ && text() != shown_ && parse(typed)) return typed;
    return data_;
}

void NumberField::commit() {
    if (!available_ || text() == shown_) return;
    double typed;
    if (parse(typed)) data_ = typed;
    refresh();
}

void NumberField::setDefault(double v) {
    default_ = data_ = v;
    refresh();
}

void NumberField::setEntered(double v) {
    data_ = v;
    refresh();
}

void NumberField::setAvailable(bool available) {
    available_ = available;
    setEnabled(available);
    refresh();
}

void NumberField::setMaxDecimals(int decimals) {
    decimals_ = decimals;
    refresh();
}

void NumberField::refresh() {
    shown_ = available_ ? format(data_, decimals_) : QString();
    setText(shown_);
    setCursorPosition(0);

    const bool edited = available_ && data_ != default_;
    if (property("edited").toBool() != edited) {
        setProperty("edited", edited);
        style()->unpolish(this);
        style()->polish(this);
    }
}

void NumberField::keyPressEvent(QKeyEvent* event) {
    switch (event->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            commit();
            focusNextChild();
            return;
        case Qt::Key_Escape:
            clearFocus();
            return;
        default:
            QLineEdit::keyPressEvent(event);
    }
}
