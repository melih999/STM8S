#include "stm8s.h"

#define ADC1_EXTTRIG_DISABLE  ((uint8_t)0x00)
#define ADC1_EXTTRIG_ENABLE   ((uint8_t)0x10)

#define NUM_DIGITS 4

#define MAX31855_CS_PORT   GPIOC
#define MAX31855_CS_PIN    GPIO_PIN_6
#define MAX31855_SCK_PORT  GPIOC
#define MAX31855_SCK_PIN   GPIO_PIN_5
#define MAX31855_SO_PORT   GPIOC
#define MAX31855_SO_PIN    GPIO_PIN_7

#define RELAY1_PORT   GPIOA
#define RELAY1_PIN    GPIO_PIN_2

#define max_temp adj_temp+32
#define min_temp adj_temp+28

void GPIO_Config(void);
void updateDisplay(void);
void setDigit(uint8_t digit, uint8_t position);
void displayNumber(uint16_t number);
void SPI_Config(void);
void Relay_On(void);
void Relay_Off(void);
void ADC_Config(void);
void pot_temp(void);
void last_value_temp(void);
void genel_timer(void);
uint16_t Read_ADC_Channel(uint8_t channel);
uint32_t MAX31855_ReadRaw(void);
float MAX31855_ReadTemp(void);

volatile uint16_t displayValue = 0;
volatile uint8_t currentDigit = 0;
volatile uint16_t msCounter = 0;
volatile uint16_t second_1 = 0;
volatile uint16_t second_2 = 0;
volatile uint16_t close_time = 0;
volatile uint16_t open_time = 0;
volatile uint32_t value = 0;
volatile uint32_t raw;
volatile int16_t tempData;
volatile uint16_t adj_temp = 0;
volatile uint16_t rly_state = 0;
volatile uint16_t pot_state = 0;
volatile uint16_t pot_sayac = 0;

volatile uint16_t close_time_istenilen = 5;
volatile uint16_t open_time_istenilen = 5;

uint8_t byte;
float temp;
uint16_t pot_value = 0;
uint16_t adc_value;
uint16_t last_pot_value = 0;

// --- Segment Kodlarý (0-9) ---
const uint8_t segmentMap[10] = {
    0x3F, // 0
    0x06, // 1
    0x5B, // 2
    0x4F, // 3
    0x66, // 4
    0x6D, // 5
    0x7D, // 6
    0x07, // 7
    0x7F, // 8
    0x6F  // 9
};

void main(void)
{
    CLK_DeInit();
    CLK_HSIPrescalerConfig(CLK_PRESCALER_HSIDIV1);
    CLK_PeripheralClockConfig(CLK_PERIPHERAL_TIMER1, ENABLE);
    CLK_PeripheralClockConfig(CLK_PERIPHERAL_SPI, ENABLE);
    GPIO_Config();
    SPI_Config();
    ADC_Config();
    GPIO_WriteHigh(MAX31855_CS_PORT, MAX31855_CS_PIN);

    TIM1_DeInit();
    TIM1_TimeBaseInit(15, TIM1_COUNTERMODE_UP, 999, 0); // 16MHz / (15+1)/1000 ~1ms
    TIM1_ITConfig(TIM1_IT_UPDATE, ENABLE);
    TIM1_Cmd(ENABLE);

    enableInterrupts();

    GPIO_WriteLow(GPIOB, GPIO_PIN_2);
    GPIO_WriteLow(GPIOD, GPIO_PIN_4);
    Relay_Off();

    while (1)
    {
        temp = MAX31855_ReadTemp();
        if (pot_state == 0) {
            displayValue = (uint16_t)(temp);
        }

        adc_value = Read_ADC_Channel(5);
        pot_temp();
        last_value_temp();
        genel_timer();
        Relay_On();
        Relay_Off();

        if (temp > max_temp) {
            if (close_time >= close_time_istenilen) {
                rly_state = 1;
            }
        }
        if (temp < min_temp) {
            if (open_time >= open_time_istenilen) {
                rly_state = 0;
            }
        }

    }

}
void GPIO_Config(void)
{

    GPIO_Init(GPIOD, GPIO_PIN_6, GPIO_MODE_OUT_PP_HIGH_FAST); // A
    GPIO_Init(GPIOD, GPIO_PIN_5, GPIO_MODE_OUT_PP_HIGH_FAST); // B
    GPIO_Init(GPIOC, GPIO_PIN_1, GPIO_MODE_OUT_PP_HIGH_FAST); // C
    GPIO_Init(GPIOC, GPIO_PIN_2, GPIO_MODE_OUT_PP_HIGH_FAST); // D
    GPIO_Init(GPIOC, GPIO_PIN_3, GPIO_MODE_OUT_PP_HIGH_FAST); // E
    GPIO_Init(GPIOC, GPIO_PIN_4, GPIO_MODE_OUT_PP_HIGH_FAST); // F
    GPIO_Init(GPIOD, GPIO_PIN_2, GPIO_MODE_OUT_PP_HIGH_FAST); // G
    GPIO_Init(GPIOD, GPIO_PIN_0, GPIO_MODE_OUT_PP_HIGH_FAST); // DP


    GPIO_Init(GPIOB, GPIO_PIN_1, GPIO_MODE_OUT_PP_HIGH_FAST); // D1
    GPIO_Init(GPIOA, GPIO_PIN_1, GPIO_MODE_OUT_PP_HIGH_FAST); // D2
    GPIO_Init(GPIOE, GPIO_PIN_5, GPIO_MODE_OUT_PP_HIGH_FAST); // D3
    GPIO_Init(GPIOB, GPIO_PIN_0, GPIO_MODE_OUT_PP_HIGH_FAST); // D4


    GPIO_Init(MAX31855_SCK_PORT, MAX31855_SCK_PIN, GPIO_MODE_OUT_PP_HIGH_FAST); // SCK
    GPIO_Init(MAX31855_SO_PORT, MAX31855_SO_PIN, GPIO_MODE_IN_FL_NO_IT);        // SO (MISO)
    GPIO_Init(MAX31855_CS_PORT, MAX31855_CS_PIN, GPIO_MODE_OUT_PP_HIGH_FAST);   // CS

    GPIO_Init(GPIOB, GPIO_PIN_2, GPIO_MODE_OUT_PP_HIGH_FAST); //DISP_BUFFS

    GPIO_Init(GPIOB, GPIO_PIN_5, GPIO_MODE_IN_FL_NO_IT); //POT

    GPIO_Init(GPIOD, GPIO_PIN_4, GPIO_MODE_OUT_PP_HIGH_FAST);//BUZZER

}

