// KK3 Task 1 serial bench for the dual-motor controller.
// The earlier verified sketch is kept unchanged in MotorPwmTest/.
// Commands set a duty percent. They do not report wheel RPM.
// See the KK3 Design Report and BoM for the wiring and the 3.3 V motor supply.

#include "MotorController.h"

MotorController motors;

void printHelp() {
    Serial.println("UP 50    upper motor 50%");
    Serial.println("LOW 75   lower motor 75%");
    Serial.println("BOTH 80  both motors 80%");
    Serial.println("STOP     both outputs 0 now");
    Serial.println("STATUS   commanded percent and PWM duty");
    Serial.println("HELP     this list");
    Serial.println("A, B, ALL  same as UP, LOW, BOTH");
}

void printStatus() {
    Serial.printf("Upper GPIO%d command %d%%  PWM %u\n",
                  KPinMotorUpper, motors.getUpperSpeed(), motors.getUpperDuty());
    Serial.printf("Lower GPIO%d command %d%%  PWM %u\n",
                  KPinMotorLower, motors.getLowerSpeed(), motors.getLowerDuty());
}

// Returns false when the line must not change either motor.
// The line must be exactly one verb and one integer. A third token makes
// sscanf return 3, which is rejected, so "UP 50 extra" cannot slip through.
bool readSpeedCommand(const String& input, char* command, int& speed) {
    char extra = 0;
    if (sscanf(input.c_str(), "%7s %d %c", command, &speed, &extra) != 2) {
        Serial.println("Invalid command!");
        return false;
    }
    if (speed < 0 || speed > 100) {
        Serial.println("Speed must be 0-100!");
        return false;
    }
    return true;
}

void setup() {
    Serial.begin(115200);
    const uint32_t waitStart = millis();
    while (!Serial && millis() - waitStart < 8000) {
        delay(10);
    }

    if (!motors.begin()) {
        Serial.println("PWM initialization failed!");
        while (true) {
            delay(1000);
        }
    }

    Serial.println("KK3 - Dual Motor Controller");
    printHelp();
}

void loop() {
    // Advance the soft-start ramp even when no new serial line has arrived.
    motors.update();

    if (!Serial.available()) {
        return;
    }

    String input = Serial.readStringUntil('\n');
    input.trim();
    input.toUpperCase();
    if (input.length() == 0) {
        Serial.println("Invalid command!");
        return;
    }

    if (input == "STOP") {
        motors.stopAll();
        Serial.println("STOP");
        return;
    }
    if (input == "STATUS") {
        printStatus();
        return;
    }
    if (input == "HELP") {
        printHelp();
        return;
    }

    char command[8] = {};
    int speed = 0;
    if (!readSpeedCommand(input, command, speed)) {
        return;
    }

    if (strcmp(command, "UP") == 0 || strcmp(command, "A") == 0) {
        motors.setUpperSpeed(speed);
    } else if (strcmp(command, "LOW") == 0 || strcmp(command, "B") == 0) {
        motors.setLowerSpeed(speed);
    } else if (strcmp(command, "BOTH") == 0 || strcmp(command, "ALL") == 0) {
        motors.setSpeeds(speed, speed);
    } else {
        Serial.println("Unknown command!");
        return;
    }

    Serial.printf("Command %s %d%%\n", command, speed);
}
