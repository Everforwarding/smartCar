import cv2
import time
import requests
import threading
from flask import Flask, Response

# --- 配置区 ---
SERVER_URL = "http://192.168.16.248:8000/upload/detection"
app = Flask(__name__)
cap = cv2.VideoCapture(0) # 开启摄像头

def inference_loop():
    """实时推理与数据上报线程"""
    while True:
        ret, frame = cap.read()
        if not ret: continue

        # --- 这里模拟 YOLO 推理过程 ---
        # 实际开发时，这里调用 model.predict(frame)
        # 我们假设现在检测到了一个 "tractor" (拖拉机)
        if time.time() % 5 < 0.5: # 每5秒模拟一次上报
            data = {
                "object": "tractor",
                "confidence": 0.92,
                "location": [100, 150, 50, 50]
            }
            try:
                requests.post(SERVER_URL, json=data, timeout=0.5)
            except:
                pass
        
        # 在画面上画一个模拟框（演示用）
        cv2.rectangle(frame, (100, 100), (300, 300), (0, 255, 0), 2)
        cv2.putText(frame, "Tractor 0.92", (100, 90), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)
        
        # 将处理后的画面存入全局变量供推流使用
        global output_frame
        output_frame = frame.copy()

def generate():
    """生成视频流分片"""
    while True:
        global output_frame
        if 'output_frame' not in globals(): continue
        (flag, encodedImage) = cv2.imencode(".jpg", output_frame)
        if not flag: continue
        yield (b'--frame\r\n' b'Content-Type: image/jpeg\r\n\r\n' + bytearray(encodedImage) + b'\r\n')

@app.route("/video_feed")
def video_feed():
    return Response(generate(), mimetype="multipart/x-mixed-replace; boundary=frame")

if __name__ == "__main__":
    # 启动推理线程
    t = threading.Thread(target=inference_loop)
    t.daemon = True
    t.start()
    # 启动视频流服务（监听 8080 端口）
    app.run(host="0.0.0.0", port=8080, debug=False, threaded=True)