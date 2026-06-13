# smart-door-lock-rfid-based-cloud
Cloud-Based Smart Door Lock using RFID Authentication, AWS Lambda, DynamoDB, Python, and Node.js
Smart Door Lock Cloud

# Smart Door Lock RFID Based Cloud

## Description

Smart Door Lock RFID Based Cloud is an IoT-based security system that combines RFID authentication, PIN verification, cloud computing, and real-time monitoring.

The system uses an ESP32 microcontroller, RFID reader, AWS Lambda, DynamoDB, and a web dashboard to provide secure access control, intrusion detection, cloud logging, and remote monitoring capabilities.

---

## Features

### Authentication & Security

* RFID Authentication
* PIN Verification
* Multi-Factor Authentication (RFID + PIN)
* Server-Side Validation
* UID Blacklist System
* Lockout Protection
* Intrusion Detection

### Monitoring & Notification

* Dashboard Monitoring
* Email Notification
* Camera Capture for Intrusion Events
* Audit Logging

### Cloud Features

* AWS Lambda Integration
* DynamoDB Cloud Database
* Remote Access Control
* Online & Offline Mode
* Offline Log Synchronization

---

## Hardware Components

1. ESP32 NodeMCU LoLin
2. RFID Reader RC522
3. RFID Cards / Tags
4. Breadboard
5. Jumper Wires
6. Servo Motor
7. Green LED
8. Red LED
9. 220Ω Resistors (2x)
10. Door Lock Mechanism
11. Iron Stick (Door Hook)
12. LCD I2C 16x2 Display (PCF8574)

---

## Tech Stack

### Hardware

* ESP32
* RC522 RFID Reader
* Servo Motor
* LCD I2C Display

### Programming Languages

* C++ (Arduino)
* Python
* JavaScript (Node.js)

### Cloud Services

* AWS Lambda
* Amazon DynamoDB
* Amazon EC2

### Tools

* Arduino IDE
* Visual Studio Code
* GitHub

---

## Project Structure

```text
smart-door-lock-cloud/

├── arduino/
│   └── smartdoorlock/
│       └── smartdoorlock.ino
│
├── backend/
│   └── server.js
│
├── lambda/
│   └── lambda_function.py
│
├── scripts/
│   ├── camera.py
│   └── listener.py
│
├── README.md
└── .gitignore
```

---

## Security Notice

Sensitive information such as AWS credentials, email passwords, API URLs, and environment variables are excluded from this repository.

---

## Author

Dimas Arya Rhamadhani

Cloud-Based Smart Door Lock System Project
