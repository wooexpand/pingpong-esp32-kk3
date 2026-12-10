// Pull the shared KK3 motor controller into this PlatformIO firmware.
// The .cpp is included, not compiled as its own translation unit, so this
// image and the serial bench cannot each link the same file. Do not also
// add MotorController.cpp to the PlatformIO src filter.
// The implementation lives next to the serial bench sketch so both use one PWM path.
#include "../../MotorController/MotorController.cpp"
