import cv2 
from ultralytics import YOLO
import requests
import numpy as np
import threading
import time



model = YOLO("best.pt")

target_id = None






def commands():
    global target_id

    print("Запрашиваю камеру...", flush=True)

    try:
        resp = requests.get(
            "http://esp_cam.local/capture",
            timeout=3
        )
        resp.raise_for_status()

        img = cv2.imdecode(
            np.frombuffer(resp.content, np.uint8),
            cv2.IMREAD_COLOR
        )

        if img is None:
            print("Ошибка: изображение не получено", flush=True)
            return "stop"

        print("Кадр получен", flush=True)

        h, w = img.shape[:2]
        screen_x = w / 2

        results = model.track(
            img,
            persist=True,
            tracker="bytetrack.yaml",
            verbose=False
        )

        boxes = results[0].boxes

        if boxes is not None and boxes.id is not None:
            for box, track_id in zip(boxes, boxes.id):
                track_id = int(track_id)

                if target_id is None:
                    target_id = track_id

                if track_id == target_id:
                    x1, y1, x2, y2 = box.xyxy[0].tolist()
                    center_x = (x1 + x2) / 2

                    if center_x < screen_x - 50:
                        print("ll", flush=True)
                        return "l"

                    elif center_x > screen_x + 50:
                        print("rr", flush=True)
                        return "r"

                    else:
                        print("ss", flush=True)
                        return "s"

        print("Человек не найден", flush=True)
        return "stop"

    except Exception as e:
        print("Ошибка камеры/YOLO:", e, flush=True)
        return "stop"


