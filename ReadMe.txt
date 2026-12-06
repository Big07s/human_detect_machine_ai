# Human Detection & AI Voice Assistant

An AI-powered robotic assistant combining real-time human detection, object tracking, voice recognition, and voice interaction with ESP32 hardware.

## Overview

**Human Detection & AI Voice Assistant** is a Python-based project designed to give a mobile robot the ability to detect and follow a person, understand voice commands, communicate using AI, and play audio.

The system combines computer vision, speech processing, and embedded hardware into one integrated project.

## Features

- **Human Detection** — YOLO-based human detection using a custom trained model.
- **Object Tracking** — ByteTrack tracking to maintain the target's identity.
- **Person Following** — Determines whether the target is to the left, right, or center.
- **Voice Recognition** — Captures and processes voice input from an ESP32 microphone.
- **AI Assistant (Gera)** — Uses Ollama and Gemma 3 to understand commands and generate responses.
- **Text-to-Speech** — Generates Russian speech using Edge TTS.
- **Audio Playback** — Converts generated audio into WAV/PCM formats for ESP32 playback.
- **Music Playback** — Plays selected PCM audio files.
- **ESP32 Integration** — Communicates with ESP32 hardware through HTTP endpoints.

## Technologies

| Technology | Purpose |
|---|---|
| Python | Main programming language |
| OpenCV | Image processing |
| YOLO | Human detection |
| ByteTrack | Object tracking |
| Flask | HTTP server |
| ESP32 / ESP32-CAM | Hardware and camera |
| Ollama | Local AI inference |
| Gemma 3 1B | AI language model |
| SpeechRecognition | Speech recognition |
| Edge TTS | Text-to-speech |
| FFmpeg | Audio conversion |
| NumPy | Image and numerical processing |

## Project Structure

```text
human_detect_machine_ai/
│
├── esp_cam_voice_and_sound/
│   └── ESP32 camera, microphone and audio firmware
│
├── music/
│   └── Audio files and music resources
│
├── best.pt
│   └── Custom YOLO model weights
│
├── gera_server_yolo.py
│   └── Human detection and tracking
│
├── gera_server_mic_song.py
│   └── Voice assistant, AI processing and audio server
│
├── recorded.wav
│   └── Recorded audio file
│
└── README.md
```

## Requirements

- Python 3
- ESP32 or ESP32-CAM
- Microphone and speaker hardware
- FFmpeg
- Ollama
- A computer capable of running YOLO inference

## Installation

### 1. Clone the repository

```bash
git clone https://github.com/Big07s/human_detect_machine_ai.git

cd human_detect_machine_ai
```

### 2. Create a virtual environment

```bash
python3 -m venv venv

source venv/bin/activate
```

### 3. Install Python dependencies

```bash
pip install opencv-python ultralytics requests numpy Flask SpeechRecognition edge-tts ollama
```

### 4. Install FFmpeg

On Debian / Ubuntu:

```bash
sudo apt install ffmpeg
```

### 5. Install Ollama model

```bash
ollama pull gemma3:1b
```

Make sure Ollama is running before starting the assistant.

## Configuration

Before running the system, check:

- ESP32-CAM network address (`esp_cam.local`).
- Camera capture endpoint (`/capture`).
- ESP32 audio communication settings.
- Music directory paths.
- YOLO model path (`best.pt`).
- Ollama model configuration.

**Important:** The Python scripts currently reference a `muzika/` directory, while the repository contains a `music/` directory. Make sure these paths match before running the assistant.

## Running the Project

Start the main Python server:

```bash
python gera_server_mic_song.py
```

The Flask server listens on:

```text
http://0.0.0.0:5000
```

Available endpoints include:

| Endpoint | Method | Purpose |
|---|---|---|
| `/audio` | POST | Receive audio from ESP32 |
| `/commands` | GET | Send movement commands to ESP32 |

## How It Works

1. ESP32-CAM captures images.
2. Python receives camera frames.
3. YOLO detects people.
4. ByteTrack tracks the selected target.
5. The tracking system generates movement commands.
6. ESP32 sends microphone recordings to the Python server.
7. Gera processes voice commands using Ollama.
8. Edge TTS generates spoken responses.
9. Audio is converted and returned to ESP32.

## Project Status

This project is under active development.

New features, hardware improvements, and AI capabilities are being developed and integrated.

## Author

**Big07s**

GitHub: https://github.com/Big07s

---

*Built with Python, AI, computer vision, and ESP32.*
