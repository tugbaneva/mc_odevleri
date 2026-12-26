#include "stdint.h"
#include "stdbool.h"
#include "inc/tm4c123gh6pm.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "inc/hw_memmap.h"
#include "inc/hw_sysctl.h"
#include "inc/hw_ints.h"
#include "inc/hw_gpio.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.c"

#define LCD_PORT GPIO_PORTB_BASE
#define LCD_RS GPIO_PIN_0
#define LCD_E GPIO_PIN_1
#define LCD_DATA (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

volatile uint8_t sn=0;
volatile uint8_t dk=0;
volatile uint8_t sa=0;
volatile char saniye[3];
volatile char dakika[3];
volatile char saat[3];

//clk geldiğinde bekleme yaratacak alt fonk.
void beklems(uint32_t ms)
{
SysCtlDelay((SysCtlClockGet()/3000)*ms);
}
void bekleus(uint32_t us)
{
SysCtlDelay((SysCtlClockGet()/3000000)*us);
}
//verinin 4 bitini p4-p7 ye yazan alt fonk
void LCD_yarim(uint8_t veri)
{
    GPIOPinWrite(LCD_PORT, LCD_DATA, (veri & 0xF0));
    bekleus(2);
    GPIOPinWrite(LCD_PORT, LCD_E, LCD_E);
    bekleus(5);
    GPIOPinWrite(LCD_PORT, LCD_E, 0);
    bekleus(2);
}
//rs=0 yapılan öne üst 4 biti sonra alt 4 biti alan fonk
void LCD_komut(uint8_t komut)
{
    // çalışma kipleri
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);
    LCD_yarim(komut);
    LCD_yarim(komut<<4);
    bekleus(100);
}
// rs=1 önce üst4 sonra alt 4 bit
void LCD_karakter(char a)
{
    GPIOPinWrite(LCD_PORT, LCD_RS, LCD_RS);
    LCD_yarim(a);
    LCD_yarim(a<<4);
    bekleus(100);
}
//kursor belirtilen yere gider.
void LCD_git (uint8_t satir, uint8_t sutun)
{
    if(satir ==1) LCD_komut(0x80+sutun);
    else LCD_komut(0xC0+sutun);

}
void LCD_temizle(void)//0X01 İLE EKRANI SİLECEK rs=0
{
     LCD_komut(0x01);
     beklems(3);
}
void LCD_ortala(uint8_t satir, const char *s)
{
    LCD_git(satir, (16-strlen(s))/2);
    LCD_yazi(s);
}
//yazmaya hazırlık için ayarlar
void LCD_baslat(void)
{
       GPIOPinWrite(LCD_PORT, LCD_E, 0);
       beklems(50);
       LCD_komut(0x30);
       beklems(5);
       LCD_komut(0x30);
       beklems(5);
       LCD_komut(0x30);
       beklems(5);

       LCD_komut(0x20);
       beklems(5);
       LCD_komut(0x28);
       beklems(2);
       LCD_komut(0x0C);
       beklems(2);
       LCD_komut(0x06);
       beklems(2);
       LCD_temizle();

}
//ekrana yazı yazar rs=1
void LCD_yazi(const char *s)
{
    while(*s) LCD_karakter(*s++);
}
void int2charwrite(int i, char *sayi)
{
    sayi[0]= (i/10)+'0';
    sayi[1]= (i%10)+'0';
    sayi[2]='\0';
    LCD_karakter(sayi[0]);
    LCD_karakter(sayi[1]);
    LCD_karakter(sayi[2]);

}
void timerkesmesi()
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);  // timeout flag is cleared.

    //saat sayma işlemi
    sn++;
    if (sn<=59){
    LCD_git(1, 10);
    LCD_karakter('.');
    LCD_git(1, 11);
    int2charwrite(sn, saniye);
    }
    if(sn>59){
        sn=00;
        LCD_git(1, 10);
        LCD_karakter('.');
        LCD_git(1, 11);
        int2charwrite(sn, saniye);
        dk++;
        LCD_git(1, 7);
        LCD_karakter('.');
        LCD_git(1, 8);
        int2charwrite(dk, dakika);
        if(dk>=59){
            dk=00;
            sa++;
            LCD_git(1, 5);
            int2charwrite(sa, saat);
            if(sa>=23){
                sa=00;
            }
        }
    }
}

int main()
{
       SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_XTAL_16MHZ|SYSCTL_OSC_MAIN);
       SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
       SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
       while(!(SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB) && SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0))){}
       GPIOPinTypeGPIOOutput(LCD_PORT, LCD_DATA|LCD_E|LCD_RS);
       IntMasterEnable();
       IntEnable(INT_TIMER0A);
       TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
       TimerLoadSet(TIMER0_BASE, TIMER_A, 0x02625A00);
       TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
       TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
       TimerIntRegister(TIMER0_BASE, TIMER_A, timerkesmesi);
    LCD_baslat();
    LCD_temizle();
    LCD_temizle();
        LCD_git(1, 0);
        LCD_yazi("Saat:00.00.00");
        LCD_ortala(2, "TUBANEVA");


        TimerEnable(TIMER0_BASE, TIMER_A);


    while(1){


    }

}
