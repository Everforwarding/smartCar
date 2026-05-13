#ifndef VOFA_CAMERA_STREAM_HPP_
#define VOFA_CAMERA_STREAM_HPP_

#include "zf_driver_tcp_client.hpp"
#include "v4l2_camera.h"
#include <stdint.h>

/**
 * V4L2 采集 + VOFA+ FireWater 图像前导帧 + TCP 客户端发送。
 * 子类可重写 on_frame_sent() 做遥测、日志等扩展。
 */
class VofaCameraStream {
public:
    struct Config {
        const char *tcp_host;
        uint32_t tcp_port;
        const char *video_dev;
        int width;
        int height;
        /** VOFA 图像通道 IMG_ID */
        int image_ch;
        /** 是否每秒打印 [fps] */
        bool print_fps;

        Config()
            : tcp_host("192.168.16.129")
            , tcp_port(8086)
            , video_dev("/dev/video0")
            , width(320)
            , height(240)
            , image_ch(0)
            , print_fps(true)
        {}
    };

    VofaCameraStream();

    void set_config(const Config &cfg) { cfg_ = cfg; }
    const Config &config() const { return cfg_; }

    /** 连接 TCP + 打开相机。返回 0 成功 */
    int init();
    int init(const Config &cfg);

    /** 阻塞循环：取帧并推送至 VOFA+ */
    void run_forever();

protected:
    /** 每帧头+负载均发送成功后调用（同一线程） */
    virtual void on_frame_sent();

    V4L2Camera &camera() { return cam_; }
    const V4L2Camera &camera() const { return cam_; }
    zf_driver_tcp_client &tcp_client() { return tcp_; }

private:
    Config cfg_;
    zf_driver_tcp_client tcp_;
    V4L2Camera cam_;
    bool inited_;

    VofaCameraStream(const VofaCameraStream &) = delete;
    VofaCameraStream &operator=(const VofaCameraStream &) = delete;
};

#endif
