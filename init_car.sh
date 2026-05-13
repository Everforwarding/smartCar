#!/bin/sh

# 逐个初始化 PWM 0 到 3
for i in 0 1 2 3
do
    if [ -d "/sys/class/pwm/pwmchip$i" ]; then
        if [ ! -d "/sys/class/pwm/pwmchip$i/pwm0" ]; then
            echo 0 > /sys/class/pwm/pwmchip$i/export 2>/dev/null
            echo "Successfully exported PWM $i"
        else
            echo "PWM $i already exported"
        fi
    else
        echo "Skip: pwmchip$i does not exist in hardware"
    fi
done

# 初始化 GPIO (如果需要)
for pin in 20 21
do
    if [ -d "/sys/class/gpio" ]; then
        if [ ! -d "/sys/class/gpio/gpio$pin" ]; then
            echo $pin > /sys/class/gpio/export 2>/dev/null
            echo "Exported GPIO $pin"
        fi
    fi
done

chmod -R 777 /sys/class/pwm/ 2>/dev/null
chmod -R 777 /sys/class/gpio/ 2>/dev/null
echo "--- All systems ready ---"
