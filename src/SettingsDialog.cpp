#include "SettingsDialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>

SettingsDialog::SettingsDialog(const Settings &current, QWidget *parent) : QDialog(parent), m_settings(current) {
    setWindowTitle(tr("Settings"));

    m_bg = new QPushButton;
    m_right = new QPushButton;
    m_left = new QPushButton;
    paintButton(m_bg, m_settings.background);
    paintButton(m_right, m_settings.rightHand);
    paintButton(m_left, m_settings.leftHand);
    connect(m_bg, &QPushButton::clicked, this, [this] { pickColor(m_settings.background, m_bg); });
    connect(m_right, &QPushButton::clicked, this, [this] { pickColor(m_settings.rightHand, m_right); });
    connect(m_left, &QPushButton::clicked, this, [this] { pickColor(m_settings.leftHand, m_left); });

    m_roundness = new QSlider(Qt::Horizontal);
    m_roundness->setRange(0, 10);
    m_roundness->setValue(m_settings.noteRoundness);

    m_speed = new QSpinBox;
    m_speed->setRange(30, 400);
    m_speed->setSuffix(tr(" px/s"));
    m_speed->setValue(int(m_settings.pixelsPerSecond));

    m_up = new QCheckBox(tr("Keyboard on top, notes rise towards it"));
    m_up->setChecked(m_settings.upDirection);

    m_soundFont = new QLineEdit(m_settings.soundFont);
    m_soundFont->setPlaceholderText(tr("Auto-detect"));
    auto *browse = new QPushButton(tr("Browse…"));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Select SoundFont"), {}, tr("SoundFonts (*.sf2)"));
        if (!f.isEmpty()) m_soundFont->setText(f);
    });
    auto *sfRow = new QHBoxLayout;
    sfRow->addWidget(m_soundFont);
    sfRow->addWidget(browse);

    auto *form = new QFormLayout(this);
    form->addRow(tr("Background"), m_bg);
    form->addRow(tr("Right hand notes (C4 and above)"), m_right);
    form->addRow(tr("Left hand notes (below C4)"), m_left);
    form->addRow(tr("Note roundness"), m_roundness);
    form->addRow(tr("Fall speed"), m_speed);
    form->addRow(QString(), m_up);
    form->addRow(tr("SoundFont"), sfRow);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        m_settings.noteRoundness = m_roundness->value();
        m_settings.pixelsPerSecond = m_speed->value();
        m_settings.upDirection = m_up->isChecked();
        m_settings.soundFont = m_soundFont->text().trimmed();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);
}

void SettingsDialog::paintButton(QPushButton *b, const QColor &c) {
    b->setText(c.name());
    b->setStyleSheet(QString("background:%1;color:%2;").arg(c.name(), c.lightness() > 128 ? "#000" : "#fff"));
}

void SettingsDialog::pickColor(QColor &target, QPushButton *button) {
    const QColor c = QColorDialog::getColor(target, this);
    if (!c.isValid()) return;
    target = c;
    paintButton(button, c);
}
