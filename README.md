
# SafeRide – Smart Alcohol Detection & Accident Alert System

## Project Description
SafeRide is an IoT-based vehicle safety system developed using ESP32. It uses an MQ2 sensor to monitor sensor readings and an MPU6050 accelerometer to detect possible accidents.

The system provides alcohol detection indication, vehicle motor control, accident detection, a cancellation option, and simulated emergency alerts with a fixed demo location.

## Objectives
- To monitor alcohol-related sensor readings.
- To detect possible vehicle accidents.
- To control the motor based on the detected condition.
- To provide a buzzer alert during accident detection.
- To display system status and location on an LCD.

## Hardware Components
- ESP32
- MQ2 Sensor
- MPU6050 Accelerometer
- 16x2 I2C LCD
- A4988 Stepper Motor Driver
- Stepper Motor
- Buzzer
- Push Button
- Connecting Wires

## Software Used
- Arduino IDE
- Embedded C/C++ 
- GitHub

## Working Principle
1. The MQ2 sensor reads the sensor value.
2. The ESP32 checks the reading against the configured threshold.
3. The MPU6050 detects changes in acceleration.
4. When a possible accident is detected, a five-second cancellation countdown starts.
5. If not cancelled, the buzzer activates and a simulated emergency alert is displayed.
6. The LCD displays system status and the demo location.

## Project Files
- `Safe ride.ino` – ESP32 source code
- `mini12.pdf` – Project report
- `saferide(roll_21,55,63).pdf` – Project presentation in PDF format

## Important Note
This version demonstrates simulated emergency alerts through the Serial Monitor. It does not send real SMS messages or obtain live GPS location. MQ2 readings alone cannot reliably confirm alcohol consumption.

## Applications
- Vehicle safety demonstration
- Accident detection prototypes
- IoT-based safety systems
- Educational projects

## Conclusion
SafeRide demonstrates how IoT technology can be used to develop a vehicle safety prototype with sensor monitoring, accident detection, motor control, and simulated emergency alerts.
