#pragma once

#include <QDialog>

#include "Settings.h"

class QCheckBox;
class QLineEdit;
class QPushButton;
class QSlider;
class QSpinBox;

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(const Settings &current, QWidget *parent = nullptr);
    Settings result() const { return m_settings; }

private:
    void pickColor(QColor &target, QPushButton *button);
    static void paintButton(QPushButton *b, const QColor &c);

    Settings m_settings;
    QPushButton *m_bg, *m_right, *m_left;
    QSlider *m_roundness;
    QSpinBox *m_speed;
    QCheckBox *m_up;
    QLineEdit *m_soundFont;
};
