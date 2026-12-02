#include <stdint.h>
#include <stm32f1xx.h>

#define SSD1306_COLUMNADDRESS 0x21
#define SSD1306_COLUMNADDRESS_MSB 0x00
#define SSD1306_COLUMNADDRESS_LSB 0x7F
#define SSD1306_PAGE_START_ADDRESS 0xB0

#define SSD1306_LCDWIDTH 128
#define SSD1306_LCDHEIGHT 64
#define SSD1306_MAXROWS 7

void Send_command (uint8_t data);
void Send_data (uint8_t data);
void setAddress( char page, char column );
void SSD1306_Init (void);



void delay (uint32_t n)
{
	volatile uint32_t i = n;
	while (i--);
}

// Odeslani 1 bajtu po SPI (softwarove) - MSB first, data cte radic na nabezne hrane SCK
static void SPI_SendByte (uint8_t data)
{
	uint8_t i;

	for (i = 0; i < 8; i++)
	{
		GPIOB->BSRR = GPIO_BSRR_BR3;			// SCK = 0

		if (data & 0x80)
			GPIOB->BSRR = GPIO_BSRR_BS5;		// MOSI = 1
		else
			GPIOB->BSRR = GPIO_BSRR_BR5;		// MOSI = 0

		data <<= 1;
		delay(10);

		GPIOB->BSRR = GPIO_BSRR_BS3;			// SCK = 1 -> nabezna hrana, zapis bitu
		delay(10);
	}
}

void Send_command (uint8_t data)
{
	GPIOB->BSRR = GPIO_BSRR_BR10;			// D/C = 0 -> prikaz
	GPIOB->BSRR = GPIO_BSRR_BR9;			// CS  = 0
	SPI_SendByte(data);
	GPIOB->BSRR = GPIO_BSRR_BS9;			// CS  = 1
}

void Send_data (uint8_t data)
{
	GPIOB->BSRR = GPIO_BSRR_BS10;			// D/C = 1 -> data
	GPIOB->BSRR = GPIO_BSRR_BR9;			// CS  = 0
	SPI_SendByte(data);
	GPIOB->BSRR = GPIO_BSRR_BS9;			// CS  = 1
}

void setAddress( char page, char column )
{

    char pageAddress[] = {SSD1306_PAGE_START_ADDRESS};
    char columnAddress[] = { SSD1306_COLUMNADDRESS, SSD1306_COLUMNADDRESS_MSB, SSD1306_COLUMNADDRESS_LSB };

    if (page > SSD1306_MAXROWS)
    {
        page = SSD1306_MAXROWS;
    }

    if (column > SSD1306_LCDWIDTH)
    {
        column = SSD1306_LCDWIDTH;
    }

    pageAddress[0] = SSD1306_PAGE_START_ADDRESS | (SSD1306_MAXROWS - page);

    columnAddress[0] = SSD1306_COLUMNADDRESS;
    columnAddress[1] = SSD1306_COLUMNADDRESS_MSB | column;
    columnAddress[2] = SSD1306_COLUMNADDRESS_LSB;

    Send_command(pageAddress[0]);
    Send_command(columnAddress[0]);
    Send_command(columnAddress[1]);
    Send_command(columnAddress[2]);
 }

void SSD1306_Init (void)
{
	uint8_t i;
	uint8_t ssd1306_init_sequence [] = {	// Initialization Sequence
			0xAE,			// Set Display ON/OFF - AE=OFF, AF=ON
			0xD5, 0x80,		// Set display clock divide ratio/oscillator frequency, set divide ratio
			0xA8, 0x3F,		// Set multiplex ratio (1 to 64) ... (height - 1)
			0xD3, 0x00,		// Set display offset. 00 = no offset
			0x40 | 0x00,	// Set start line address, at 0.
			0x8D, 0x14,		// Charge Pump Setting, 14h = Enable Charge Pump
			0x20, 0x00,		// Set Memory Addressing Mode - 00=Horizontal, 01=Vertical, 10=Page, 11=Invalid
			0xA0 | 0x01,	// Set Segment Re-map
			0xC8,			// Set COM Output Scan Direction
			0xDA, 0x12,		// Set COM Pins Hardware Configuration - 128x32:0x02, 128x64:0x12
			0x81, 0xCF,		// Set contrast control register
			0xD9, 0x22,		// Set pre-charge period (0x22 or 0xF1)
			0xDB, 0x40,		// Set Vcomh Deselect Level - 0x00: 0.65 x VCC, 0x20: 0.77 x VCC (RESET), 0x30: 0.83 x VCC
			0xA4,			// Entire Display ON (resume) - output RAM to display
			0xA6,			// Set Normal/Inverse Display mode. A6=Normal; A7=Inverse
			0x2E,			// Deactivate Scroll command
			0xAF,			// Set Display ON/OFF - AE=OFF, AF=ON
		};

	for (i=0;i<26;i++)
	{
		Send_command (ssd1306_init_sequence [i]);
	}
}

int main(void)
{
	uint8_t i;

	RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;		// premapovani debug pinu
	AFIO->MAPR = AFIO_MAPR_SWJ_CFG_1;		// premapovani debug pinu


	RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;		// hodiny pro GPIOB

	// MODE = 11 (vystup 50 MHz), CNF = 00 (push-pull)
	GPIOB->CRL &= ~(GPIO_CRL_MODE0 | GPIO_CRL_CNF0 | GPIO_CRL_MODE3 | GPIO_CRL_CNF3 | GPIO_CRL_MODE5 | GPIO_CRL_CNF5);
	GPIOB->CRL |= GPIO_CRL_MODE0 | GPIO_CRL_MODE3 | GPIO_CRL_MODE5;				//nastaveni pinu 0, 3 a 5 jako výstupní

	GPIOB->CRH &= ~(GPIO_CRH_MODE9 | GPIO_CRH_CNF9 | GPIO_CRH_MODE10 | GPIO_CRH_CNF10);
	GPIOB->CRH |= GPIO_CRH_MODE9 | GPIO_CRH_MODE10;				//nastaveni pinu 9 a 10 jako výstupní


	GPIOB->BSRR = GPIO_BSRR_BS9;			//CS   = 1;
	GPIOB->BSRR = GPIO_BSRR_BS10;			//DC   = 1;
	GPIOB->BSRR = GPIO_BSRR_BS0;			//RES  = 1;
	GPIOB->BSRR = GPIO_BSRR_BS3;			//SCK  = 1;
	GPIOB->BSRR = GPIO_BSRR_BS5;			//MOSI = 1;

	// reset radice displeje
	delay(10000);
	GPIOB->BSRR = GPIO_BSRR_BR0;			//RES  = 0;
	delay(10000);
	GPIOB->BSRR = GPIO_BSRR_BS0;			//RES  = 1;
	delay(10000);

	SSD1306_Init ();

	// smazani displeje (128 x 64 -> 8 stranek x 128 sloupcu)
	setAddress(SSD1306_MAXROWS, 0);
	for (i = 0; i < 8; i++)
	{
		uint8_t j;
		for (j = 0; j < SSD1306_LCDWIDTH; j++)
			Send_data(0x00);
	}

	// test - vzor na prvni strance
	setAddress(0, 0);
	for (i = 0; i < 96; i++)
	{
		Send_data((i & 0x08) ? 0xFF : 0x81);
	}

	while(1)
	{

	}

}
