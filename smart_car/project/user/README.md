# project（用户工程说明）

**版本：** 1.0.5  
**作者：** LS

## 第一版实现的功能

本工程在嵌入式侧完成 **摄像头采集 → VOFA+ 上位机图传** 的闭环，主要包含：

1. **V4L2 采集（mmap）**  
   - 使用内存映射缓冲区取流，减少拷贝。  
   - 格式优先级：**GREY（真灰度）→ YUYV（抽 Y 得灰度）→ MJPEG（压缩 JPEG）**。  
   - 对异常驱动做兼容：`bytesperline` 校验、名义灰度/YUYV 实为 JPEG 时自动改协商 **MJPEG**。

2. **VOFA+ FireWater 图像协议**  
   - TCP 客户端连接 PC 端 VOFA+ 监听端口。  
   - 按官方约定发送图像前导帧（含 `IMG_ID`、尺寸、格式枚举：**Grayscale8=24**、**JPG=27**），再发送对应裸数据或 JPEG 负载。  
   - 非阻塞发送带重试，降低短时拥塞丢包。

3. **`VofaCameraStream` 封装（`../code/vofa_camera_stream.*`）**  
   - 集中管理 TCP、相机与发送循环，便于改 IP/端口/分辨率/VOFA 通道等配置。  
   - 提供 `on_frame_sent()` 虚函数，便于后续叠加遥测、日志或其它业务。

4. **入口 `main.cpp`**  
   - 仅负责构造配置、`init()`、`run_forever()`，方便在 `main` 中扩展其它初始化或任务。

## Version 1.0.5 新增功能

新增 **IMU + DL1X 传感器数据 IPS 屏实时显示** 功能，采用独立线程架构，不影响相机帧率：

1. **`DisplayManager` 封装（`../code/display_manager.*`）**  
   - 统一管理 IMU（加速度/角速度/磁力计）、DL1X（距离）传感器数据采集与 IPS200 屏幕显示
   - 通过 `Config` 配置结构体灵活控制各设备初始化开关和刷新间隔
   - 提供 `imu()`、`dl1x()`、`ips()` 访问器，方便后续扩展直接访问底层设备

2. **独立显示线程 - 不影响相机帧率**  
   - `start_display_thread()` 启动后台刷新线程，与相机 `run_forever()` 主循环并行运行
   - 线程安全启停控制（`std::atomic<bool>` + `std::thread`）
   - 默认刷新间隔 100ms，可在 `Config::update_interval_ms` 中修改

3. **局部刷新机制 - 只有数字在动**  
   - 初始化时一次性绘制所有静态标签（"ACC X: "、"GYRO Y: " 等设备类型信息）
   - 后台循环中仅当数值变化时才刷新数字区域，数值不变时零刷新开销
   - 通过记录上一次值（`last_acc_x_`、`last_distance_` 等）实现增量更新

4. **屏幕布局（240×320 IPS200）**  

   | Y坐标 | 内容 |
   |-------|------|
   | 10 | IMU Type |
   | 30 | DL1X Type |
   | 50 / 70 / 90 | ACC X / Y / Z |
   | 120 / 140 / 160 | GYRO X / Y / Z |
   | 190 / 210 / 230 | MAG X / Y / Z（仅 IMU963RA） |
   | 250 | Distance |

5. **入口 `main.cpp` 更新**  
   - 调用 `display_mgr.init()` 初始化设备并绘制静态背景
   - 调用 `display_mgr.start_display_thread()` 启动后台显示线程
   - 相机主循环 `app.run_forever()` 不受影响

## 运行与配置要点

- 默认 VOFA+ 使用 **FireWater** 引擎，本机作 **TCP 服务端** 时，板子连接其 IP 与端口（与 `Config` 中一致）。  
- 相机设备节点、分辨率在 `VofaCameraStream::Config` 中修改。  
- 串口可观察 `[fps]` 与 `V4L2:` 协商日志，用于确认当前为 MJPEG 或灰度路径。
- IPS 屏幕自动初始化并显示传感器数据，可通过 `DisplayManager::Config` 配置刷新频率。

## 相关源码路径

| 模块 | 路径 |
|------|------|
| 入口 | `user/main.cpp` |
| VOFA 图传封装 | `code/vofa_camera_stream.hpp` / `.cpp` |
| V4L2 相机 | `code/v4l2_camera.h` / `.cpp` |
| 传感器显示管理 | `code/display_manager.hpp` / `.cpp` |
| TCP 客户端 | `libraries/zf_driver/zf_driver_tcp_client.*` |
| IMU 驱动 | `libraries/zf_device/zf_device_imu.*` |
| DL1X 驱动 | `libraries/zf_device/zf_device_dl1x.*` |
| IPS200 驱动 | `libraries/zf_device/zf_device_ips200_fb.*` |
