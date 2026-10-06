#include "main.h"

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================

// Encoder
ESP32Encoder encoder;
long encoderState = 0;

// Motor configuration
const int stepsPerRevolution = 2048;
const int stepsPerRotation = stepsPerRevolution * 2; // 2:1 gear reduction

// Stepper motors
AccelStepper stepper0(AccelStepper::FULL4WIRE, IN0_1, IN0_3, IN0_2, IN0_4);
AccelStepper stepper1(AccelStepper::FULL4WIRE, IN1_1, IN1_3, IN1_2, IN1_4);
AccelStepper stepper2(AccelStepper::FULL4WIRE, IN2_1, IN2_3, IN2_2, IN2_4);
AccelStepper stepper3(AccelStepper::FULL4WIRE, IN3_1, IN3_3, IN3_2, IN3_4);
AccelStepper steppers[] = {stepper0, stepper1, stepper2, stepper3};

// Clock digit configuration: [hours-tens, hours-ones, minutes-tens, minutes-ones]
int digitCount[] = {6, 10, 6, 10};
int currentPosition[4];
int currentIndex[4];

// State management
int selectedStepper = 3;
bool calibrationMode = false;
bool isRunning = true;

// Button handling
int currentButtonState = HIGH;
long buttonPressStart;

// Timing
unsigned long last_time;
float motorCounter;
const unsigned long clockUpdateInterval = 60000; // Time in ms between digit updates (10000 = 10 sec for testing, 60000 = 1 min)

// ============================================================================
// EEPROM FUNCTIONS
// ============================================================================

void loadPosition()
{
    for (int i = 0; i < 4; i++)
    {
        // Read the stored digit index and clamp in case of garbage data
        currentIndex[i] = constrain(EEPROM.read(i), 0, digitCount[i]);
        currentPosition[i] = (stepsPerRotation / digitCount[i]) * currentIndex[i];
        steppers[i].setCurrentPosition(currentPosition[i]);
    }
}

void savePosition()
{
    for (int i = 0; i < 4; i++)
    {
        EEPROM.write(i, currentIndex[i]);
    }
    EEPROM.commit();
}

// ============================================================================
// MOTOR CONTROL FUNCTIONS
// ============================================================================

void zeroMotor()
{
    currentPosition[selectedStepper] = 0;
    currentIndex[selectedStepper] = 0;

    steppers[selectedStepper].setCurrentPosition(steppers[selectedStepper].currentPosition() % stepsPerRotation);
    steppers[selectedStepper].runToNewPosition(0);
}

void encoderOffset()
{
    encoderState += encoder.getCount();
    encoder.setCount(0);

    if (encoderState != 0)
    {
        if (calibrationMode)
        {
            int targetSteps = encoderState * 8;
            Serial.print("calibration steps: ");
            Serial.println(targetSteps);

            steppers[selectedStepper].runToNewPosition(targetSteps);
            steppers[selectedStepper].setCurrentPosition(0);

            currentIndex[selectedStepper] = 0;
            currentPosition[selectedStepper] = 0;
            encoderState = 0;
        }
        // Each encoder click is 2 units
        else if (abs(encoderState) >= 2)
        {
            offsetDigit(encoderState < 0 ? -1 : 1);
            encoderState = 0;
        }
    }
}

void offsetDigit(int index, int indexOffset)
{
    selectedStepper = index;
    offsetDigit(indexOffset);
}

void offsetDigit(int indexOffset)
{
    // Update and wrap the index
    currentIndex[selectedStepper] = currentIndex[selectedStepper] + indexOffset;

    int targetPosition = (stepsPerRotation * currentIndex[selectedStepper]) / digitCount[selectedStepper];
    int realTarget = floor(steppers[selectedStepper].currentPosition() / (float)stepsPerRotation) * stepsPerRotation + targetPosition;

    currentIndex[selectedStepper] = currentIndex[selectedStepper] % digitCount[selectedStepper];
    while (currentIndex[selectedStepper] < 0)
        currentIndex[selectedStepper] += digitCount[selectedStepper];

    Serial.print("index: ");
    Serial.print(currentIndex[selectedStepper]);
    Serial.print(" position: ");
    Serial.print(steppers[selectedStepper].currentPosition());
    Serial.print(" target: ");
    Serial.print(targetPosition);
    Serial.print(" real target: ");
    Serial.println(realTarget);

    steppers[selectedStepper].runToNewPosition(realTarget);

    delay(5);
    steppers[selectedStepper].disableOutputs();

    // Save the current position to EEPROM
    savePosition();

    delay(50);
}

