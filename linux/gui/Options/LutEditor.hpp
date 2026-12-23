#pragma once

#include <QPlainTextEdit>
#include <QWidget>
#include <utility>
#include <vector>

// Look up table entry box, with the points currently in effect beside it.
// Equivalent to C# LUTPanelOptions.
class LutEditor : public QWidget {
    Q_OBJECT
public:
    using Points = std::vector<std::pair<float, float>>;

    explicit LutEditor(QWidget* parent = nullptr);

    // Throws std::runtime_error saying what is wrong with the entered text.
    Points points() const { return parse(entry_->toPlainText()); }
    static Points parse(const QString& text);

    // Shows the points in effect; also fills in the entry box if it is empty.
    void setActivePoints(const float* data, int length);
    void clearActivePoints();

    QPlainTextEdit* entry() const { return entry_; }

private:
    QPlainTextEdit* entry_;
    QPlainTextEdit* active_;
};
