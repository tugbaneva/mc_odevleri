#include <stdint.h>
#include <stdbool.h>
#include "inc/tm4c123gh6pm.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "inc/hw_memmap.h"
#include "inc/hw_ints.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"
#include "driverlib/uart.h"
#include "driverlib/adc.h"

#define LCD_PORT GPIO_PORTB_BASE
#define LCD_RS   GPIO_PIN_0
#define LCD_E    GPIO_PIN_1
#define LCD_DATA (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

volatile uint8_t sn = 0, dk = 0, sa = 0;
volatile uint8_t i = 0;
volatile bool verihazir = false;
volatile bool saat_aktif = false;
volatile bool ekran_guncelle = false;
volatile bool adckesmesi = 0;
char veridizisi[20];
uint32_t adcdata[4];

void beklems(uint32_t ms) {
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

void bekleus(uint32_t us) {
    SysCtlDelay((SysCtlClockGet() / 3000000) * us);
}

void LCD_yarim(uint8_t veri) {
    GPIOPinWrite(LCD_PORT, LCD_DATA, (veri & 0xF0));
    bekleus(2);
    GPIOPinWrite(LCD_PORT, LCD_E, LCD_E);
    bekleus(5);
    GPIOPinWrite(LCD_PORT, LCD_E, 0);
    bekleus(2);
}

void LCD_komut(uint8_t komut) {
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);
    LCD_yarim(komut);
    LCD_yarim(komut << 4);
    beklems(2);
}

void LCD_karakter(char a) {
    GPIOPinWrite(LCD_PORT, LCD_RS, LCD_RS);
    LCD_yarim(a);
    LCD_yarim(a << 4);
    bekleus(100);
}

void LCD_git(uint8_t satir, uint8_t sutun) {
    if (satir == 1) LCD_komut(0x80 + sutun);
    else LCD_komut(0xC0 + sutun);
}

void LCD_temizle(void) {
    LCD_komut(0x01);
    beklems(3);
}

void LCD_baslat(void) {
    GPIOPinWrite(LCD_PORT, LCD_RS | LCD_E, 0);
    beklems(50);
    // 4-bit moduna geçiş için sadece üst 4 bit gönderilir
    LCD_yarim(0x30); beklems(5);
    LCD_yarim(0x30); beklems(5);
    LCD_yarim(0x30); beklems(5);
    LCD_yarim(0x20); beklems(5);

    LCD_komut(0x28); // 4-bit, 2 satır
    LCD_komut(0x0C); // Ekran açık, imleç kapalı
    LCD_komut(0x06); // Sağa kaydırma
    LCD_temizle();
}

void LCD_sayi_yaz(uint8_t sayi) {
    LCD_karakter((sayi / 10) + '0');
    LCD_karakter((sayi % 10) + '0');
}

// Timer0 Kesmesi Sadece zamanı sayar ve bayrak kaldırır (LCD işlemi main'de)
void timerkesmesi(void) {
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    if (saat_aktif) {
        sn++;
        if (sn > 59) {
            sn = 0;
            dk++;
            if (dk > 59) {
                dk = 0;
                sa++;
                if (sa > 23) sa = 0;
            }
        }
        ekran_guncelle = true;
    }
    ADCProcessorTrigger(ADC0_BASE, 1); //ADC tetiklemesi yapıldı.adc çalışmaya başladı
}

// UART Kesmesi '\n' karakteri gelene kadar veriyi diziye toplar
void uartkesme(void) {
    uint32_t status = UARTIntStatus(UART0_BASE, true);
    UARTIntClear(UART0_BASE, status);

    while (UARTCharsAvail(UART0_BASE)) {
        char c = UARTCharGetNonBlocking(UART0_BASE);
        if (c == '\r') continue; // Carriage return karakterini yoksay

        if (c == '\n') { // Satır sonu geldiyse paket tamamlandı
            veridizisi[i] = '\0';
            i = 0;
            verihazir = true;
        } else if (i < 18) {
            veridizisi[i++] = c;
        }
    }
}

void adckesme()
{
    ADCIntClear(ADC0_BASE, 1);
    ADCSequenceDataGet(ADC0_BASE, 1, adcdata); //adc verileri yazıldı.
    adckesmesi=1;
}


