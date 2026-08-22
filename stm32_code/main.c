#define STM32F10X_LD
#include <stm32f10x.h>
#include <stdio.h>
#include <string.h>

/* === LINKER FIX === */
void SystemInit(void) {
    /* Dummy function to satisfy the Keil startup file */
}

/* === MACROS === */
#define PIN_SET(port, pin)    ((port)->BSRR = (1u << (pin)))
#define PIN_CLR(port, pin)    ((port)->BRR  = (1u << (pin)))
#define PIN_READ(port, pin)   (((port)->IDR >> (pin)) & 1u)

/* THE SLEDGEHAMMER FIX: Massive timeouts for Proteus Lag */
#define HCSR04_TIMEOUT 500000u
#define DHT11_TIMEOUT  500000u

/* === KEIL OPTIMIZED DELAYS === */
void delay_us(unsigned int us) {
    volatile unsigned int i;
    for (i = 0; i < (us * 6); i++) { 
        __nop(); /* Keil intrinsic for exact 1-cycle delay */
    }
}

void delay_ms(unsigned int ms) {
    volatile unsigned int i;
    for (i = 0; i < ms; i++) { delay_us(1000); }
}

/* === INITIALIZATION === */
void GPIO_Init_All(void) {
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_AFIOEN;

    GPIOA->CRL = 0x22222222u;   
    GPIOA->CRH &= ~(0xFu << 4);
    GPIOA->CRH |=  (0xAu << 4); 

    GPIOB->CRL &= ~(0xFFFFu);          
    GPIOB->CRL |=  0x2422u;          
    GPIOB->CRH &= ~(0xFFFu << 8);          
    GPIOB->CRH |=  (0x222u << 8);          

    PIN_CLR(GPIOB, 0);   
    PIN_CLR(GPIOB, 3);   
    PIN_CLR(GPIOB, 10);  
    PIN_CLR(GPIOB, 11);  
    PIN_CLR(GPIOB, 12);  
    PIN_SET(GPIOB, 2); 
}

void USART1_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    USART1->BRR = 8000000u / 9600u; 
    USART1->CR1 = USART_CR1_TE | USART_CR1_UE;           
}

void USART1_SendStr(const char *s) {
    while (*s) {
        while (!(USART1->SR & USART_SR_TXE));  
        USART1->DR = (unsigned char)(*s++);
    }
}

/* === LCD DRIVER === */
void LCD_Strobe(void) {
    PIN_SET(GPIOB, 12); delay_us(10);
    PIN_CLR(GPIOB, 12); delay_us(10);
}

void LCD_Write(unsigned char byte, unsigned char rs) {
    if (rs) PIN_SET(GPIOB, 10); else PIN_CLR(GPIOB, 10);
    PIN_CLR(GPIOB, 11);  
    GPIOA->ODR = (GPIOA->ODR & 0xFF00u) | byte;
    LCD_Strobe();
    delay_us(100);
}

void LCD_Cmd(unsigned char cmd) {
    LCD_Write(cmd, 0);
    if (cmd == 0x01 || cmd == 0x02) delay_ms(2);   
}

void LCD_Str(const char *s) {
    while (*s) LCD_Write((unsigned char)(*s++), 1);
}

void LCD_Goto(unsigned char row, unsigned char col) {
    unsigned char addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    LCD_Cmd(addr);
}

void LCD_Init(void) {
    delay_ms(20);
    LCD_Cmd(0x38); delay_ms(5);
    LCD_Cmd(0x38); delay_us(150);
    LCD_Cmd(0x38);
    LCD_Cmd(0x0C);  
    LCD_Cmd(0x06);  
    LCD_Cmd(0x01); delay_ms(2);
}

/* === SENSORS === */
unsigned int HCSR04_GetDistance(void) {
    unsigned int timeout = HCSR04_TIMEOUT;
    unsigned int count = 0;

    /* THE SLEDGEHAMMER FIX: Wider 50us Trigger Pulse for Proteus Lag */
    PIN_CLR(GPIOB, 0); delay_us(5);
    PIN_SET(GPIOB, 0); delay_us(50);
    PIN_CLR(GPIOB, 0);

    while (!PIN_READ(GPIOB, 1)) {
        delay_us(1);
        if (--timeout == 0) return 0;
    }

    timeout = HCSR04_TIMEOUT;
    while (PIN_READ(GPIOB, 1)) {
        delay_us(1);
        count++;
        if (--timeout == 0) break;
    }
    return count / 58u;
}