void genel_timer(void)
{
    if (msCounter >= 1000)
    {
        msCounter = 0;
        second_1++;
        second_2++;


        if (rly_state == 1) {
            if (second_1 >= 60) {
                second_1 = 0;
                open_time++;
            }
            if (temp <= min_temp + 1) { close_time = 0; second_2 = 0;  open_time = 0; second_1 = 0; rly_state = 3; }
        }

        if (rly_state == 0) {
            open_time = 0;
            if (second_2 >= 60) {
                second_2 = 0;
                close_time++;
            }
            if (temp >= max_temp - 1) { open_time = 0; second_1 = 0; }
        }

        if (rly_state == 3) {
            if (second_1 >= 60) {
                second_1 = 0;
                open_time++;
            }
            if (open_time == open_time_istenilen) {
                rly_state = 0; second_2 = 0;
            }
        }

        if (pot_state == 1) {
            pot_sayac++;
            last_pot_value = adj_temp;
            displayValue = 5000 + last_pot_value;
            if (pot_sayac >= 7) { pot_state = 0; pot_sayac = 0; }
        }

        if (pot_state == 2) {
            pot_sayac++;
            last_pot_value = adj_temp;
            displayValue = 5000 + last_pot_value;
            if (pot_sayac >= 7) { pot_state = 0; pot_sayac = 0; }
        }

    }
}

void Relay_On(void)

{
    if (rly_state >= 1) {

        GPIO_WriteHigh(RELAY1_PORT, RELAY1_PIN);

        GPIO_WriteHigh(GPIOB, GPIO_PIN_2);

    }
}

void Relay_Off(void)
{

    if (rly_state == 0) {

        GPIO_WriteLow(RELAY1_PORT, RELAY1_PIN);

        GPIO_WriteLow(GPIOB, GPIO_PIN_2);

    }
}

void pot_temp(void) {

    if (pot_value >= 0 && pot_value <= 205)
        adj_temp = 1;
    else if (pot_value >= 206 && pot_value <= 410)
        adj_temp = 2;
    else if (pot_value >= 411 && pot_value <= 615)
        adj_temp = 3;
    else if (pot_value >= 616 && pot_value <= 820)
        adj_temp = 4;
    else
        adj_temp = 5;

}

void last_value_temp(void)
{
    if (adj_temp > last_pot_value) {
        pot_state = 1;
    }

    else if (adj_temp < last_pot_value) {
        pot_state = 2;
    }

    else if (pot_state == 0) { last_pot_value = last_pot_value; }

    else { last_pot_value = last_pot_value; }
}


INTERRUPT_HANDLER(TIM1_UPD_OVF_TRG_BRK_IRQHandler, 11)
{
    updateDisplay();


    msCounter++;


    TIM1_ClearITPendingBit(TIM1_IT_UPDATE);
}

void updateDisplay(void)
{
    uint8_t digits[NUM_DIGITS];

    digits[0] = (displayValue / 1000) % 10;
    digits[1] = (displayValue / 100) % 10;
    digits[2] = (displayValue / 10) % 10;
    digits[3] = displayValue % 10;

    setDigit(digits[currentDigit], currentDigit + 1);

    currentDigit++;
    if (currentDigit >= NUM_DIGITS) currentDigit = 0;
}


