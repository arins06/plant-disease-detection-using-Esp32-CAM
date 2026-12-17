<div align="center">

<!-- Optional banner: see docs/images/banner.png -->
<img src="docs/images/banner.png" alt="Plant Disease Detection using ESP32-CAM, Deep Learning and Cloud" width="100%">

# 🌿 Plant Disease Detection using ESP32-CAM, Deep Learning and Cloud

**A low-cost IoT system that looks at a plant leaf through an ESP32-CAM and tells you, in seconds, whether it is healthy or diseased.**

![Python](https://img.shields.io/badge/Python-3.12-3776AB?logo=python&logoColor=white)
![FastAPI](https://img.shields.io/badge/FastAPI-009688?logo=fastapi&logoColor=white)
![TensorFlow Lite](https://img.shields.io/badge/TensorFlow%20Lite-FF6F00?logo=tensorflow&logoColor=white)
![ESP32-CAM](https://img.shields.io/badge/ESP32--CAM-E7352C?logo=espressif&logoColor=white)
![Render](https://img.shields.io/badge/Backend-Render-46E3B7?logo=render&logoColor=white)

</div>

---

## 📸 Demo

<p align="center">
  <img src="docs/images/dashboard-demo.png" alt="Dashboard showing live camera feed and a disease prediction" width="850">
</p>

Press **Capture & analyse** on the dashboard → the ESP32-CAM takes a photo → the cloud AI model checks it → the dashboard shows **Healthy**, **Diseased (disease name)** or **Uncertain**, with a confidence score.

---

## 📑 Table of contents

- [What is this project?](#-what-is-this-project)
- [Features](#-features)
- [How it works](#-how-it-works)
- [Tech stack](#-tech-stack)
- [Repository structure](#-repository-structure)
- [Hardware you need](#-hardware-you-need)
- [Getting started](#-getting-started)
- [API reference](#-api-reference)
- [Machine learning](#-machine-learning)
- [Configuration](#-configuration)
- [Troubleshooting](#-troubleshooting)
- [Limitations](#-limitations)
- [Roadmap](#-roadmap)
- [Contributing](#-contributing)
- [Acknowledgements](#-acknowledgements)
- [Author](#-author)

---

## 🌱 What is this project?

Plant diseases reduce crop yield, and they are often noticed late. Expert inspection is not always available, and manual checking is slow.

This project is a working prototype of an **automatic leaf-checking system**:

1. A cheap **ESP32-CAM** module looks at a leaf and streams live video.
2. A **web dashboard** shows the video and has a **Capture** button.
3. The photo is sent to a **cloud backend** that runs a **deep learning model** (MobileNetV2).
4. The result appears on the dashboard: **Healthy**, **Powdery mildew**, **Rust**, or **Uncertain – retake photo**.

The heavy AI work runs in the cloud, so the tiny microcontroller only needs to take photos and send them.

> ⚠️ This is an educational prototype. It recognises only three conditions (see [Limitations](#-limitations)) and is not a replacement for an agricultural expert.

---

## ✨ Features

- 📷 **Live camera view** streamed straight from the ESP32-CAM to the dashboard
- 🖱️ **One-click capture** from the dashboard (works through the cloud, no ports to open on your router)
- 🧠 **Deep learning classifier** (MobileNetV2, transfer learning) for Healthy / Powdery mildew / Rust
- ⚡ **Small & fast model:** 2.4 MB quantized TFLite, about 45 ms per image
- ☁️ **FastAPI backend** that you can deploy for free on Render
- 🎯 **Confidence threshold:** unsure results are shown as *Uncertain – retake photo* instead of a wrong guess
- 🔐 **Optional API key** to protect the device endpoints
- 🧪 **Test tools:** automated API tests and a script that pretends to be the ESP32, so you can test without hardware
- 📊 **Honest evaluation:** accuracy measured on the dataset **and** on photos from the real camera

---

## 🔧 How it works

```mermaid
flowchart LR
    subgraph Field["Same Wi-Fi network"]
        CAM["📷 ESP32-CAM<br/>(OV3660)"]
        DASH["🖥️ Dashboard<br/>(browser on laptop)"]
        CAM -- "live video (MJPEG)<br/>http://ESP_IP:81/stream" --> DASH
    end

    subgraph Cloud["Cloud (Render)"]
        API["⚙️ FastAPI backend<br/>+ TFLite model"]
    end

    DASH -- "1. capture request<br/>4. get result" --> API
    CAM -- "2. ask: should I capture?<br/>3. upload photo (JPEG)" --> API
```

### What happens when you press *Capture*

```mermaid
sequenceDiagram
    participant D as Dashboard
    participant B as Backend (FastAPI + AI model)
    participant E as ESP32-CAM

    D->>B: POST /capture-request
    loop every 3 seconds
        E->>B: GET /command
    end
    B-->>E: capture = true (only once)
    E->>E: take a photo
    E->>B: POST /predict (JPEG)
    B->>B: resize, run model, store result
    loop every ~1.5 seconds
        D->>B: GET /latest
    end
    B-->>D: label, confidence, photo
```

**Why does the ESP32 ask the backend instead of the backend telling it?**
The ESP32 sits behind a Wi-Fi router (NAT), so the cloud cannot open a connection to it. The device can only make outgoing requests, so it checks for commands regularly. This is a standard IoT pattern.

**Why does the live video not go through the cloud?**
Streaming video through a free cloud server would be slow, and browsers block plain `http` video on `https` pages. So the dashboard runs on your laptop, on the same Wi-Fi as the camera, and the video comes directly from the ESP32.

---

## 🧰 Tech stack

| Part | Technology |
|---|---|
| Camera device | ESP32-CAM (AI-Thinker pinout, OV3660 sensor), Arduino C++ |
| AI model | MobileNetV2 (transfer learning), TensorFlow / Keras, exported as quantized TFLite |
| Backend | Python 3.12, FastAPI, Uvicorn, OpenCV, `ai-edge-litert` |
| Hosting | Render (free tier) |
| Dashboard | HTML, CSS, vanilla JavaScript (single file) |
| Training | Google Colab (free GPU) |

---

## 📁 Repository structure

```text
plant-disease-detection-using-Esp32-CAM/
├── main.py                  # FastAPI backend: model loading, preprocessing, endpoints
├── models/
│   ├── plant_disease_quantized.tflite   # trained model used by the backend
│   └── class_names.json                 # class order: Healthy, Powdery, Rust
├── requirements.txt         # server dependencies
├── requirements-dev.txt     # + test tools
├── test_api.py              # automated API tests
├── simulate_esp32.py        # pretends to be the ESP32 (no hardware needed)
├── esp32-code/
│   └── esp32_plant_cam/
│       └── esp32_plant_cam.ino          # ESP32-CAM firmware
├── frontend/
│   └── dashboard.html       # the dashboard (open in a browser)
├── notebooks/               # Colab training notebook (optional)
├── docs/images/             # screenshots used in this README
└── README.md
```

---

## 🛒 Hardware you need

| Item | Notes |
|---|---|
| **ESP32-CAM** module | AI-Thinker style board with PSRAM. Tested with the **OV3660** sensor (OV2640 also works) |
| USB programmer | An ESP32-CAM-MB base board, or a USB-to-serial (FTDI) adapter |
| **5 V power supply**, 1 A or more | A weak supply causes resets and Wi-Fi drops |
| 2.4 GHz Wi-Fi | The ESP32 does not support 5 GHz |
| A laptop or PC | To open the dashboard on the same Wi-Fi |

<p align="center">
  <img src="docs/images/hardware-setup.png" alt="ESP32-CAM hardware setup" width="600">
</p>

---

## 🚀 Getting started

### Prerequisites

- Python 3.10+ (3.12 recommended)
- [Arduino IDE](https://www.arduino.cc/en/software) 2.x with the **esp32 by Espressif Systems** board package (3.x)
- A free [Render](https://render.com) account (only for cloud deployment)
- Git

### 1. Clone the repository

```bash
git clone https://github.com/arins06/plant-disease-detection-using-Esp32-CAM.git
cd plant-disease-detection-using-Esp32-CAM
```

### 2. Run the backend locally

```bash
# create and activate a virtual environment
python -m venv venv
source venv/bin/activate          # Windows: venv\Scripts\activate

# install dependencies
pip install -r requirements-dev.txt

# start the server
uvicorn main:app --reload --port 8000
```

Open <http://localhost:8000/docs> to try every endpoint in the browser, and <http://localhost:8000/health> to check that the model loaded.

**Test it without any hardware:**

```bash
pytest -q                                              # automated API tests
python simulate_esp32.py --image leaf.jpg              # upload one photo
python simulate_esp32.py --image leaf.jpg --poll       # behave like the real ESP32
```

With `--poll` running, call `POST /capture-request` (from the `/docs` page) and watch the script react.

### 3. Deploy the backend to Render (free)

1. Push this repository to your own GitHub account.
2. On Render: **New → Web Service** → connect the repository.
3. Settings:

   | Setting | Value |
   |---|---|
   | Build command | `pip install -r requirements.txt` |
   | Start command | `uvicorn main:app --host 0.0.0.0 --port $PORT` |
   | Environment variable | `PYTHON_VERSION` = `3.12.3` |
   | Environment variable (recommended) | `API_KEY` = a long random string |

4. After the deploy finishes, open `https://<your-app>.onrender.com/health`. You should see `"model_loaded": true`.

> 💤 On the free tier the server sleeps when idle, so the first request can take 30–60 seconds. Open `/health` (or press **Wake server** on the dashboard) before a demo.

### 4. Flash the ESP32-CAM

1. In Arduino IDE, install **esp32 by Espressif Systems** (Boards Manager).
2. Open `esp32-code/esp32_plant_cam/esp32_plant_cam.ino`.
3. Select **Tools → Board → AI Thinker ESP32-CAM** and set **PSRAM → Enabled**.
4. Edit the settings at the top of the file:

   ```cpp
   const char* WIFI_SSID     = "YOUR_WIFI_NAME";
   const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
   const char* BACKEND_URL   = "https://your-app.onrender.com";  // no trailing slash
   const char* API_KEY       = "";   // same value as API_KEY on Render ("" if you did not set one)
   ```

5. Upload, then open the **Serial Monitor at 115200 baud**. You should see the camera sensor detected, the Wi-Fi connection, and the camera's **IP address**. Note the IP.

> 🔐 **Never commit your real Wi-Fi password or API key.** Keep the placeholder values in the repository.

### 5. Open the dashboard

1. Open `frontend/dashboard.html` by double-clicking it (or run `python -m http.server 5500` inside the `frontend` folder and visit <http://localhost:5500/dashboard.html>).
2. Enter your **Backend URL** and the **ESP32-CAM IP address**, then press **Save & connect**.
3. The live video appears. Press **Wake server** if the backend shows as sleeping.

> ⚠️ Open the dashboard from your laptop (a `file://` or `http://localhost` page) and keep it on the **same Wi-Fi** as the camera. If the page is served over `https://`, the browser will block the camera's plain-http video stream.

### 6. Use it

1. Hold a leaf in front of the camera with **good light** and a **plain background**, close enough to fill most of the frame.
2. Press **Capture & analyse**.
3. After a few seconds the result card shows the photo, the verdict, the confidence and the probability of each class.

<p align="center">
  <img src="docs/images/dashboard-demo.jpeg" alt="Result card on the dashboard" width="700">
</p>

---

## 🔌 API reference

Live API docs are available at `/docs` on your server.

| Endpoint | Used by | What it does |
|---|---|---|
| `GET /health` | anyone | Server and model status. Also wakes a sleeping server |
| `POST /capture-request` | dashboard | Sets the "please capture" flag. Returns `409` if a capture is already in progress |
| `GET /command` | ESP32 (every 3 s) | Returns `{"capture": true}` exactly once per request |
| `POST /predict` | ESP32 | Body = raw JPEG (or a multipart field named `file`). Runs the model and returns the prediction |
| `GET /latest` | dashboard | `{"status": "idle \| requested \| capturing", "result": {...}}` |
| `GET /latest.jpg` | dashboard | The last captured photo |

When `API_KEY` is set, `/command` and `/predict` require the header `X-API-Key: <your key>`.

**Example**

```bash
curl -X POST "https://<your-app>.onrender.com/predict" \
     -H "Content-Type: image/jpeg" \
     -H "X-API-Key: <your key>" \
     --data-binary @leaf.jpg
```

```json
{
  "id": 4,
  "label": "Powdery",
  "disease": "Powdery mildew",
  "confidence": 0.91,
  "healthy": false,
  "uncertain": false,
  "probabilities": { "Healthy": 0.05, "Powdery": 0.91, "Rust": 0.04 },
  "timestamp": "2026-12-02T10:32:11+00:00",
  "image_url": "/latest.jpg?id=4"
}
```

`uncertain` is `true` when the top confidence is below `CONF_THRESHOLD` (default 70 %). The dashboard then shows *Uncertain – retake photo*.

---

## 🧠 Machine learning

### Dataset

A Kaggle plant-leaf dataset with **3 classes**: `Healthy`, `Powdery` (powdery mildew) and `Rust`. It comes pre-split (see the [reference notebook](https://www.kaggle.com/code/vad13irt/plant-disease-classification) that uses it):

| Split | Images | Purpose |
|---|---|---|
| Train | 1,322 | the model learns from these |
| Validation | 60 | pick the best checkpoint, early stopping |
| Test | 150 | used once at the end for the final accuracy |

### Model and training

- **Base model:** MobileNetV2 pretrained on ImageNet (**transfer learning**), input 224 × 224.
- **Phase 1:** train only the new classifier head (Adam, learning rate 1e-3).
- **Phase 2:** fine-tune the top 30 layers (learning rate 1e-5).
- **Augmentation** (training only): flips, rotation, zoom, shifts, brightness, contrast.
- **Callbacks:** early stopping, best-checkpoint saving, learning-rate reduction.
- **Export:** dynamic-range **quantized TFLite** (about 2.4 MB) so the backend runs without the heavy full TensorFlow package.

### Results

**On the dataset test set (150 images)**

| Metric | Result |
|---|---|
| Accuracy (Keras) | **96.0 %** (144 / 150) |
| Macro F1-score | 96.03 % |
| Accuracy (quantized TFLite) | 95.33 % |
| Healthy vs diseased only | about 97.3 % |
| Model size / speed | 2.4 MB, about 45 ms per image |

Confusion matrix (rows = actual, columns = predicted):

| | Healthy | Powdery | Rust |
|---|---|---|---|
| **Healthy** | 48 | 2 | 0 |
| **Powdery** | 2 | 48 | 0 |
| **Rust** | 0 | 2 | 48 |

<p align="center">
  <img src="docs/images/confusion-matrix.png" alt="Confusion matrix on the test set" width="420">
  <img src="docs/images/training-curves.png" alt="Training and validation curves" width="640">
</p>

**On photos from our own ESP32-CAM**

| Model | Accuracy |
|---|---|
| Keras | 80.0 % (24 / 30) |
| Quantized TFLite | 76.7 % (23 / 30) |

> 📝 This was measured on only about 30 photos of **Healthy and Powdery** leaves (no Rust photos), so one photo changes the number by about 3 points. The drop from 96 % is expected: dataset images are cleaner than photos from a low-cost camera (different colours, focus, lighting and backgrounds). This is called the **domain gap**. Fine-tuning with your own photos is the main way to improve it.

### Preprocessing contract (must match training)

The backend does exactly this for every photo:

1. Decode the JPEG → **RGB**
2. **Bilinear** resize to **224 × 224**
3. Keep raw pixel values **0–255** as `float32` (the model rescales to −1…1 internally)

> Do **not** divide by 255 and do not use a different resize method; a mismatch silently lowers accuracy.

### Use your own model

1. Train and export a TFLite model with a float32 input (see the Colab notebook in `notebooks/`).
2. Replace `models/plant_disease_quantized.tflite` and `models/class_names.json`. The order of names in `class_names.json` must match the model's outputs.
3. Restart the backend.

---

## ⚙️ Configuration

Backend settings are environment variables:

| Variable | Default | Meaning |
|---|---|---|
| `CONF_THRESHOLD` | `0.70` | Below this confidence a result is marked *uncertain* |
| `API_KEY` | *(empty)* | If set, `/command` and `/predict` require the `X-API-Key` header |
| `MAX_IMAGE_BYTES` | `3000000` | Maximum upload size |
| `ALLOWED_ORIGINS` | `*` | CORS origins allowed to call the API (comma separated) |
| `MODEL_PATH` | `models/plant_disease_quantized.tflite` | Model file location |
| `CLASSES_PATH` | `models/class_names.json` | Class names file location |

Firmware settings (top of `esp32_plant_cam.ino`):

| Setting | Meaning |
|---|---|
| `POLL_INTERVAL_MS` | How often the camera asks the backend for a capture command (default 3000) |
| `FRAME_SIZE` / `JPEG_QUALITY` | Photo size and quality (default VGA 640 × 480, quality 12) |
| `FLIP_VERTICAL` | Flip the image for OV3660 modules that appear upside-down |
| `FLASH_ON_CAPTURE` | Use the on-board white LED as a flash |

---

## 🩺 Troubleshooting

| Problem | What to check |
|---|---|
| **Live video is black or never loads** | The camera serves **one viewer at a time**: close any other tab showing the stream. Check the IP address, that the laptop is on the same Wi-Fi, and that the dashboard is not served over `https`. |
| **Dashboard says "Backend not reachable"** | The free Render server is probably asleep. Press **Wake server** or open `/health` and wait up to a minute. |
| **Serial Monitor: `connection refused` / TLS errors** | Weak Wi-Fi or power. Read the `[net]` lines (signal strength, free memory, DNS result), move the board closer to the router and use a good 5 V supply. |
| **Serial Monitor: `401`** | The `API_KEY` in the firmware does not match the one set on Render. |
| **Capture button returns "already in progress" (409)** | A capture is already running. Wait for it to finish (it resets after at most 60 s). |
| **"No photo arrived"** | The ESP32 is off, not on Wi-Fi, or cannot reach the backend. Check its Serial Monitor. |
| **Image is upside-down** | Toggle `FLIP_VERTICAL` in the firmware. |
| **Random resets / "Brownout detector"** | Power supply is too weak. Use a stable 5 V ≥ 1 A supply and a short, good USB cable. |
| **Result is often "Uncertain"** | Improve lighting, focus and background; move the leaf closer. You can also tune `CONF_THRESHOLD`. |
| **Compile error about `pin_sccb_sda`** | You have an older ESP32 board package. Rename it to `pin_sscb_sda`, or update to esp32 core 3.x. |
| **Cannot upload to the ESP32-CAM** | With an FTDI adapter, connect **IO0 to GND** while resetting to enter upload mode, then remove it after uploading. |

---

## 🚧 Limitations

- Only **three classes** (Healthy, Powdery mildew, Rust). Other diseases, or a non-leaf image, are forced into one of these three, which is why the confidence threshold matters.
- Accuracy on a real ESP32-CAM (about 77–80 % on a small test) is lower than on the dataset (96 %).
- The live video works only on the **same Wi-Fi** as the camera, and only for **one viewer** at a time.
- The free Render tier **sleeps when idle** and keeps results **in memory only** (lost on restart).
- A few seconds pass between pressing Capture and the photo being taken, because the camera polls every 3 seconds.
- For the demo, the ESP32 **does not verify the HTTPS certificate** of the backend.

---

## 🗺️ Roadmap

- [ ] Fine-tune the model with photos from the real camera and re-measure accuracy
- [ ] Stronger camera-style augmentation (noise, blur, colour shifts) and a *not a leaf* class
- [ ] More plants and diseases (for example the full PlantVillage dataset)
- [ ] Store results in a database with history and charts
- [ ] Alerts (WhatsApp, SMS or email) when disease is detected
- [ ] Soil-moisture / water-need detection and an optional servo mount to aim the camera
- [ ] Dashboard reachable from anywhere (not only the local Wi-Fi)
- [ ] Verify HTTPS certificates on the ESP32

---

## 🤝 Contributing

Suggestions and pull requests are welcome.

1. Fork the repository and create a branch: `git checkout -b feature/my-idea`
2. Make your change and run `pytest -q`
3. Open a pull request describing what you changed and why

---

## 🙏 Acknowledgements

- Kaggle dataset and the [Plant Disease Classification notebook](https://www.kaggle.com/code/vad13irt/plant-disease-classification)
- M. Sandler et al., *MobileNetV2: Inverted Residuals and Linear Bottlenecks*, CVPR 2018
- S. P. Mohanty, D. P. Hughes, M. Salathé, *Using Deep Learning for Image-Based Plant Disease Detection*, Frontiers in Plant Science, 2016
- [FastAPI](https://fastapi.tiangolo.com/), [TensorFlow Lite / LiteRT](https://ai.google.dev/edge/litert), [OpenCV](https://opencv.org/) and Espressif's [esp32-camera](https://github.com/espressif/esp32-camera) library

---

## 👤 Author

Built by **Arin** ([@arins06](https://github.com/arins06)) as an IoT Cloud mini project.

If this project helped you, consider giving it a ⭐ on GitHub.
