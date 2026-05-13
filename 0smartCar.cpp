#include <opencv2/opencv.hpp>
#include <iostream>
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <vector>
#include <unistd.h>
#include <signal.h>
#include <errno.h>

// 网络
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>

// 逐飞驱动
#include "zf_common_typedef.hpp"
#include "zf_common_function.hpp"
#include "zf_driver_pwm.hpp"
#include "zf_driver_gpio.hpp"
#include "zf_driver_encoder.hpp"
#include "zf_driver_tcp_client.hpp"

using namespace std;
using namespace cv;

// ================== 电机方向（如果反了改这里） ==================
#define MOTOR_L_DIR_FORWARD 0
#define MOTOR_R_DIR_FORWARD 0

// ================== 硬件 ==================
#define PWM_1_PATH    ZF_PWM_MOTOR_1
#define DIR_1_PATH    ZF_GPIO_MOTOR_1
#define PWM_2_PATH    ZF_PWM_MOTOR_2
#define DIR_2_PATH    ZF_GPIO_MOTOR_2
#define ENC_1_PATH    ZF_ENCODER_QUAD_1
#define ENC_2_PATH    ZF_ENCODER_QUAD_2

zf_driver_gpio motor1_dir(DIR_1_PATH, O_RDWR);
zf_driver_gpio motor2_dir(DIR_2_PATH, O_RDWR);
zf_driver_pwm  motor1_pwm(PWM_1_PATH);
zf_driver_pwm  motor2_pwm(PWM_2_PATH);
zf_driver_encoder encoder1(ENC_1_PATH);
zf_driver_encoder encoder2(ENC_2_PATH);

struct pwm_info motor1_info;
struct pwm_info motor2_info;

// ================== 参数 ==================
struct Config {
    int cam_width = 160;
    int cam_height = 120;

    float Kp_dir = 0.7f;
    float Kd_dir = 0.2f;

    int base_speed = 1000;
    int max_power = 2500;
} cfg;

// ================== 全局 ==================
atomic<bool> keep_running(true);
atomic<int>  shared_error(0);
atomic<bool> shared_lost(true);

mutex frame_mutex;
Mat shared_frame;

// ================== PID ==================
struct PID {
    float kp=0, ki=0, kd=0;
    float last_error=0;

    float update(float error) {
        float derivative = error - last_error;
        last_error = error;
        return kp*error + kd*derivative;
    }
};

PID pid_dir;

// ================== 电机控制 ==================
void set_car_speed(int l, int r) {
    l = max(-cfg.max_power, min(cfg.max_power, l));
    r = max(-cfg.max_power, min(cfg.max_power, r));

    if(l >= 0){
        motor1_dir.set_level(MOTOR_L_DIR_FORWARD);
        motor1_pwm.set_duty(l);
    }else{
        motor1_dir.set_level(!MOTOR_L_DIR_FORWARD);
        motor1_pwm.set_duty(-l);
    }

    if(r >= 0){
        motor2_dir.set_level(MOTOR_R_DIR_FORWARD);
        motor2_pwm.set_duty(r);
    }else{
        motor2_dir.set_level(!MOTOR_R_DIR_FORWARD);
        motor2_pwm.set_duty(-r);
    }
}

// ================== 视觉线程 ==================
void visionThread() {
    VideoCapture cap(0);
    cap.set(CAP_PROP_FRAME_WIDTH, cfg.cam_width);
    cap.set(CAP_PROP_FRAME_HEIGHT, cfg.cam_height);
    cap.set(CAP_PROP_BUFFERSIZE, 1);

    Mat frame, gray, bin;
    int last_error = 0;

    while (keep_running) {
        cap >> frame;
        if(frame.empty()) continue;

        cvtColor(frame, gray, COLOR_BGR2GRAY);

        GaussianBlur(gray, gray, Size(3,3), 0);

        threshold(gray, bin, 0, 255, THRESH_BINARY_INV | THRESH_OTSU);

        int roi_top = frame.rows * 0.7;
        Mat roi = bin(Rect(0, roi_top, frame.cols, frame.rows - roi_top));

        int center_x = frame.cols / 2;

        int sum_x = 0, count = 0;
        int y = roi.rows / 2;

        for(int x = 0; x < roi.cols; x++){
            if(roi.at<uchar>(y, x) == 255){
                sum_x += x;
                count++;
            }
        }

        if(count > 3){
            int cx = sum_x / count;
            int error = cx - center_x;

            error = 0.6 * error + 0.4 * last_error;
            last_error = error;

            shared_error.store(error);
            shared_lost.store(false);

            circle(frame, Point(cx, roi_top + y), 4, Scalar(0,0,255), -1);
        } else {
            shared_lost.store(true);
        }

        {
            lock_guard<mutex> lock(frame_mutex);
            shared_frame = frame.clone();
        }

        this_thread::sleep_for(chrono::milliseconds(20));
    }
}

// ================== 控制线程 ==================
void controlThread() {
    while (keep_running) {
        auto start = chrono::steady_clock::now();

        int error = shared_error.load();
        bool lost = shared_lost.load();

        float steer = pid_dir.update(error);
        steer = max(-120.0f, min(120.0f, steer));

        int left_pwm, right_pwm;

        if (lost) {
            left_pwm  = 700;
            right_pwm = 700;
            cout << "[LOST]" << endl;
        } else {
            left_pwm  = cfg.base_speed - (int)steer;
            right_pwm = cfg.base_speed + (int)steer;

            cout << "Err:" << error 
                 << " L:" << left_pwm 
                 << " R:" << right_pwm << endl;
        }

        set_car_speed(left_pwm, right_pwm);

        this_thread::sleep_until(start + chrono::milliseconds(20));
    }
}

// ================== 图传 ==================
void streamThread() {
    const char *tcp_host = "192.168.16.160";
    const uint32_t tcp_port = 8086;

    while (keep_running) {
        zf_driver_tcp_client tcp;
        tcp.set_retry_param(20, 10);

        if (tcp.init(tcp_host, tcp_port) != 0) {
            this_thread::sleep_for(chrono::milliseconds(500));
            continue;
        }

        while (keep_running) {
            Mat img;
            {
                lock_guard<mutex> lock(frame_mutex);
                if (shared_frame.empty()) continue;
                img = shared_frame.clone();
            }

            vector<uchar> buf;
            imencode(".jpg", img, buf, {IMWRITE_JPEG_QUALITY, 30});

            string header = "image:0," + to_string(buf.size()) + ",-1,-1,27\n";

            if (tcp.send_data((const uint8*)header.data(), header.size()) <= 0) break;
            if (tcp.send_data(buf.data(), buf.size()) <= 0) break;

            this_thread::sleep_for(chrono::milliseconds(60));
        }
    }
}

// ================== 信号 ==================
void signalHandler(int) {
    keep_running = false;
    set_car_speed(0,0);
    exit(0);
}

// ================== 主函数 ==================
int main() {
    signal(SIGINT, signalHandler);

    motor1_pwm.get_dev_info(&motor1_info);
    motor2_pwm.get_dev_info(&motor2_info);

    pid_dir.kp = cfg.Kp_dir;
    pid_dir.kd = cfg.Kd_dir;

    // 启动前测试（确保电机能动）
    cout << "Motor test..." << endl;
    set_car_speed(800, 800);
    sleep(1);
    set_car_speed(0, 0);

    thread t1(visionThread);
    thread t2(controlThread);
    thread t3(streamThread);

    t1.join();
    t2.join();
    t3.join();

    return 0;
}