void DHT11_SetOutput(void) { GPIOB->CRL = (GPIOB->CRL & ~(0xFu << 8)) | (0x2u << 8); }
void DHT11_SetInput(void)  { GPIOB->CRL = (GPIOB->CRL & ~(0xFu << 8)) | (0x4u << 8); }

unsigned char DHT11_Read(unsigned char *temp, unsigned char *hum) {
    unsigned char data[5] = {0};
    unsigned int timeout = DHT11_TIMEOUT;
    unsigned char i, j;

    DHT11_SetOutput();
    PIN_CLR(GPIOB, 2); delay_ms(18);
    PIN_SET(GPIOB, 2); delay_us(30);
    DHT11_SetInput();

    while (PIN_READ(GPIOB, 2))  { delay_us(1); if (!--timeout) return 0; }
    timeout = DHT11_TIMEOUT;
    while (!PIN_READ(GPIOB, 2)) { delay_us(1); if (!--timeout) return 0; }
    timeout = DHT11_TIMEOUT;
    while (PIN_READ(GPIOB, 2))  { delay_us(1); if (!--timeout) return 0; }

    for (i = 0; i < 5; i++) {
        for (j = 0; j < 8; j++) {
            timeout = DHT11_TIMEOUT;
            while (!PIN_READ(GPIOB, 2)) { delay_us(1); if (!--timeout) return 0; }
            delay_us(40);
            data[i] <<= 1;
            if (PIN_READ(GPIOB, 2)) data[i] |= 1;
            timeout = DHT11_TIMEOUT;
            while (PIN_READ(GPIOB, 2)) { delay_us(1); if (!--timeout) return 0; }
        }
    }

    DHT11_SetOutput();
    PIN_SET(GPIOB, 2);

    if (data[4] == ((data[0] + data[1] + data[2] + data[3]) & 0xFF)) {
        *hum  = data[0];
        *temp = data[2];
        return 1;
    }
    return 0;
}

void int_to_str(unsigned int val, char *buf, unsigned char width) {
    int i;
    buf[width] = '\0';
    for (i = width - 1; i >= 0; i--) {
        buf[i] = '0' + (val % 10);
        val /= 10;
    }
    for (i = 0; i < width - 1; i++) {
        if (buf[i] == '0') buf[i] = ' ';
        else break;
    }
}

/* === MAIN LOOP === */
int main(void) {
    unsigned char temperature = 25; 
    unsigned char humidity    = 60;
    unsigned int  distance    = 0;
    char          numBuf[6];
    char          uartMsg[64];

    GPIO_Init_All();
    USART1_Init();
    LCD_Init();

    LCD_Cmd(0x01);
    LCD_Goto(0, 0); LCD_Str("  Flood Detect  ");
    LCD_Goto(1, 0); LCD_Str("  System Ready  ");
    delay_ms(1500);
    LCD_Cmd(0x01);

    while (1) {
        distance = HCSR04_GetDistance();
        DHT11_Read(&temperature, &humidity);

        if (distance <= 20u && distance > 0u) {
            PIN_SET(GPIOB, 3); 
            LCD_Goto(0, 0); LCD_Str("!! FLOOD ALERT !!");
            LCD_Goto(1, 0); LCD_Str(" EVACUATE AREA!  ");
            
            strcpy(uartMsg, "CRITICAL: Flood detected! Water level at ");
            int_to_str(distance, numBuf, 3);
            strcat(uartMsg, numBuf);
            strcat(uartMsg, " cm.\r\n");
            USART1_SendStr(uartMsg);
        } else {
            PIN_CLR(GPIOB, 3); 
            LCD_Goto(0, 0);
            LCD_Str("T:"); int_to_str(temperature, numBuf, 2); LCD_Str(numBuf);
            LCD_Str("C  H:"); int_to_str(humidity, numBuf, 2); LCD_Str(numBuf);
            LCD_Str("% ");

            LCD_Goto(1, 0);
            LCD_Str("Water: "); int_to_str(distance, numBuf, 3); LCD_Str(numBuf);
            LCD_Str("cm SAFE");
        }
        delay_ms(500); 
    }
}