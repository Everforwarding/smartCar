/*********************************************************************************************************************
* LS2K0300 Opensourec Library 即（LS2K0300 开源库）是一个基于官方 SDK 接口的第三方开源库
* Copyright (c) 2022 SEEKFREE 逐飞科技
*
* 文件名称          display_manager
* 修改记录
* 日期              作者           备注
* 2026-05-09        助手           first version
********************************************************************************************************************/

#include "display_manager.hpp"
#include "zf_common_font.hpp"
#include <stdio.h>

DisplayManager::DisplayManager()
    : inited_(false),
      thread_running_(false),
      last_acc_x_(0),
      last_acc_y_(0),
      last_acc_z_(0),
      last_gyro_x_(0),
      last_gyro_y_(0),
      last_gyro_z_(0),
      last_mag_x_(0),
      last_mag_y_(0),
      last_mag_z_(0),
      last_distance_(0)
{
}

DisplayManager::~DisplayManager()
{
    stop_display_thread();
}

int DisplayManager::init(const Config &cfg)
{
    cfg_ = cfg;

    if (cfg_.auto_init_ips)
    {
        ips_.init();
        ips_.clear();
    }

    if (cfg_.auto_init_imu)
    {
        imu_.init();
    }

    if (cfg_.auto_init_dl1x)
    {
        dl1x_.init();
    }

    draw_static_background();

    inited_ = true;
    printf("DisplayManager init done\n");
    return 0;
}

void DisplayManager::start_display_thread()
{
    if (thread_running_.load())
    {
        return;
    }

    thread_running_.store(true);
    display_thread_ = std::thread(&DisplayManager::display_update_loop, this);
    printf("Display thread started\n");
}

void DisplayManager::stop_display_thread()
{
    if (!thread_running_.load())
    {
        return;
    }

    thread_running_.store(false);
    if (display_thread_.joinable())
    {
        display_thread_.join();
    }
    printf("Display thread stopped\n");
}

#define FIELD_Y_START 50
#define FIELD_LINE_GAP 20
#define FIELD_GAP 30

#define Y_IMU_TYPE  10
#define Y_DL1X_TYPE 30
#define Y_ACC_X     50
#define Y_ACC_Y     70
#define Y_ACC_Z     90
#define Y_GYRO_X    120
#define Y_GYRO_Y    140
#define Y_GYRO_Z    160
#define Y_MAG_X     190
#define Y_MAG_Y     210
#define Y_MAG_Z     230
#define Y_DISTANCE  250

#define VALUE_X 100

void DisplayManager::draw_static_background()
{
    ips_.full(RGB565_BLACK);

    static char buf[64];
    int y = Y_IMU_TYPE;

    if (imu_.imu_type != DEV_NO_FIND)
    {
        snprintf(buf, sizeof(buf), "IMU Type: %d", imu_.imu_type);
    }
    else
    {
        snprintf(buf, sizeof(buf), "IMU: Not Found");
    }
    ips_.show_string(10, y, buf);
    y += 20;

    if (dl1x_.get_dev_type() != NO_FIND_DEVICE)
    {
        snprintf(buf, sizeof(buf), "DL1X Type: %d", dl1x_.get_dev_type());
    }
    else
    {
        snprintf(buf, sizeof(buf), "DL1X: Not Found");
    }
    ips_.show_string(10, y, buf);
    y = Y_ACC_X;

    ips_.show_string(10, y, "ACC X: ");
    y += FIELD_LINE_GAP;
    ips_.show_string(10, y, "ACC Y: ");
    y += FIELD_LINE_GAP;
    ips_.show_string(10, y, "ACC Z: ");
    y += FIELD_GAP;

    ips_.show_string(10, y, "GYRO X: ");
    y += FIELD_LINE_GAP;
    ips_.show_string(10, y, "GYRO Y: ");
    y += FIELD_LINE_GAP;
    ips_.show_string(10, y, "GYRO Z: ");

    if (imu_.imu_type == DEV_IMU963RA)
    {
        y += FIELD_GAP;
        ips_.show_string(10, y, "MAG X: ");
        y += FIELD_LINE_GAP;
        ips_.show_string(10, y, "MAG Y: ");
        y += FIELD_LINE_GAP;
        ips_.show_string(10, y, "MAG Z: ");
    }

    ips_.show_string(10, Y_DISTANCE, "Distance: ");
}

void DisplayManager::display_update_loop()
{
    const int erase_width = 8 * 12;
    const int char_h = 16;

    while (thread_running_.load())
    {
        update_int_field(Y_ACC_X, VALUE_X, erase_width, char_h, imu_.get_acc_x(), last_acc_x_);
        update_int_field(Y_ACC_Y, VALUE_X, erase_width, char_h, imu_.get_acc_y(), last_acc_y_);
        update_int_field(Y_ACC_Z, VALUE_X, erase_width, char_h, imu_.get_acc_z(), last_acc_z_);

        update_int_field(Y_GYRO_X, VALUE_X, erase_width, char_h, imu_.get_gyro_x(), last_gyro_x_);
        update_int_field(Y_GYRO_Y, VALUE_X, erase_width, char_h, imu_.get_gyro_y(), last_gyro_y_);
        update_int_field(Y_GYRO_Z, VALUE_X, erase_width, char_h, imu_.get_gyro_z(), last_gyro_z_);

        if (imu_.imu_type == DEV_IMU963RA)
        {
            update_int_field(Y_MAG_X, VALUE_X, erase_width, char_h, imu_.get_mag_x(), last_mag_x_);
            update_int_field(Y_MAG_Y, VALUE_X, erase_width, char_h, imu_.get_mag_y(), last_mag_y_);
            update_int_field(Y_MAG_Z, VALUE_X, erase_width, char_h, imu_.get_mag_z(), last_mag_z_);
        }

        update_int_field(Y_DISTANCE, VALUE_X, erase_width, char_h, dl1x_.get_distance(), last_distance_);

        usleep(cfg_.update_interval_ms * 1000);
    }
}

void DisplayManager::update_int_field(int y, int x, int erase_width, int char_h, int value, int &last_value)
{
    if (value == last_value)
    {
        return;
    }

    static char buf[32];
    snprintf(buf, sizeof(buf), "%d      ", value);

    for (int row = 0; row < char_h; ++row)
    {
        ips_.draw_line(x, y + row, x + erase_width, y + row, RGB565_BLACK);
    }

    ips_.show_string(x, y, buf);

    last_value = value;
}
