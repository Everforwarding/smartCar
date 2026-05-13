import streamlit as st
import requests
import pandas as pd
import time
import plotly.express as px
from datetime import datetime

# -------------------------
# 页面配置
# -------------------------
st.set_page_config(
    page_title="边云协同农业监测系统",
    layout="wide"
)

# -------------------------
# 自定义样式
# -------------------------
st.markdown("""
<style>
.main { background-color: #0e1117; }
.stMetric { background-color: #1e2130; padding: 15px; border-radius: 10px; border: 1px solid #4a4a4a; }
h1, h2, h3 { color: #00d4ff !important; font-family: 'Courier New', monospace; }
</style>
""", unsafe_allow_html=True)

# -------------------------
# 配置
# -------------------------
DATA_URL = "http://127.0.0.1:8000/data"
VIDEO_URL = "http://192.168.16.229:8080/video_feed"
REFRESH_INTERVAL = 2  # 秒

# -------------------------
# 侧边栏控制
# -------------------------
st.sidebar.title(" 控制面板")
auto_refresh = st.sidebar.checkbox("自动刷新", True)
manual_refresh = st.sidebar.button("手动刷新")

# -------------------------
# 标题
# -------------------------
st.markdown("<h1 style='text-align: center;'> 智慧农业：边云协同视觉监控大屏</h1>", unsafe_allow_html=True)
st.markdown(
    f"<p style='text-align: center; color: #888;'>更新时间: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}</p>",
    unsafe_allow_html=True
)

# -------------------------
# 数据获取函数（优化版）
# -------------------------
@st.cache_data(ttl=1)
def load_data():
    """获取数据并处理异常"""
    try:
        res = requests.get(DATA_URL, timeout=3)
        if res.status_code == 200:
            data = res.json()
            if isinstance(data, list) and len(data) > 0:
                return pd.DataFrame(data)
            else:
                st.warning("API返回空数据")
    except requests.exceptions.ConnectionError:
        st.error(" 无法连接到数据服务，请检查FastAPI是否运行")
    except requests.exceptions.Timeout:
        st.warning(" 数据请求超时")
    except Exception as e:
        st.error(f" 数据获取错误: {str(e)}")
    
    return pd.DataFrame()

# 加载数据
df = load_data()

# -------------------------
# KPI 区域（优化版）
# -------------------------
k1, k2, k3, k4 = st.columns(4)

# 智能数据提取
def get_latest_data(df):
    """安全获取最新数据"""
    if df.empty:
        return "None", 0, 0
    
    latest = df.iloc[-1]
    latest_obj = latest.get("object", "None")
    latest_conf = latest.get("confidence", 0)
    total_records = len(df)
    
    # 数据验证
    if not isinstance(latest_conf, (int, float)):
        latest_conf = 0
    
    return latest_obj, latest_conf, total_records

latest_obj, latest_conf, total_records = get_latest_data(df)

# 动态KPI显示
kpi_style = """
<style>
.kpi-card {
    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
    padding: 20px;
    border-radius: 15px;
    text-align: center;
    color: white;
    box-shadow: 0 4px 6px rgba(0,0,0,0.1);
}
.kpi-value {
    font-size: 24px;
    font-weight: bold;
    margin: 10px 0;
}
.kpi-label {
    font-size: 14px;
    opacity: 0.9;
}
</style>
"""
st.markdown(kpi_style, unsafe_allow_html=True)

# KPI卡片
with k1:
    st.markdown("""
    <div class="kpi-card">
        <div class="kpi-label">系统状态</div>
        <div class="kpi-value"> 运行中</div>
    </div>
    """, unsafe_allow_html=True)

with k2:
    status_color = "" if latest_obj != "None" else ""
    st.markdown(f"""
    <div class="kpi-card">
        <div class="kpi-label">当前目标</div>
        <div class="kpi-value">{status_color} {latest_obj}</div>
    </div>
    """, unsafe_allow_html=True)

with k3:
    conf_color = "" if latest_conf > 0.7 else "" if latest_conf > 0.3 else ""
    st.markdown(f"""
    <div class="kpi-card">
        <div class="kpi-label">置信度</div>
        <div class="kpi-value">{conf_color} {latest_conf:.1%}</div>
    </div>
    """, unsafe_allow_html=True)

with k4:
    st.markdown(f"""
    <div class="kpi-card">
        <div class="kpi-label">累计记录</div>
        <div class="kpi-value"> {total_records}</div>
    </div>
    """, unsafe_allow_html=True)

# -------------------------
# 主区域
# -------------------------
col_v, col_a = st.columns([1.6, 1])

#  视频流（优化版）
with col_v:
    st.markdown("###  实时边缘视频流")
    try:
        # 添加视频流状态指示
        video_status = " 连接正常"
        st.image(VIDEO_URL, use_container_width=True, caption=f"边缘摄像头 - {video_status}")
    except Exception as e:
        st.error(f" 视频流连接失败: {str(e)}")
        st.info(" 请检查摄像头服务是否正常运行")
        # 显示占位图
        st.image("https://via.placeholder.com/640x360/1e2130/00d4ff?text=视频流连接中...", 
                use_container_width=True)

#  AI 决策（优化版）
with col_a:
    st.markdown("###  AI 决策分析")

    if not df.empty:
        decision = df.iloc[-1].get("ai_decision", "分析中...")
        
        # 根据决策内容动态显示
        if "预警" in decision or "异常" in decision:
            st.error(f" **决策建议：**\n\n{decision}")
        elif "正常" in decision or "良好" in decision:
            st.success(f" **决策建议：**\n\n{decision}")
        else:
            st.info(f"ℹ **决策建议：**\n\n{decision}")
        
        # 添加决策时间戳
        if "timestamp" in df.columns:
            decision_time = df.iloc[-1].get("timestamp", "未知")
            st.caption(f"决策时间: {decision_time}")
    else:
        st.warning(" 等待数据中...")
        st.info(" 系统正在初始化，请稍候")

    #  饼图
    if not df.empty and "object" in df.columns:
        st.markdown("### 目标分布")
        fig = px.pie(
            df,
            names="object",
            hole=0.4
        )
        fig.update_layout(
            paper_bgcolor='rgba(0,0,0,0)',
            font_color="white",
            height=300
        )
        st.plotly_chart(fig, use_container_width=True)

# -------------------------
# 日志表
# -------------------------
st.markdown("###实时检测日志")

if not df.empty:
    st.dataframe(df.iloc[::-1], use_container_width=True, height=300)
else:
    st.warning("暂无数据，请检查 FastAPI 服务")

# -------------------------
# 自动刷新机制（关键）
# -------------------------
if auto_refresh or manual_refresh:
    time.sleep(REFRESH_INTERVAL)
    st.rerun()


    # 运行 streamlit run dashboard.py --server.port 8501