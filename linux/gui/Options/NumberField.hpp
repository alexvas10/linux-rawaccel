#pragma once

#include <QLineEdit>
#include <limits>

// Text box holding a number, equivalent to C# Field. Text that isn't a number
// in range reverts to the previous value when editing ends.
//
// The number is kept separately from the text, so a value with more digits
// than the box shows is never rounded unless the user edits it.
class NumberField : public QLineEdit {
    Q_OBJECT
public:
    explicit NumberField(double value = 0,
                         double min = std::numeric_limits<double>::lowest(),
                         double max = std::numeric_limits<double>::max(),
                         QWidget* parent = nullptr);

    // The current number, including text that is still being typed.
    double value() const;

    // Sets the number the field starts from; other numbers show as edited.
    void setDefault(double v);
    // Sets the number as if the user had typed it.
    void setEntered(double v);

    // An unavailable field is blank and can't be edited, but keeps its number.
    void setAvailable(bool available);

    void setMaxDecimals(int decimals);

    // Rounds to `decimals` places, without trailing zeros.
    static QString format(double v, int decimals);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    double data_;
    double default_;
    double min_;
    double max_;
    int    decimals_  = 9;
    bool   available_ = true;
    QString shown_;

    bool parse(double& out) const;
    void commit();
    void refresh();
};
