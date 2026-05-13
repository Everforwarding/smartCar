// #include "iostream"
// #include "opencv2/opencv.hpp"


// using namespace std;
// using namespace cv;

// int main(){
//     // 打开摄像头（0 表示默认摄像头）
//     VideoCapture cap(0);
    
//     // 检查摄像头是否成功打开
//     if(!cap.isOpened()){
//         cout <<"无法打开摄像头"<<endl;
//         return -1;
//     }
    
//     cout <<"摄像头打开成功！"<<endl;
    
//     // 获取摄像头参数
//     double fps = cap.get(CAP_PROP_FPS);
//     int width = cap.get(CAP_PROP_FRAME_WIDTH);
//     int height = cap.get(CAP_PROP_FRAME_HEIGHT);
//     int count = 0;
    
//     cout <<"摄像头参数："<<endl;
//     cout <<"FPS: "<< fps << endl;
//     cout <<"宽度: "<< width << endl;
//     cout <<"高度: "<< height << endl;
    
//         // 捕获一帧图像
//     for(int i=0;i<100;i++){
//         Mat frame;
//             cap.read(frame);
        
//         // 检查帧是否成功捕获
//         if(frame.empty()){
//             cout <<"无法捕获帧"<<endl;
//             return -1;
//         }
        
//         cout <<"成功捕获帧！"<<endl;
//         cout <<"帧宽度: "<< frame.cols << endl;
//         cout <<"帧高度: "<< frame.rows << endl;
//         cout <<"帧通道数: "<< frame.channels() << endl;
        
//         // 保存捕获的帧
//         imwrite("/root/capture.jpg", frame);
//         count+=1;
//         cout <<"帧已保存到 /root/capture.jpg"<<endl;

    
//         if(count>=100){
//             break;
//         }
//     }
      
    
  
//     // 释放摄像头
//     cap.release();
    
//     return 0;
// }

#include <iostream>
#include <opencv2/opencv.hpp>
#include <string>

using namespace std;
using namespace cv;

int main() {
    // 1. 打开摄像头
    VideoCapture cap(0);
    
    if (!cap.isOpened()) {
        cerr << "错误：无法打开摄像头" << endl;
        return -1;
    }
    
    cout << "摄像头打开成功！" << endl;
    
    // 获取参数
    int width = (int)cap.get(CAP_PROP_FRAME_WIDTH);
    int height = (int)cap.get(CAP_PROP_FRAME_HEIGHT);
    cout << "分辨率: " << width << " x " << height << endl;

    Mat frame;
    int maxFrames = 100;

    for (int i = 0; i < maxFrames; i++) {
        cap >> frame;

        if (frame.empty()) {
            cerr << "错误：无法捕获第 " << i << " 帧" << endl;
            break;
        }

        // 动态生成文件名
        string filename = "/root/photo/capture_" + to_string(i) + ".jpg";
        
        // 保存图像
        bool isSaved = imwrite(filename, frame);
        
        if (isSaved) {
            cout << "成功保存第 " << i << " 帧到: " << filename << endl;
        }

    }

    cap.release();
    cout << "over!" << endl;
    
    return 0;
}