void moveMotors()
{
    for (int i = 0; i < 4; i++)
    {
        int targetPosition = (stepsPerRotation * currentIndex[i]) / digitCount[i];
        int realTarget = floor(steppers[i].currentPosition() / (float)stepsPerRotation) * stepsPerRotation + targetPosition;

        steppers[i].moveTo(realTarget);

        Serial.print("current: ");
        Serial.print(steppers[i].currentPosition());
        Serial.print(" real target: ");
        Serial.println(realTarget);
    }

    currentIndex[0] = currentIndex[0] % 3;
    currentIndex[1] = currentIndex[1] % 10;
    currentIndex[2] = currentIndex[2] % 6;
    currentIndex[3] = currentIndex[3] % 10;

    bool finished = false;
    while (!finished)
    {
        finished = true;
        for (int i = 0; i < 4; i++)
        {
            if (steppers[i].run())
                finished = false;
        }
        YIELD;
    }

    delay(5);
    turnMotorsOff();

    // Save the current position to EEPROM
    savePosition();

    delay(50);
}

void rotateMotor()
{
    // Increment first minute digit
    currentIndex[3]++;

    if (currentIndex[3] == 10)
    {
        // Increment second minute digit
        currentIndex[2]++;

        // Increment hours
        if (currentIndex[2] == 6)
        {
            // Reset to 00:00 after 23:59
            if (currentIndex[1] >= 3 && currentIndex[0] % 3 == 2)
            {
                currentIndex[1] = 0;
                currentIndex[0] = 0;
            }
            else
            {
                currentIndex[1]++;

                if (currentIndex[1] == 10)
                {
                    currentIndex[0]++;
                }
            }
        }
    }

    moveMotors();
}

void turnMotorsOff()
{
    steppers[0].disableOutputs();
    steppers[1].disableOutputs();
    steppers[2].disableOutputs();
    steppers[3].disableOutputs();
}

// ============================================================================
// ARDUINO CORE FUNCTIONS
// ============================================================================

void setup()
{
    // Initialize serial port
    Serial.begin(115200);

    // Initialize EEPROM and load last position
    EEPROM.begin(EEPROM_SIZE);
    loadPosition();

    // Set up the encoder
    encoder.attachHalfQuad(DT, CLK);
    encoder.setCount(0);

    // Configure the button
    pinMode(BTN, INPUT_PULLUP);

    for (int i = 0; i < 4; i++)
    {
        steppers[i].setMaxSpeed(800.0);
        steppers[i].setAcceleration(4400.0);
    }

    // Initialize timing for running mode
    motorCounter = 0;
    last_time = micros();
}

void loop()
{
    // Update time delta
    unsigned long time = micros();
    float delta_ms = (time - last_time) / 1000.0;
    last_time = time;

    // Update rotary encoder when not running
    if (!isRunning)
        encoderOffset();

    // Update button state
    int lastButtonState = currentButtonState;
    currentButtonState = digitalRead(BTN);

    // Button pressed
    if (lastButtonState == HIGH && currentButtonState == LOW)
    {
        buttonPressStart = time;
    }

    // Button released
    if (lastButtonState == LOW && currentButtonState == HIGH)
    {
        Serial.println("Button Pressed");

        turnMotorsOff();

        // Stop running mode and enter calibration
        if (isRunning)
        {
            Serial.println("start calibration");

            isRunning = false;
            selectedStepper = 0;

            // Reset encoder state
            encoderState = 0;
            encoder.setCount(0);

            // Long press (>2 sec) starts segment calibration
            if ((time - buttonPressStart) / 1000.0 > 2000)
            {
                calibrationMode = true;
                zeroMotor();
            }
        }
        else if (calibrationMode)
        {
            selectedStepper = (selectedStepper + 1) % 4;

            // Finished calibrating all digits?
            if (selectedStepper == 0)
            {
                Serial.println("finished calibration");
                calibrationMode = false;
            }
            else
            {
                zeroMotor();
            }
        }
        // Cycle through digits in setting mode
        else
        {
            selectedStepper = (selectedStepper + 1) % 4;

            // All digits set, start running
            if (selectedStepper == 0)
            {
                Serial.println("finished setting");
                motorCounter = 0;
                isRunning = true;
            }
        }
    }

    if (isRunning)
        motorCounter += delta_ms;

    // Update clock at configured interval
    if (motorCounter >= clockUpdateInterval)
    {
        motorCounter -= clockUpdateInterval;
        rotateMotor();
    }

    delay(10);
}
