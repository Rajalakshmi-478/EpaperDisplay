"# EpaperDisplay" 
E-Paper Alert Display
Overview

This project uses an ESP32-S3 with a 4.2-inch E-Paper display to show alerts received from a remote server using HTTP and WebSocket.
It also includes a buzzer for alerts and a button to send responses back to the server.
The device automatically enters deep sleep to save power.

Features

Connects to Wi-Fi and fetches data from the server

Displays project name, user name, and message on the e-paper screen

Turns on buzzer when status is false

Button press clears alert and sends response

Auto deep sleep after timeout

Wakes up via external pins (GPIO21 or GPIO19)

Hardware Connections
Component	ESP32-S3 Pin
E-Paper CS	45
E-Paper DC	46
E-Paper RST	47
E-Paper BUSY	48
E-Paper PWR	7
Button	8
Buzzer	9
Wake Pin 1	21
Wake Pin 2	19
