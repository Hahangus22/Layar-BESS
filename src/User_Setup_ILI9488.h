
//─── Driver & Mode ───────────────────────────────────────────
#define ILI9488_DRIVER
#define ESP32_PARALLEL
#define TFT_PARALLEL_8_BIT

//─── Pinout Parallel (Sesuai Gambar Referensi) ───────────────
#define TFT_CS   33  
#define TFT_DC   15  
#define TFT_RST  32  
#define TFT_WR    4  

#define TFT_D0   12
#define TFT_D1   13
#define TFT_D2   26
#define TFT_D3   25
#define TFT_D4   17
#define TFT_D5   16
#define TFT_D6   27
#define TFT_D7   14

//─── Font ─────────────────────────────────────────────────────
#define LOAD_GLCD    
#define LOAD_FONT2   
#define LOAD_FONT4   
#define LOAD_FONT6   
#define LOAD_FONT7   
#define LOAD_FONT8   
#define LOAD_GFXFF   

#define SMOOTH_FONT

//─── SPI Frequency ────────────────────────────────────────────
#define SPI_FREQUENCY       27000000   
#define SPI_READ_FREQUENCY  20000000   
#define SPI_TOUCH_FREQUENCY  2500000
    