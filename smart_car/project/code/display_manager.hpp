/*********************************************************************************************************************
* LS2K0300 Opensourec Library 即（LS2K0300 开源库）是一个基于官方 SDK 接口的第三方开源库
* Copyright (c) 2022 SEEKFREE 逐飞科技
*
* 文件名称          display_manager
* 修改记录
* 日期              作者           备注
* 2026-05-09        助手           first version
********************************************************************************************************************/

#ifndef __DISPLAY_MANAGER_HPP__
#define __DISPLAY_MANAGER_HPP__

#include "zf_device_imu.hpp"
#include "zf_device_dl1x.hpp"
#include "zf_device_ips200_fb.hpp"
#include "zf_common_typedef.hpp"
#include <thread>
#include <atomic>

class DisplayManager
{
public:
    struct Config
    {
        bool auto_init_imu;
        bool auto_init_dl1x;
        bool auto_init_ips;
        int  update_interval_ms;

        Config()
            : auto_init_imu(true)
            , auto_init_dl1x(true)
            , auto_init_ips(true)
            , update_interval_ms(100)
        {}
    };

    DisplayManager();
    ~DisplayManager();

    int init(const Config &cfg = Config());
    void start_display_thread();
    void stop_display_thread();

    zf_device_imu& imu() { return imu_; }
    zf_device_dl1x& dl1x() { return dl1x_; }
    zf_device_ips200& ips() { return ips_; }

    DisplayManager(const DisplayManager&) = delete;
    DisplayManager& operator=(const DisplayManager&) = delete;

private:
    void draw_static_background();
    void display_update_loop();

    void update_int_field(int y, int x, int erase_width, int char_h, int value, int &last_value);

    Config cfg_;
    zf_device_imu imu_;
    zf_device_dl1x dl1x_;
    zf_device_ips200 ips_;
    bool inited_;

    std::thread display_thread_;
    std::atomic<bool> thread_running_;

    int last_acc_x_;
    int last_acc_y_;
    int last_acc_z_;
    int last_gyro_x_;
    int last_gyro_y_;
    int last_gyro_z_;
    int last_mag_x_;
    int last_mag_y_;
    int last_mag_z_;
    int last_distance_;
};

#endif
