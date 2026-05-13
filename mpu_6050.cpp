#include "iostream"
#include "fcntl.h"
#include "unistd.h"
#include "sys/ioctl.h"
#include "linux/i2c-dev.h"
#include "linux/i2c.h"
#include "cstring"
#include "cstdint"
#include "iomanip"

using namespace std;

class MPU6050{
    private:

    int fd; //成员变量，用于存储文件描述符，用于与i2c设备进行通信   
    const char* device; //成员变量，用于存储i2c设备路径 
    uint8_t address; //成员变量，用于存储i2c设备地址 

    static constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;//AD0接地
    static constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;//加速度计 X 轴高字节的寄存器地址

    public:
    MPU6050(const char* dev,uint8_t addr):device(dev),address(addr),fd(-1){} //构造函数，用于初始化设备路径和地址
    ~MPU6050(){   //析构函数，用于关闭文件描述符
        if(fd>=0){
            close(fd);
        }
    }
    bool begin(){  //初始化函数，用于打开文件描述符并唤醒Mpu6050
        fd = open(device,O_RDWR);
        if(fd<0){
            return false;
        }
        return writeRegister(REG_PWR_MGMT_1,0x00);

        
    }

    bool writeRegister(uint8_t reg,uint8_t val){   //写入寄存器函数，用于写入寄存器地址和值
        uint8_t buf[2]={reg,val};  //发送寄存器地址和值
        struct i2c_msg msg = {  //单个信息传输单元
            .addr = address,
            .flags = 0,
            .len = 2,//写入2字节
            .buf = buf
        };
        struct i2c_rdwr_ioctl_data packets = { //信息传输单元数组
            .msgs = &msg,
            .nmsgs = 1
        };
        return ioctl(fd,I2C_RDWR,&packets)>=0; 
    }

    //使用i2c_rdwr 一次性读取 14字节(Accel +Temp +Gyro)
    bool readSensorData(){
        uint8_t reg = REG_ACCEL_XOUT_H; 
        uint8_t data[14];
        struct i2c_msg msgs[2];
        //发送寄存器起始地址
        msgs[0].addr = address;
        msgs[0].flags = 0;
        msgs[0].len = 1;
        msgs[0].buf = &reg;

        //读取14字节数据
        msgs[1].addr = address;
        msgs[1].flags = I2C_M_RD;
        msgs[1].len = 14;
        msgs[1].buf = data;

        struct i2c_rdwr_ioctl_data packets = {
            .msgs = msgs,
            .nmsgs = 2
        };

        if(ioctl(fd,I2C_RDWR,&packets)<0){
            return false;
        }

        //解析数据
        //加速度计数据
        int16_t ax = (data[0]<<8) | data[1]; //与低 8 位进行按位或操作，组合成完整的 16 位有符号整数
        int16_t ay = (data[2]<<8) | data[3];
        int16_t az = (data[4]<<8) | data[5];
        //陀螺仪数据
        int16_t gx = (data[8]<<8) | data[9];
        int16_t gy = (data[10]<<8) | data[11];
        int16_t gz = (data[12]<<8) | data[13];

        cout <<"\r"<<fixed<<setprecision(2) //流操作符，用于格式化输出，保留2位小数
        <<"ACC:["<<ax<<","<<ay<<","<<az<<"]"
        <<"GYRO:["<<gx<<","<<gy<<","<<gz<<"]"<<flush;//保证数据实时性

        return true;
  
    }
};

int main(){
    //loognson /dev/i2c-0 地址为0x68
    MPU6050 mpu("/dev/i2c-0",0x68);
    if(!mpu.begin()){
        cout << "start failed" << endl;
        return 1;
    }

    cout << "start" << endl;

    while(true){
        if(!mpu.readSensorData()){
            cout << "read failed" << endl;
            break;
        }
        usleep(10000);//100Hz
    }

    return 0;
}
