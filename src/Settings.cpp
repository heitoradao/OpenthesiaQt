#include "Settings.h"

#include <QSettings>

Settings Settings::load() {
    QSettings q;
    Settings s;
    s.background = QColor(q.value("background", s.background.name()).toString());
    s.rightHand = QColor(q.value("rightHand", s.rightHand.name()).toString());
    s.leftHand = QColor(q.value("leftHand", s.leftHand.name()).toString());
    s.noteRoundness = q.value("noteRoundness", s.noteRoundness).toInt();
    s.upDirection = q.value("upDirection", s.upDirection).toBool();
    s.pixelsPerSecond = q.value("pixelsPerSecond", s.pixelsPerSecond).toDouble();
    s.soundFont = q.value("soundFont").toString();
    s.midiInput = q.value("midiInput").toString();
    return s;
}

void Settings::save() const {
    QSettings q;
    q.setValue("background", background.name());
    q.setValue("rightHand", rightHand.name());
    q.setValue("leftHand", leftHand.name());
    q.setValue("noteRoundness", noteRoundness);
    q.setValue("upDirection", upDirection);
    q.setValue("pixelsPerSecond", pixelsPerSecond);
    q.setValue("soundFont", soundFont);
    q.setValue("midiInput", midiInput);
}