void setDigit(uint8_t digit, uint8_t position)
{
    uint8_t seg = segmentMap[digit];

    (seg & 0x01) ? GPIO_WriteHigh(GPIOD, GPIO_PIN_6) : GPIO_WriteLow(GPIOD, GPIO_PIN_6); // A
    (seg & 0x02) ? GPIO_WriteHigh(GPIOD, GPIO_PIN_5) : GPIO_WriteLow(GPIOD, GPIO_PIN_5); // B
    (seg & 0x04) ? GPIO_WriteLow(GPIOC, GPIO_PIN_1) : GPIO_WriteHigh(GPIOC, GPIO_PIN_1); // C
    (seg & 0x08) ? GPIO_WriteLow(GPIOC, GPIO_PIN_2) : GPIO_WriteHigh(GPIOC, GPIO_PIN_2); // D
    (seg & 0x10) ? GPIO_WriteLow(GPIOC, GPIO_PIN_3) : GPIO_WriteHigh(GPIOC, GPIO_PIN_3); // E
    (seg & 0x20) ? GPIO_WriteLow(GPIOC, GPIO_PIN_4) : GPIO_WriteHigh(GPIOC, GPIO_PIN_4); // F
    (seg & 0x40) ? GPIO_WriteLow(GPIOD, GPIO_PIN_2) : GPIO_WriteHigh(GPIOD, GPIO_PIN_2); // G


    GPIO_WriteLow(GPIOB, GPIO_PIN_1);
    GPIO_WriteLow(GPIOA, GPIO_PIN_1);
    GPIO_WriteLow(GPIOE, GPIO_PIN_5);
    GPIO_WriteLow(GPIOB, GPIO_PIN_0);


    switch (position)
    {
    case 1: GPIO_WriteHigh(GPIOB, GPIO_PIN_1); break;
    case 2: GPIO_WriteHigh(GPIOA, GPIO_PIN_1); break;
    case 3: GPIO_WriteHigh(GPIOE, GPIO_PIN_5); break;
    case 4: GPIO_WriteHigh(GPIOB, GPIO_PIN_0); break;
    }

}

void SPI_Config(void)
{
    SPI_DeInit();
    SPI_Init(SPI_FIRSTBIT_MSB,
        SPI_BAUDRATEPRESCALER_256,
        SPI_MODE_MASTER,
        SPI_CLOCKPOLARITY_LOW,
        SPI_CLOCKPHASE_1EDGE,
        SPI_DATADIRECTION_2LINES_FULLDUPLEX,
        SPI_NSS_SOFT, 0x07);
    SPI_Cmd(ENABLE);
}

uint32_t MAX31855_ReadRaw(void)
{
    uint8_t i;

    SPI_Cmd(ENABLE);
    GPIO_WriteLow(MAX31855_CS_PORT, MAX31855_CS_PIN);

    for (i = 0; i < 4; i++)
    {
        SPI_SendData(0x00);
        while (SPI_GetFlagStatus(SPI_FLAG_RXNE) == RESET);
        byte = SPI_ReceiveData();
        value = (value << 8) | byte;
    }
    SPI_Cmd(DISABLE);
    GPIO_WriteHigh(MAX31855_CS_PORT, MAX31855_CS_PIN);
    return value;
}

float MAX31855_ReadTemp(void)
{
    raw = MAX31855_ReadRaw();

    if (raw & 0x7) return -1;

    tempData = (raw >> 18) & 0x3FFF;
    if (raw & 0x80000000) tempData |= 0xC000;

    temp = tempData * 0.25;
    return temp;
}

void ADC_Config(void)
{
    ADC1_DeInit();
    ADC1_Init(
        ADC1_CONVERSIONMODE_SINGLE,
        ADC1_CHANNEL_5,
        ADC1_PRESSEL_FCPU_D2,
        ADC1_EXTTRIG_DISABLE,
        DISABLE,
        ADC1_ALIGN_RIGHT,
        ADC1_SCHMITTTRIG_CHANNEL5,
        DISABLE
    );

    ADC1_Cmd(ENABLE);
}

uint16_t Read_ADC_Channel(uint8_t channel)
{
    ADC1_ConversionConfig(ADC1_CONVERSIONMODE_SINGLE, (ADC1_Channel_TypeDef)channel, ADC1_ALIGN_RIGHT);
    ADC1_StartConversion();

    while (ADC1_GetFlagStatus(ADC1_FLAG_EOC) == RESET);
    pot_value = ADC1_GetConversionValue();

    ADC1_ClearFlag(ADC1_FLAG_EOC);

    return pot_value;
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t* file, uint32_t line)
{
    while (1) {}
}
#endif