// KK3 dual-motor PWM controller.
// Hardware and part choices follow the KK3 Design Report and the KK3 BoM:
//   ESP32-S3, Arduino-ESP32 3.x
//   Upper friction wheel: GPIO14 -> Adafruit 5648 IN
//   Lower friction wheel: GPIO15 -> Adafruit 5648 IN
//   Motor supply: power bank 5 V through Electrokit EKM043 to 3.3 V
//   ESP32, EKM043, and both drivers share one GND
// Verified bench values, do not change: 2000 Hz, 12-bit, duty 0..4095.
// A command of 0..100 is a PWM duty percent, not a measured RPM.

#pragma once

#include <Arduino.h>

static const uint8_t KPinMotorUpper = 14;
static const uint8_t KPinMotorLower = 15;
static const uint32_t KFrequency = 2000;
static const uint8_t KBitResolution = 12;
static const uint16_t KMaxDuty = 4095;

// One PWM percent per step. 25 ms/step makes 0 -> 100 take 2.5 s.
// STOP ignores this ramp and writes duty 0 on the next call.
static const bool KSoftStartEnabled = true;
static const uint32_t KSoftStartStepMs = 25;

class MotorController {
public:
    // Pins idle low, then LEDC is attached. Failure leaves both outputs low.
    bool begin();

    void setUpperSpeed(int percent);
    void setLowerSpeed(int percent);
    void setSpeeds(int upperPercent, int lowerPercent);

    // Requested control value, 0..100. This is the command, not RPM.
    int getUpperSpeed() const { return upperTarget_; }
    int getLowerSpeed() const { return lowerTarget_; }

    // Duty currently written to the pin. During soft start this lags the command.
    uint16_t getUpperDuty() const { return motorUpperDuty; }
    uint16_t getLowerDuty() const { return motorLowerDuty; }

    // Immediate stop. Does not ramp.
    void stopAll();

    // Advance the soft-start ramp. Call from loop(); it never blocks.
    void update();

    bool ready() const { return ready_; }
    void setSoftStart(bool enabled) { softStart_ = enabled; }

private:
    // Keep a command inside 0..100 before it is stored.
    static int clampPercent(int percent);
    // Map a percent onto the 12-bit duty register. 100 -> 4095, 0 -> 0.
    static uint16_t dutyFromPercent(int percent);
    // Store a new target. With soft start on, the pin changes later in update().
    void request(int& target, int percent);
    // Cache the duty, then write the pin if begin() succeeded.
    void writeUpper(uint16_t duty);
    void writeLower(uint16_t duty);
    // Move one wheel by a single percent toward its target and write that duty.
    void rampToward(int& appliedPercent, int targetPercent, uint16_t& duty, uint8_t pin);

    bool ready_ = false;
    bool softStart_ = KSoftStartEnabled;
    int upperTarget_ = 0;
    int lowerTarget_ = 0;
    int upperApplied_ = 0;
    int lowerApplied_ = 0;
    uint16_t motorUpperDuty = 0;
    uint16_t motorLowerDuty = 0;
    uint32_t lastRampMs_ = 0;
};
