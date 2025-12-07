#pragma once
#include "esp_err.h" //使用简单的#pragma once防止头文件重复包含

#define LED_PIN GPIO_NUM_4           //驱动函数要求输入蚕食是一个枚举类型的变量，不能直接写成4
#define GPIO_OUTPUT_PIN_SEL  (1<<LED_PIN)

class LED{
private:
    bool isOn;
public:
    //构造函数
    LED();
    //析构函数
    ~LED();
    //闪烁LED
    void led_blinking();
};