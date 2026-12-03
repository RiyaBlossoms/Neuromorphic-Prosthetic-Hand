# Neuromorphic Prosthetic Hand

### EMG-Based Gesture Classification Using an Embedded Spiking Neural Network

## Overview

This project explores an embedded neuromorphic prosthetic hand that uses surface Electromyography (sEMG) signals to identify muscle activity and control five servo-driven fingers.

A Spiking Neural Network (SNN) is trained using Python and snnTorch. Its trained parameters are exported and used in a C++ implementation running on an ESP32.

The objective is to perform gesture classification and prosthetic hand actuation without requiring a computer during operation.

## System Architecture

1. **EMG Signal Acquisition:** An EMG sensor captures muscle activity from the forearm.
2. **Calibration:** The ESP32 records Rest and Flex signal levels to normalize the sensor readings.
3. **Feature Extraction:** Four time-domain features are calculated:
   - Root Mean Square (RMS)
   - Mean Absolute Value (MAV)
   - Waveform Length
   - Variance
4. **SNN Classification:** The extracted features are processed by an embedded Spiking Neural Network to classify Rest and Flex states.
5. **Finger Actuation:** The ESP32 communicates with a PCA9685 servo driver to control five servo motors.

## Model Training

- Dataset: NinaPro DB1
- Framework: PyTorch and snnTorch
- Architecture: 4 input neurons, 16 hidden neurons and 2 output neurons
- Neuron model: Leaky Integrate-and-Fire (LIF)
- Classes: Rest and Flex
- Training: Offline using Python

## Embedded Deployment

The trained model parameters are exported into `snn_weights.h`.

The C++ firmware implements the SNN inference operations and hardware control logic on the ESP32.

The embedded system performs signal processing, classification and servo actuation independently of the training computer.

## Hardware

- ESP32 development board
- Surface EMG sensor
- PCA9685 servo driver
- Five servo motors
- Prosthetic hand mechanism

## Repository Structure

```text
Neuromorphic-Prosthetic-Hand/
├── README.md
├── capstonee1.ipynb
└── prosthetic_hand/
    ├── prosthetic_hand.ino
    └── snn_weights.h
```

## Technologies

- Python
- PyTorch
- snnTorch
- NumPy
- C++
- ESP32
- Arduino IDE
- PCA9685

## Project Status

Academic capstone project. The system combines offline SNN training with embedded inference and physical prosthetic hand actuation.
