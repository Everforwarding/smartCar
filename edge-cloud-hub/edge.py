import httpx
import asyncio
import random
import time


SERVER_URL = "http://192.168.16.229:8000/upload/detection"

async def start_vision_agent():
    # 模拟 YOLO 可能检测到的目标池
    target_pool = ["害虫", "杂草", "行人", "障碍物", "成熟果实"]
    
    async with httpx.AsyncClient() as client:
        print(" RDK X3 边缘模拟程序已启动...")
        while True:
            # 模拟推理过程：30% 概率触发检测结果
            if random.random() > 0.7:
                target = random.choice(target_pool)
                payload = {
                    "device_id": "RDK-X3-NODE-01",
                    "object": target,
                    "confidence": round(random.uniform(0.7, 0.98), 2),
                    "location": [random.randint(0, 640) for _ in range(4)]
                }
                
                print(f" 边缘端发现目标: {target}，正在请求云端决策...")
                
                try:
                    start_time = time.time()
                    response = await client.post(SERVER_URL, json=payload, timeout=10.0)
                    latency = round((time.time() - start_time) * 1000, 2)
                    
                    if response.status_code == 200:
                        res_data = response.json()
                        decision = res_data.get("ai_decision", "无建议")
                        print(f"云端反馈 ({latency}ms): {decision}")
                    else:
                        print(f"服务器异常: {response.status_code}")
                except Exception as e:
                    print(f"通信失败: {e}")
            
            # 模拟每秒检测 1 次
            await asyncio.sleep(1)

if __name__ == "__main__":
    try:
        asyncio.run(start_vision_agent())
    except KeyboardInterrupt:
        print("\n程序已停止")