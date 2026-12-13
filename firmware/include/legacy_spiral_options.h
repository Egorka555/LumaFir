#pragma once
#include "gyvertwink_three_effects.h"

// Frozen layouts used by firmware 0.5.6–0.5.14 journals and preset banks.
namespace gt_spiral {
using gt_three::Rgb;
struct OptionsV4 {
    Rgb first = Rgb(255,255,255);
    Rgb second = Rgb(255,0,0);
    Rgb background = Rgb(0,0,0);
    Rgb colors[8] = {Rgb(255,255,255),Rgb(255,0,0),Rgb(30,130,255),Rgb(255,220,0)};
    uint8_t colorCount = 4;
    uint8_t mode = 3;             // 0=snake, 1=full helix, 2=opposing, 3=double paint
    uint8_t finish = 4;           // 0=stop/restart,1=rotate/restart,2=unwind,3=forever,4=repaint
    uint8_t turns = 5;            // 1..15
    uint8_t width = 35;           // 1..100 percent of half-circle
    uint8_t widthSecond = 35;     // independent opposite ribbon width
    uint8_t length = 25;          // 1..100 percent tree height
    uint8_t lengthSecond = 25;    // independent opposite moving segment
    uint8_t count = 1;            // 1..5 parallel turns
    uint8_t speed = 50;           // inherited from EffectSettings
    uint8_t speedSecond = 50;
    uint8_t rotationSpeed = 25;
    uint8_t holdSeconds = 15;     // 0..30
    uint8_t phaseOffset = 50;     // 0..100
    uint8_t collision = 0;        // 0 pass,1 bounce,2 fireworks,3 random
    uint8_t sparkCount = 12;      // 0..40
    uint8_t sparkDuration = 50;   // 1..100
    bool smooth = true;
    bool stepMotion = false;      // discrete or smoothly interpolated movement
    bool rainbow = false;         // continuous palette gradient on moving ribbons
    bool trail = false;
    bool secondEnabled = true;
    bool synchronous = true;
    bool symmetric = true;
    bool topIsLowY = true;
    bool reverseRotation = false;
    bool reverseDirection = false; // inherited from EffectSettings
    bool autoColors = true;
};
struct OptionsV5 {
    Rgb first = Rgb(255,255,255);
    Rgb second = Rgb(255,0,0);
    Rgb background = Rgb(0,0,0);
    Rgb colors[8] = {Rgb(255,255,255),Rgb(255,0,0),Rgb(30,130,255),Rgb(255,220,0)};
    uint8_t colorCount = 4;
    uint8_t mode = 3;             // 0=snake, 1=full helix, 2=opposing, 3=double paint
    uint8_t finish = 4;           // 0=stop/restart,1=rotate/restart,2=unwind,3=forever,4=repaint
    uint8_t turns = 5;            // 1..15
    uint8_t width = 35;           // 1..100 percent of half-circle
    uint8_t widthSecond = 35;     // independent opposite ribbon width
    uint8_t length = 25;          // 1..100 percent tree height
    uint8_t lengthSecond = 25;    // independent opposite moving segment
    uint8_t count = 1;            // 1..5 parallel turns
    uint8_t speed = 50;           // inherited from EffectSettings
    uint8_t speedSecond = 50;
    uint8_t rotationSpeed = 25;
    uint8_t holdSeconds = 15;     // 0..30
    uint8_t phaseOffset = 50;     // 0..100
    uint8_t collision = 0;        // 0 pass,1 bounce,2 fireworks,3 random
    uint8_t sparkCount = 12;      // 0..40
    uint8_t sparkDuration = 50;   // 1..100
    bool smooth = true;
    bool stepMotion = false;      // discrete or smoothly interpolated movement
    bool rainbow = false;         // continuous palette gradient on moving ribbons
    bool trail = false;
    bool secondEnabled = true;
    bool synchronous = true;
    bool symmetric = true;
    bool topIsLowY = true;
    bool reverseRotation = false;
    bool reverseDirection = false; // inherited from EffectSettings
    bool autoColors = true;

    uint8_t spacing = 0;        // 0 distributes ribbons evenly, otherwise percent of a revolution
    uint8_t crossing = 0;       // 0 nearest ribbon, 1 first, 2 second, 3 blend
    uint8_t contrast = 40;      // minimum RGB channel difference, percent
    uint8_t trailBrightness = 25;
    bool pauseOnCollision = true;
};
}
