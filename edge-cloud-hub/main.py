import os
from fastapi import FastAPI
from openai import OpenAI
import time
import json

app = FastAPI()
@app.get("/")
def read_root():
    return {"status": "success", "msg": "实验室服务器已上线", "endpoints": ["/data", "/upload/detection"]}
# 配置 DeepSeek 客户端
client = OpenAI(
    api_key="sk-5692798d2f334d5491adbac5f8da2911", 
    base_url="https://api.deepseek.com"
)

# 用于存储历史数据的文件
LOG_FILE = "detection_history.jsonl"

def get_ai_decision(target_info):
    """请求 DeepSeek 生成实时处理方案"""
    try:
        response = client.chat.completions.create(
            model="deepseek-chat",
            messages=[
                {"role": "system", "content": "你是一个嵌入式与智能农业专家。请根据边缘端上报的目标，给出一条具体的控制指令或建议，字数不超过15字。"},
                {"role": "user", "content": f"检测到目标：{target_info}"}
            ],
            stream=False
        )
        return response.choices[0].message.content
    except Exception as e:
        return f"AI决策链路异常: {str(e)}"

@app.post("/upload/detection")
async def upload_detection(data: dict):
    # 记录到达时间
    data["server_time"] = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime())
    
    # 核心逻辑：针对特定目标调用 AI
    target = data.get("object", "unknown")
    conf = data.get("confidence", 0)
    
    if conf > 0.5: # 设定置信度阈值
        decision = get_ai_decision(target)
        data["ai_decision"] = decision
        print(f"--- 收到数据: {target} (置信度:{conf}) ---")
        print(f"AI 建议: {decision}")
    
    # 持久化存储到 JSONL 文件
    with open(LOG_FILE, "a", encoding="utf-8") as f:
        f.write(json.dumps(data, ensure_ascii=False) + "\n")
    
    return {"status": "success", "ai_decision": data.get("ai_decision", "继续监测")}

@app.get("/data")
def get_history(limit: int = 10):
    """查看最近的检测记录"""
    history = []
    if os.path.exists(LOG_FILE):
        with open(LOG_FILE, "r", encoding="utf-8") as f:
            lines = f.readlines()
            for line in lines[-limit:]:
                history.append(json.loads(line))
    return history

if __name__ == "__main__":
    import uvicorn
    uvicorn.run(app, host="0.0.0.0", port=8000)

    # 启动uvicorn main:app --host 0.0.0.0 --port 8000 --reload