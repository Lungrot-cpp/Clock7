#ifndef MAIN_H
#define MAIN_H

#include <Arduino.h>
#include <EEPROM.h>
#include <ESP32Encoder.h>
#include <AccelStepper.h>
#include <MultiStepper.h>

// Encoder pins
#define CLK 33 // CLK ENCODER
#define DT 32  // DT ENCODER
#define BTN 35 // DT ENCODER

#define EEPROM_SIZE 4

// ULN2003 Motor Driver Pins

// Motor 0
#define IN0_1 23
#define IN0_2 22
#define IN0_3 21
#define IN0_4 15

// Motor 1
#define IN1_1 19
#define IN1_2 18
#define IN1_3 5
#define IN1_4 17

// Motor 2
#define IN2_1 16
#define IN2_2 4
#define IN2_3 0
#define IN2_4 2

// Motor 3
#define IN3_1 26
#define IN3_2 27
#define IN3_3 14
#define IN3_4 12

// Constants
extern const int stepsPerRevolution;
extern const int stepsPerRotation;

// Global variables
extern ESP32Encoder encoder;
extern AccelStepper stepper0;
extern AccelStepper stepper1;
extern AccelStepper stepper2;
extern AccelStepper stepper3;
extern AccelStepper steppers[4];

extern int digitCount[4];
extern int currentPosition[4];
extern int currentIndex[4];

extern int selectedStepper;
extern bool calibrationMode;
extern bool isRunning;

extern int currentButtonState;
extern unsigned long last_time;
extern float motorCounter;
extern long encoderState;
extern bool encoderMoved;
extern long buttonPressStart;

// Function declarations
void loadPosition();
void savePosition();
void zeroMotor();
void encoderOffset();
void offsetDigit(int index, int indexOffset);
void offsetDigit(int indexOffset);
void moveMotors();
void rotateMotor();
void turnMotorsOff();

#endif // MAIN_H
