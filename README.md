# Mecanum AI Robot

![Status: In Development](https://img.shields.io/badge/Status-In%20Development-orange.svg)
![Platform: ESP32 & Arduino](https://img.shields.io/badge/Platform-ESP32%20%7C%20ATmega328P-blue.svg)
![Control: PID & TinyML](https://img.shields.io/badge/Control-PID%20%7C%20Fuzzy%20%7C%20TinyML-success.svg)

**Mecanum AI Robot** is an educational and research project focused on an autonomous robot equipped with omnidirectional (Mecanum) wheels. The project's goal is to combine classical control algorithms (PID, Fuzzy Logic) with modern machine learning approaches (TinyML) on microcontrollers.

---

## About the Project

This robot is being developed as a versatile platform for studying sensor fusion, real-time signal processing, and artificial intelligence algorithms. Thanks to the omnidirectional wheels, the robot is capable of moving in any direction without changing its body orientation.

### Key Features (In Development):
* **Omnidirectional Movement:** Moving sideways, diagonally, and rotating in place.
* **Obstacle Avoidance:** Evading obstacles using an array of ultrasonic sensors.
* **Line Following:** High-precision line tracking.
* **Smart Control:** Transitioning from classical PID control (with stiction compensation) to fuzzy logic and neural networks (TinyML).

---

## System Architecture

To ensure real-time algorithm execution without delays, the project utilizes a dual-processor (Master/Slave) architecture:

1. **Slave (Sensor Hub - Arduino Pro Mini):**
   * Handles low-level real-time data collection via hardware interrupts.
   * Reads ticks from 4 optical wheel encoders.
   * Asynchronously polls ultrasonic sensors.
   * Packages all data and sends it to the main controller via UART (115200 baud).

2. **Master (Main Brain - ESP32):**
   * Receives data packets from the sensor hub.
   * Calculates speeds, filters noise, and manages 4 individual PID controllers.
   * Receives commands via Bluetooth/Wi-Fi and executes high-level logic (Fuzzy / TinyML).
   * Supports OTA (Over-The-Air) updates for flashing both itself and the Slave controller wirelessly.

---

## Hardware

| Component | Model / Description | Quantity | Purpose |
| :--- | :--- | :---: | :--- |
| **Main MCU** | ESP32 DevKit V4 | 1 | Brain, computations, Bluetooth/Wi-Fi, PID. |
| **Sensor MCU** | Arduino Pro Mini (ATmega328P)| 1 | Data collection from encoders and sonars (Slave). |
| **Motors** | TT Motor (Yellow) | 4 | Wheel drive. |
| **Motor Drivers** | DRV8833 | 2 | Motor power control (2 motors per driver). |
| **Encoders** | Optical Speed Sensor (Blue 3-pin)| 4 | Speed feedback (Lichtsluis). |
| **Sonars** | HY-SRF05 | 3 | Distance measurement (Left, Center, Right). |
| **IR Array** | QTR-8A | 1 | Analog sensor for line following. |

### Wiring Diagram
[![Electrical Schematic](assets/Schematic.png)](assets/Schematic.pdf)

---

## Software & Algorithms

* **Modular C++ Architecture:** The ESP32 code is divided into logical classes (`Chassis`, `AvrLink`, `CommandParser`, `PIDController`) adhering to the Single Responsibility Principle.
* **Stiction Boost (Kickstart):** A custom modification of the PID controller to overcome the static friction of cheap gearboxes, providing a starting impulse for smooth movement at low speeds.
* **Anti-Windup:** Protection against integral error accumulation during starting impulses to prevent erratic motor behavior.

---

## Development Team

* **Danylo Pohuliai** — Lead Developer (Hardware Architecture, C++ Firmware, Control Theory).
* **Tymofii Ostapchuk** ([@TymofiiOstapchuk](https://github.com/TymofiiOstapchuk)) — AI Specialist (TinyML, Fuzzy Logic Integration).

---
*Built with a passion for robotics. 2026.*