void startsettings(void) {
    // 40 MHz Sistem Saati
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    // Çevre birimlerini aktif et ve hazır olmalarını bekle
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_UART0));

    // LCD Pin Ayarları
    GPIOPinTypeGPIOOutput(LCD_PORT, LCD_DATA | LCD_E | LCD_RS);
    LCD_baslat();

    // UART Pin ve Haberleşme Ayarları (En son UARTEnable çağrılır!)
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 9600,
                        (UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE));
    UARTIntRegister(UART0_BASE, uartkesme);
    UARTIntEnable(UART0_BASE, UART_INT_RX | UART_INT_RT);
    UARTEnable(UART0_BASE);

    // Timer0 Ayarları (1 saniyelik periyodik kesme)
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);
    TimerIntRegister(TIMER0_BASE, TIMER_A, timerkesmesi);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);

    //ADC0 ayarları
    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3); //pe3 adc
    ADCSequenceConfigure(ADC0_BASE, 1, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 1, 0, ADC_CTL_CH0|ADC_CTL_IE|ADC_CTL_END);
    ADCSequenceStepConfigure(ADC0_BASE, 1, 1, ADC_CTL_CH0|ADC_CTL_IE|ADC_CTL_END);
    ADCSequenceStepConfigure(ADC0_BASE, 1, 2, ADC_CTL_CH0|ADC_CTL_IE|ADC_CTL_END);
    ADCSequenceStepConfigure(ADC0_BASE, 1, 3, ADC_CTL_CH0|ADC_CTL_IE|ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 1);
    ADCIntRegister(ADC0_BASE, 1, adckesme);
    ADCIntEnable(ADC0_BASE, 1);

    // Genel Kesmeleri Aç
    IntEnable(INT_ADC0SS1);
    IntEnable(INT_UART0);
    IntEnable(INT_TIMER0A);
    IntMasterEnable();
}

int main(void) {
    startsettings();
    LCD_git(1, 1);
    uint8_t k;
    ADCProcessorTrigger(ADC0_BASE, 1); //ADC tetiklemesi yapıldı.adc çalışmaya başladı
    TimerEnable(TIMER0_BASE, TIMER_A);

    while (1) { // Ana sonsuz döngü
        if (verihazir) {
            verihazir = false;

            // 1. DURUM: Mesaj geldiyse (Örn: #Merhaba)
            if (veridizisi[0] == '#') {
                LCD_git(2, 0);
                for (k = 0; k < 16; k++) LCD_karakter(' '); // 2. satırı temizle
                LCD_git(2, 0);
                for (k = 1; veridizisi[k] != '\0' && k <= 16; k++) {
                    LCD_karakter(veridizisi[k]);
                }
            }
            // 2. DURUM: Saat geldiyse (Örn: *14:25:00)
            else if (veridizisi[0] == '*') {
                sa = (veridizisi[1] - '0') * 10 + (veridizisi[2] - '0');
                dk = (veridizisi[4] - '0') * 10 + (veridizisi[5] - '0');
                sn = (veridizisi[7] - '0') * 10 + (veridizisi[8] - '0');
                saat_aktif = true;
                ekran_guncelle = true;
                TimerEnable(TIMER0_BASE, TIMER_A);
            }
        }

        // Her saniye 1. satırdaki saati güncelle
        if (ekran_guncelle) {
            ekran_guncelle = false;
            LCD_git(1, 0);
            LCD_sayi_yaz(sa);
            LCD_karakter(':');
            LCD_sayi_yaz(dk);
            LCD_karakter(':');
            LCD_sayi_yaz(sn);
        }
        if(adckesmesi==1)
        {
            adckesmesi=0;
            int ortalama=(adcdata[0]+adcdata[1]+adcdata[2]+adcdata[3])/4; //örneğin 2777
            char adcort[4];
            int c=0;
             adcort[0] = ortalama/1000 +'0'; //2
             adcort[1] = (ortalama/100- (ortalama/1000)*10 )+'0'; //7
             adcort[2] = (ortalama/10 -(ortalama/100)*10) +'0';
             adcort[3] = (ortalama%10)+'0';
            LCD_git(2, 12);
            for(c =0; c<=3; c++)
            {
                LCD_karakter(adcort[c]);
                UARTCharPut(UART0_BASE, adcort[c]);
            }
        }
    }

}

