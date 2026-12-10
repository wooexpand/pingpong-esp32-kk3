#include <Arduino.h>

const uint8_t KPinMotorA = 14;
const uint8_t KPinMotorB = 15;

const uint32_t KFrequency = 2000;
const uint8_t KBitResolution = 12;
const uint16_t KMaxDuty = 4095;

void setMotorSpeed(uint8_t pin, int percent)
{
    percent = constrain(percent, 0, 100);

    uint32_t duty = KMaxDuty * percent / 100;

    ledcWrite(pin, duty);

    Serial.printf("Motor %c: %d%%, PWM: %lu\n",
                  pin == KPinMotorA ? 'A' : 'B',
                  percent,
                  (unsigned long)duty);
}

void stopAll()
{
    setMotorSpeed(KPinMotorA, 0);
    setMotorSpeed(KPinMotorB, 0);
}

void setup()
{
    Serial.begin(115200);
    uint32_t waitSerial = millis();
    while (!Serial && millis() - waitSerial < 8000) {
        delay(10);
    }

    pinMode(KPinMotorA, OUTPUT);
    pinMode(KPinMotorB, OUTPUT);

    digitalWrite(KPinMotorA, LOW);
    digitalWrite(KPinMotorB, LOW);

    bool okA = ledcAttach(
        KPinMotorA, KFrequency, KBitResolution);

    bool okB = ledcAttach(
        KPinMotorB, KFrequency, KBitResolution);

    if (!okA || !okB)
    {
        Serial.println("PWM initialization failed!");

        while (true)
        {
            delay(1000);
        }
    }

    stopAll();

    Serial.println("KK3 - Dual Motor PWM Test");
    Serial.println("A 50    - Motor A 50%");
    Serial.println("B 75    - Motor B 75%");
    Serial.println("ALL 100 - Both motors 100%");
    Serial.println("STOP    - Stop both motors");
}

void loop()
{
    if (!Serial.available())
        return;

    String input = Serial.readStringUntil('\n');

    input.trim();
    input.toUpperCase();

    if (input == "STOP")
    {
        stopAll();
        return;
    }

    char command[8];
    char extra;
    int speed;

    if (sscanf(input.c_str(), "%7s %d %c",
               command, &speed, &extra) != 2)
    {
        Serial.println("Invalid command!");
        return;
    }

    if (speed < 0 || speed > 100)
    {
        Serial.println("Speed must be 0-100!");
        return;
    }

    if (strcmp(command, "A") == 0)
    {
        setMotorSpeed(KPinMotorA, speed);
    }
    else if (strcmp(command, "B") == 0)
    {
        setMotorSpeed(KPinMotorB, speed);
    }
    else if (strcmp(command, "ALL") == 0)
    {
        setMotorSpeed(KPinMotorA, speed);
        setMotorSpeed(KPinMotorB, speed);
    }
    else
    {
        Serial.println("Unknown command!");
    }
}
