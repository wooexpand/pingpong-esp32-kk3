#include "MotorController.h"

namespace {
constexpr uint8_t kUpperChannel = 0;
constexpr uint8_t kLowerChannel = 1;

// Arduino-ESP32 3.x attaches LEDC to the GPIO. Older cores attach it to a
// channel index and write through that index. KK3 runs on core 3.x; the
// channel path remains so this same file still builds on a 2.x core.
bool attachMotor(uint8_t pin, uint8_t channel) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    (void)channel;
    return ledcAttach(pin, KFrequency, KBitResolution);
#else
    ledcSetup(channel, KFrequency, KBitResolution);
    ledcAttachPin(pin, channel);
    return true;
#endif
}

void writePwm(uint8_t pin, uint16_t duty) {
    const uint8_t channel = pin == KPinMotorUpper ? kUpperChannel : kLowerChannel;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    (void)channel;
    ledcWrite(pin, duty);
#else
    (void)pin;
    ledcWrite(channel, duty);
#endif
}
}

bool MotorController::begin() {
    // Hold both driver inputs low before the PWM peripheral owns the pins.
    pinMode(KPinMotorUpper, OUTPUT);
    pinMode(KPinMotorLower, OUTPUT);
    digitalWrite(KPinMotorUpper, LOW);
    digitalWrite(KPinMotorLower, LOW);

    const bool upperOk = attachMotor(KPinMotorUpper, kUpperChannel);
    const bool lowerOk = attachMotor(KPinMotorLower, kLowerChannel);
    if (!upperOk || !lowerOk) {
        digitalWrite(KPinMotorUpper, LOW);
        digitalWrite(KPinMotorLower, LOW);
        ready_ = false;
        return false;
    }

    ready_ = true;
    upperTarget_ = lowerTarget_ = 0;
    upperApplied_ = lowerApplied_ = 0;
    writeUpper(0);
    writeLower(0);
    lastRampMs_ = millis();
    return true;
}

void MotorController::setUpperSpeed(int percent) {
    request(upperTarget_, percent);
}

void MotorController::setLowerSpeed(int percent) {
    request(lowerTarget_, percent);
}

void MotorController::setSpeeds(int upperPercent, int lowerPercent) {
    request(upperTarget_, upperPercent);
    request(lowerTarget_, lowerPercent);
}

void MotorController::stopAll() {
    upperTarget_ = lowerTarget_ = 0;
    upperApplied_ = lowerApplied_ = 0;
    // Write both channels now. update() must not be required for a stop.
    writeUpper(0);
    writeLower(0);
}

void MotorController::update() {
    // Nothing to do until begin() has attached both channels.
    // With soft start off, request() already wrote the final duty.
    if (!ready_ || !softStart_) {
        return;
    }
    const uint32_t now = millis();
    // One step per wheel per interval. A stalled loop catches up by a
    // single step, not by jumping, so a long stall cannot slam the duty.
    if (now - lastRampMs_ < KSoftStartStepMs) {
        return;
    }
    lastRampMs_ = now;
    rampToward(upperApplied_, upperTarget_, motorUpperDuty, KPinMotorUpper);
    rampToward(lowerApplied_, lowerTarget_, motorLowerDuty, KPinMotorLower);
}

int MotorController::clampPercent(int percent) {
    return constrain(percent, 0, 100);
}

uint16_t MotorController::dutyFromPercent(int percent) {
    return (uint16_t)((uint32_t)KMaxDuty * (uint32_t)clampPercent(percent) / 100);
}

void MotorController::request(int& target, int percent) {
    if (!ready_) {
        return;
    }
    target = clampPercent(percent);
    // Ramp on: update() moves the pin. Ramp off: the duty is written
    // before this call returns.
    if (softStart_) {
        return;
    }
    // request() is only called with upperTarget_ or lowerTarget_, so the
    // address tells the two wheels apart without a second argument.
    const bool upper = (&target == &upperTarget_);
    if (upper) {
        upperApplied_ = upperTarget_;
        writeUpper(dutyFromPercent(upperApplied_));
    } else {
        lowerApplied_ = lowerTarget_;
        writeLower(dutyFromPercent(lowerApplied_));
    }
}

void MotorController::writeUpper(uint16_t duty) {
    motorUpperDuty = duty;
    if (ready_) {
        writePwm(KPinMotorUpper, duty);
    }
}

void MotorController::writeLower(uint16_t duty) {
    motorLowerDuty = duty;
    if (ready_) {
        writePwm(KPinMotorLower, duty);
    }
}

// Step one percent toward the target and write that duty now.
// update() already waited KSoftStartStepMs, so this function does not
// read the clock. Both wheels are stepped in the same update(), which
// keeps them together when their targets move as a pair.
// stopAll() does not come through here; it writes duty 0 itself.
void MotorController::rampToward(int& appliedPercent, int targetPercent, uint16_t& duty, uint8_t pin) {
    if (appliedPercent == targetPercent) {
        return;
    }
    appliedPercent += (appliedPercent < targetPercent) ? 1 : -1;
    duty = dutyFromPercent(appliedPercent);
    writePwm(pin, duty);
}
