# Deployment Guide

## Requirements

- ESP-IDF v5.5.x
- ESP32-S3 target configured in the ESP-IDF environment
- USB connection for flashing and monitor

## Build

Run `build.bat`. The script is preconfigured for `C:\Espressif\frameworks\esp-idf-v5.5`.

## Flash

Run `flash.bat` and update the serial port if your board is not on `COM3`.

## Resource Preparation

- Put GIF assets under `/sdcard/gif`
- Put QR assets under `/sdcard/qr`
- Put optional prompt audio under `/sdcard/audio`
