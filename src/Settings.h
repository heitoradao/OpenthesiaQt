#pragma once

#include <QColor>
#include <QString>

struct Settings {
    QColor background{"#1b1d23"};
    QColor rightHand{"#3fa7ff"};
    QColor leftHand{"#ff8a3d"};
    int noteRoundness = 4;            // corner radius in scene units
    bool upDirection = false;         // keyboard on top, notes rise towards it
    double pixelsPerSecond = 100;     // note scroll speed in scene units
    QString soundFont;                // empty = auto-detect
    QString midiInput;                // port name of the preferred live input

    static Settings load();
    void save() const;
};
