#include "stm32f4xx_hal.h"

/* --- 宏定义 --- */
#define MOTOR_MAX_PWM 999  // 最大速度值（根据定时器Period设定）

// 引脚定义：PWM (PA0, PA1) - 关联 TIM2 CH1/CH2
#define LEFT_PWM_PIN   GPIO_PIN_0
#define RIGHT_PWM_PIN  GPIO_PIN_1
#define PWM_PORT       GPIOA

// 引脚定义：方向控制 (PB0, PB1)
#define LEFT_DIR_PIN   GPIO_PIN_0
#define RIGHT_DIR_PIN  GPIO_PIN_1
#define DIR_PORT       GPIOB

/* --- 全局变量 --- */
TIM_HandleTypeDef htim2;

/* --- 函数声明 --- */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
void Motor_Set_Speed(int16_t left_speed, int16_t right_speed);
void Motor_Stop(void);

/* --- 电机底层驱动逻辑 --- */

/**
 * 设置电机速度和方向
 * speed: -999 到 999 (正数前进，负数后退)
 */
void Motor_Set_Speed(int16_t left_speed, int16_t right_speed) {
    // 1. 处理左电机方向
    if (left_speed >= 0) {
        HAL_GPIO_WritePin(DIR_PORT, LEFT_DIR_PIN, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(DIR_PORT, LEFT_DIR_PIN, GPIO_PIN_RESET);
        left_speed = -left_speed; // 取绝对值
    }

    // 2. 处理右电机方向
    if (right_speed >= 0) {
        HAL_GPIO_WritePin(DIR_PORT, RIGHT_DIR_PIN, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(DIR_PORT, RIGHT_DIR_PIN, GPIO_PIN_RESET);
        right_speed = -right_speed;
    }

    // 3. 限幅保护
    if (left_speed > MOTOR_MAX_PWM)  left_speed = MOTOR_MAX_PWM;
    if (right_speed > MOTOR_MAX_PWM) right_speed = MOTOR_MAX_PWM;

    // 4. 更新占空比
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, (uint16_t)left_speed);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, (uint16_t)right_speed);
}

void Motor_Stop(void) {
    Motor_Set_Speed(0, 0);
}

/* --- 初始化函数 --- */

static void MX_TIM2_Init(void) {
    TIM_OC_InitTypeDef sConfigOC = {0};

    __HAL_RCC_TIM2_CLK_ENABLE(); // 必须先开启时钟

    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 83;      // 84MHz/(83+1)=1MHz
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = MOTOR_MAX_PWM; // PWM频率=1kHz
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    HAL_TIM_PWM_Init(&htim2);

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

    HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1);
    HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_2);

    // 启动PWM输出
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
}

static void MX_GPIO_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    // 1. 配置 PWM 引脚为 复用模式 (AF)
    GPIO_InitStruct.Pin = LEFT_PWM_PIN | RIGHT_PWM_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF1_TIM2; // 关键：关联到TIM2
    HAL_GPIO_Init(PWM_PORT, &GPIO_InitStruct);

    // 2. 配置 方向控制引脚 为 普通输出模式
    GPIO_InitStruct.Pin = LEFT_DIR_PIN | RIGHT_DIR_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DIR_PORT, &GPIO_InitStruct);
}

/* --- 主程序 --- */

int main(void) {
    HAL_Init();
    // 注意：SystemClock_Config 必须根据你的硬件晶振（如8MHz或25MHz）在其他地方定义好
    // SystemClock_Config(); 

    MX_GPIO_Init();
    MX_TIM2_Init();

    while (1) {
        // 低速前进 2秒
        Motor_Set_Speed(400, 400); 
        HAL_Delay(2000);

        // 停止 1秒
        Motor_Stop();
        HAL_Delay(1000);

        // 低速后退 2秒
        Motor_Set_Speed(-400, -400); 
        HAL_Delay(2000);

        // 停止 1秒
        Motor_Stop();
        HAL_Delay(1000);
    }
}