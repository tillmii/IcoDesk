#include "Encoder.h"
#include <Arduino.h>
#include <AiEsp32RotaryEncoder.h>

namespace Encoder {
namespace {
constexpr int limit = 1000;
constexpr int range = 2 * limit + 1;
#define ROTARY_ENCODER_A_PIN 32
#define ROTARY_ENCODER_B_PIN 16
#define ROTARY_ENCODER_BUTTON_PIN 25
#define ROTARY_ENCODER_VCC_PIN 12 /* 27 put -1 of Rotary encoder Vcc is connected directly to 3,3V; else you can use declared output pin for powering rotary encoder */

#define ROTARY_ENCODER_STEPS 4 // depending on your encoder - try 1,2 or 4 to get expected behaviour

AiEsp32RotaryEncoder rotaryEncoder = AiEsp32RotaryEncoder(ROTARY_ENCODER_A_PIN, ROTARY_ENCODER_B_PIN, ROTARY_ENCODER_BUTTON_PIN, ROTARY_ENCODER_VCC_PIN, ROTARY_ENCODER_STEPS);
void IRAM_ATTR readEncoderISR()
{
  rotaryEncoder.readEncoder_ISR();
}
}

void begin()
{
  rotaryEncoder.begin();
  rotaryEncoder.setup(readEncoderISR);
  rotaryEncoder.setBoundaries(-limit, limit, true);
  rotaryEncoder.disableAcceleration();
}

int rotation()
{
  static int last = 0;
  static int anchor = 0;
  static bool rotating = false;
  static unsigned long started = 0;
  const int value = rotaryEncoder.readEncoder();
  if (!rotating && last != value)
  {
    rotating = true;
    anchor = last;
    started = millis();
  }
  last = value;
  if (!rotating) return 0;
  // Clockwise advances through the enabled modules on the IcoDesk wiring.
  int steps = value - anchor;
  // The encoder wraps at the inclusive boundaries configured in begin().
  if (steps > limit) steps -= range;
  if (steps < -limit) steps += range;
  if (millis() - started > 500) rotating = false;
  if (abs(steps) < 3) return 0;
  anchor = value;
  return steps < 0 ? -1 : 1;
}

bool down() { return rotaryEncoder.isEncoderButtonDown(); }

bool clicked()
{
  static unsigned long lastClick = 0;
  if (!rotaryEncoder.isEncoderButtonClicked() || millis() - lastClick < 500) return false;
  lastClick = millis();
  return true;
}
}
